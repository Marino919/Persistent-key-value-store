#include "command_processor.h"
#include "door.h"
#include "get.h"
#include "helpers.h"
#include "print_store.h"
#include "put.h"
#include "remove.h"
#include "optimize_log.h"

int process_command(KVStore **kvs, char buffer[MAX_CLIENT_REQUEST_LEN]) {

    //if (*kvs == NULL) return -1;

    char full_command[MAX_CLIENT_REQUEST_LEN + 1];
    snprintf(full_command, MAX_CLIENT_REQUEST_LEN, "%s\n", buffer);
    char *op = strtok(buffer, " \t\r\n");
    if (op == NULL) {
        return -1;
    }
    if (*kvs == NULL && strcmp(op, "open") == 0) {
        printf("opening file...\n");
        char *name = strtok(NULL, " \t\r\n");
        if (name == NULL) return -1;
        if (strlen(name) > 32 || strchr(name, '.') != NULL) return -1;
        size_t len =  strlen("files/User_files/") + 1 + strlen(name) + 4 + 1;
        char *filename = calloc( len, 1);
        if (filename == NULL) return -1;
        snprintf(filename, len, "%s%s.bin", "files/User_files/", name);
        if (kv_get(openkv, filename)) {free(filename); return -1;}
        *kvs = kv_open(filename);   //setiranje kv'a koji nije prije postojao
        if (*kvs == NULL) {free(filename); return -1;}
        kv_put(openkv, (*kvs)->path, "1");
        free(filename);
        return 0;
    }

    uint8_t operation = 0;
    if (strcmp(op, "put") == 0) {
        operation = OP_PUT;
    } else if (strcmp(op, "delete") == 0){
        operation = OP_DELETE;
    }

    if (operation == OP_DELETE) {
        char *key = strtok(NULL, " \t\r\n\0");
        if (key == NULL || strlen(key) > MAX_KEY_LEN) {
            printf("-> Key improperly specified\n");
            return 0;
        }
        //printf("-> Deleting key %s", key);
        int success = kv_delete(*kvs, key);
        if (success == 0) {
            printf("-> key [%s] deleted\n", key);
            return 0;
        }

        printf("-> key not found or an error happened\n");
        return -1;
    }


    if (operation == OP_PUT) {
        char *key = strtok(NULL, " \t\r\n");
        char *value = strtok(NULL, " \t\r\n\0");
        if (key == NULL || strlen(key) > MAX_KEY_LEN) {
            printf("-> Key improperly specified\n");
            return 0;
        }
        if (value == NULL || strlen(value) > MAX_VALUE_LEN) {
            printf("-> Value improperly specified\n");
            return 0;
        }
        int success = kv_put(*kvs, key, value);
        //printf("-> Putting value %s in %s", value, key);
        if (success == 0) {
            printf("-> Putting successfull\n");
            return 0;
        }
        printf("->Putting is NOT successfull\n");
        return -1;
    }


    if (strcmp(op, "get") == 0) {
        char *key = strtok(NULL, " \t\r\n\0");
        if (key == NULL || strlen(key) > MAX_KEY_LEN) {
            printf("-> Key improperly specified\n");
            return 0;
        }
        const char *value = kv_get(*kvs, key);
        if (value == NULL) {
            printf("ERROR: key doesnt exist\n");
            return -1;
        }
        printf("ENTRY: [%s]-{%s}\n", key, value);
        return 0;
    }

    if (strcmp(op, "pstore") == 0) {
        kv_print_store(*kvs);
        return 0;
    }

    if (strcmp(op, "close") == 0) {
        kv_print_store(*kvs);
        close_client_store(kvs);
        return -1;
    }

    if (strcmp(op, "optlog") == 0) {
        int success = optimize_log(*kvs);
        if (success == 0) {
            printf("Log successfuly optimized!\n");
            return 0;
        }
        return -1;
    }

    printf("That is not a command!\n");
    return 0;

}
