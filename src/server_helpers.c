#include "command_processor.h"
#include "door.h"
#include "helpers.h"
#include "print_store.h"
#include "remove.h"
#include "../../../../../../Applications/Xcode.app/Contents/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include/sys/errno.h"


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

    if ((rv = getaddrinfo("127.0.0.1", PORT, &hints, &ai)) != 0) {
        fprintf(stderr, "pollserver: %s\n", gai_strerror(rv));
        exit(1);
    }
    for (p = ai; p != NULL; p = p->ai_next) {
        listener = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (listener < 0) {
            close(listener);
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
        close(listener);
        return -1;
    }
    return listener;
}

static int add_connection(int newfd, int *fd_count, int *fd_size, struct pollfd **pfds, Conn **cons) {

    if (*fd_size == *fd_count && *fd_count * 2 < MAX_CONNECTION_N) {
        struct pollfd *temp1 = realloc(*pfds, sizeof (**pfds) * (*fd_size * 2) );
        if (temp1 == NULL ) return -1;
        *pfds = temp1;
        Conn *temp2 = realloc(*cons, sizeof (**cons) * (*fd_size * 2) );
        if (temp2 == NULL ) return -1;
        *cons = temp2;
        memset(*cons + *fd_size, 0, ((*fd_size)*2 - (*fd_size)) * sizeof **cons);
        (*fd_size) *= 2;
    }

    if (*fd_size != *fd_count) {
        (*pfds)[*fd_count].fd = newfd;
        (*pfds)[*fd_count].events = POLLIN | POLLHUP;
        (*pfds)[*fd_count].revents = 0;
        (*fd_count)++;
    }

    return 0;
}

static void handle_new_connection(int listener, int *fd_count, int *fd_size,
                                struct pollfd **pfds, Conn **cons) {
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
        const struct timeval tv = { .tv_sec = 5, .tv_usec = 0 };
        setsockopt(newfd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
        int success = add_connection(newfd, fd_count, fd_size, pfds, cons);
        if (success == -1) {close(newfd); return;}
        printf("pollserver: new connection from %s on socket %d\n",
               inet_ntop2(&remoteaddr, remoteIP, sizeof remoteIP),
               newfd);
    }

}

static void remove_connection(struct pollfd *pfds, Conn *cons, int *pfd_i, int *fd_count) {
    close(pfds[*pfd_i].fd);
    pfds[*pfd_i].fd = pfds[*fd_count-1].fd;
    pfds[*fd_count-1].fd = -1;
    pfds[*pfd_i].revents = 0;
    close_client_store(&cons[*pfd_i].kvs);
    cons[*pfd_i] = cons[*fd_count-1];
    memset( &cons[*fd_count-1], 0, sizeof(cons[*fd_count-1]));
    (*fd_count)--;
    (*pfd_i)--;
}

static int send_all(int fd, const char *buf, size_t len) {
    size_t sent = 0;
    while (sent < len) {
        //printf("sent %d bytes, of %d\n", (int)sent, (int)len);
        ssize_t n = send(fd, buf + sent, len-sent, 0);
        if (n < 0) {
            if (errno == EINTR) return -1;
            continue;
        }
        sent += n;
    }
    printf("pollserver: sent to fd %d: %d bytes\n", fd,
               (int)sent);
    return 0;
}

static void handle_client_data(int *fd_count,
                                struct pollfd *pfds, int *pfd_i, Conn *cons) {

    int sender_fd = pfds[*pfd_i].fd;
    Conn *sender_c = &cons[*pfd_i];
    size_t space = sizeof(sender_c->in_buf) - sender_c->len ;
    if (space == 0) {
        remove_connection(pfds, cons, pfd_i, fd_count);
        return;
    }
    ssize_t nbytes = recv( sender_fd, sender_c->in_buf + sender_c->len, space , 0);
    size_t off = 0;

    if (nbytes <= 0 ) {
        if (nbytes == 0) {
            printf("pollserver: socket %d hung up\n", sender_fd);
        } else {
            perror("recv");
        }

        remove_connection(pfds, cons, pfd_i, fd_count);

    } else {

        char *rep =strchr(sender_c->in_buf, '\r');
        if (rep != NULL) {
            *rep = ' ';
        }
        printf("pollserver: recv from fd %d: %.*s\n", sender_fd,
               (int)nbytes, sender_c->in_buf + sender_c->len);

        sender_c->len += nbytes;

        while (off < sender_c->len )
        {
            char *s = sender_c->in_buf + off;
            size_t remaining = sender_c->len - off;

            char *end = memchr(s, '\n', remaining);
            if (!end) break;
            *end = '\0';
            if (end > s && *(end-1) == '\r') *(end-1) = '\0';

            process_command(&sender_c->kvs, s, sender_c->out_buf);
            sender_c->out_buf[strlen(sender_c->out_buf)+1] = '\0';
            sender_c->out_buf[strlen(sender_c->out_buf)] = '\n';
            int send_success = send_all(sender_fd, sender_c->out_buf, strlen(sender_c->out_buf));
            if (send_success < 0) {
                printf("pollserver: connection removed (%d)", sender_fd);
                remove_connection(pfds, cons, pfd_i, fd_count);
            }
            off += (size_t)(end - s) + 1;
        }

        if (off > 0){
            memmove(sender_c->in_buf, sender_c->in_buf + off, sender_c->len - off);
            sender_c->len -= off;
            off = 0;
        }
    }
}

void process_connections(int listener, int *fd_count, int *fd_size,
                        struct pollfd **pfds, Conn **cons) {

    for (int i = 0; i < *fd_count; i++) {
        if ((*pfds)[i].revents & (POLLERR | POLLNVAL)) {
            if ((*pfds)[i].fd != listener) {
                remove_connection(*pfds, *cons, &i, fd_count);
            }
            continue;
        }
        if ((*pfds)[i].revents & (POLLIN|POLLHUP)) {
            //either a new connection or an existing connection
            if ((*pfds)[i].fd == listener) {
                handle_new_connection(listener, fd_count, fd_size, pfds, cons);
            } else {
                handle_client_data(fd_count, *pfds, &i, *cons);
            }

        }

    }
}