#ifndef PERSISTENT_KEY_VALUE_STORE_SERVER_HELPERS_H
#define PERSISTENT_KEY_VALUE_STORE_SERVER_HELPERS_H

int get_listener_socket(void);
void process_connections(int listener, int *fd_count, int *fd_size, struct pollfd **pfds, struct client_buffer **bufs, KVStore **kvs);

#endif //PERSISTENT_KEY_VALUE_STORE_SERVER_HELPERS_H