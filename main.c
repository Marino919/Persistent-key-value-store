#include <stdlib.h>

#include "kv_basic.h"

int main(void) {
    int ok = 1;
    KVStore *kvs= kv_open("log.bin");
    int listener;
    int fd_size = 5;
    int fd_count = 0;
    struct pollfd *pfds = malloc(sizeof *pfds * fd_size);

    struct client_buffer **bufs = calloc(fd_size, sizeof(struct client_buffer *));
    if (bufs == NULL) {
        exit(1);
    }
    for (int i= 0; i < fd_size ; i++) {
        bufs[i] = calloc(MAX_CLIENT_REQUEST_LEN, sizeof(struct client_buffer));
        if (bufs[i] == NULL) {
            exit(1);
        }
    }

    if (kvs == NULL) {
        printf("kv_open FAILED (store opening)");
        exit(1);
    }
    listener = get_listener_socket();
    if (listener == -1) {
        fprintf(stderr, "error getting listening socket\n");
        exit(1);
    }
    pfds[0].fd = listener;
    pfds[0].events = POLLIN;
    fd_count = 1;

    puts("pollserver: waiting for connections...");

    for (;;) {

        int pollcount = poll(pfds, fd_count, -1);

        if (pollcount == -1) {
            perror("poll");
            exit(1);
        }

        process_connections(listener, &fd_count, &fd_size, &pfds, bufs, kvs);

    }



    ok = 0;
    done:
    kv_close(kvs);
    return 0;
}