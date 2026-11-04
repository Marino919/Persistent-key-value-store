#include "command_processor.h"
#include "helpers.h"
#include "print_store.h"


static const char *inet_ntop2(void *addr, char *buf, size_t size) {
    struct sockaddr_storage *sas = addr;
    struct sockaddr_in *sa4;
    struct sockaddr_in6 *sa6;
    void *src;

    switch (sas->ss_family) {
        case AF_INET:
            sa4 = addr;
            src = &(sa4->sin_addr);
            break;
        case AF_INET6:
            sa6 = addr;
            src = &(sa6->sin6_addr);
            break;
        default:
            return NULL;
    }
    return (inet_ntop(sas->ss_family, src, buf, size));
}

int get_listener_socket(void) {
    struct addrinfo hints, *ai, *p;
    int rv;
    int listener = -1;
    int yes = 1;
    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;
    if ((rv = getaddrinfo(NULL, PORT, &hints, &ai)) != 0) {
        fprintf(stderr, "pollserver: %s\n", gai_strerror(rv));
        exit(1);
    }
    for (p = ai; p != NULL; p = ai->ai_next) {
        listener = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (listener < 0) {
            continue;
        }
        setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(int));

        if (bind(listener, p->ai_addr, p->ai_addrlen) == -1) {
            close(listener);
            continue;
        }

        break;
    }

    freeaddrinfo(ai);
    if (p == NULL) {
        return -1;
    }
    if (listen(listener, BACKLOG) == -1) {
        return -1;
    }
    return listener;
}

static void add_to_bufs(int *fd_count, int *fd_size, struct client_buffer **bufs) {
    if (*fd_size == *fd_count) {
        struct client_buffer *temp = realloc(*bufs, sizeof (**bufs) * ((*fd_size) * 2) );
        if (temp == NULL ) {
            perror("realloc");
            exit(1);
        }
        *bufs = temp;
    }
}

static void add_to_pfds(int newfd, int *fd_count, int *fd_size, struct pollfd **pfds) {
    if (*fd_size == *fd_count) {
        struct pollfd *temp = realloc(*pfds, sizeof (**pfds) * (*fd_size * 2) );
        if (temp == NULL ) {
            perror("realloc");
            exit(1);
        }
        *pfds = temp;
        (*fd_size) *= 2;
    }

    (*pfds)[*fd_count].fd = newfd;
    (*pfds)[*fd_count].events = POLLIN | POLLHUP;
    (*pfds)[*fd_count].revents = 0;
    (*fd_count)++;
}

static void handle_new_connection(int listener, int *fd_count, int *fd_size,
                                struct pollfd **pfds,struct client_buffer **bufs) {
    struct sockaddr_storage remoteaddr;
    socklen_t addrlen;
    int newfd;
    char remoteIP[INET6_ADDRSTRLEN];

    addrlen = sizeof remoteaddr;

    newfd = accept(listener, (struct sockaddr *)&remoteaddr, &addrlen);
    if (newfd == -1) {
        perror("accept");
        close(newfd);
    } else {
        add_to_bufs(fd_count, fd_size, bufs);
        add_to_pfds(newfd, fd_count, fd_size, pfds);

        printf("pollserver: new connection from %s on socket %d\n",
               inet_ntop2(&remoteaddr, remoteIP, sizeof remoteIP),
               newfd);
    }

}

static void del_from_pfds(struct pollfd *pfds, int *pfd_i, int *fd_count) {
    close(pfds[*pfd_i].fd);
    pfds[*pfd_i].fd = pfds[*fd_count].fd;
    pfds[*pfd_i].revents = 0;
    (*fd_count)--;
    (*pfd_i)--;
}

static void handle_client_data(KVStore *kvs, int listener, int *fd_count,
                                struct pollfd *pfds, int *pfd_i, struct client_buffer *bufs) {

    int sender_fd = pfds[*pfd_i].fd;
    int nbytes = recv( sender_fd, &(bufs[*pfd_i].data[0]), sizeof bufs[*pfd_i].data, 0);
    size_t off = 0;
    int command_limit = COMMAND_LIMIT;

    if (nbytes <= 0 ) {
        if (nbytes == 0) {
            printf("pollserver: socket %d hung up\n", sender_fd);
        } else {
            perror("recv");
        }

        del_from_pfds(pfds, pfd_i, fd_count);

    } else {
        printf("pollserver: recv from fd %d: %.*s", sender_fd,
               nbytes, bufs[*pfd_i].data);

        bufs[*pfd_i].len += nbytes;

        while (command_limit != 0)
        {
            while (off < bufs[*pfd_i].len )
            {
                char *s = bufs[*pfd_i].data + off;
                int remaining = bufs[*pfd_i].len - off;

                char *end = memchr(s, '\0', remaining);
                if (!end) end = memchr(s, '\n', remaining);
                if (!end) break;
                process_command(kvs, s);
                printf("COMMAND EXECUTED: %s", s);
                off += (size_t)(end - s) + 1;
                command_limit--;
                if (command_limit == 0) break;
            }

            if (off > 0){
                memmove(bufs[*pfd_i].data, bufs[*pfd_i].data + off, bufs[*pfd_i].len - off);
                bufs[*pfd_i].len -= off;
                off = 0;
            }

            nbytes = recv( sender_fd,  bufs[*pfd_i].data + bufs[*pfd_i].len,
                               (MAX_CLIENT_REQUEST_LEN * 2) - bufs[*pfd_i].len , 0);
            if (nbytes <= 0 ){
                if (nbytes == 0){
                    printf("pollserver: socket %d hung up\n", sender_fd);
                }
                else{
                    perror("recv");
                }
                del_from_pfds(pfds, pfd_i, fd_count);
                command_limit = 0;
                break;
            }
            bufs[*pfd_i].len += nbytes;
        }
    }
}

void process_connections(int listener, int *fd_count, int *fd_size,
                        struct pollfd **pfds, struct client_buffer **bufs, KVStore *kvs) {

    for (int i = 0; i < *fd_count; i++) {
        if ((*pfds)[i].revents & (POLLIN|POLLHUP)) {
            //either a new connection or an existing connection
            if ((*pfds)[i].fd == listener) {
                handle_new_connection(listener, fd_count, fd_size, pfds, bufs);
            } else {
                handle_client_data(kvs, listener, fd_count, *pfds, &i, *bufs);
            }

        }

    }
}