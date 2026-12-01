#include "command_processor.h"
#include "door.h"
#include "get.h"
#include "helpers.h"
#include "print_store.h"
#include "put.h"
#include "remove.h"
#include "optimize_log.h"

int process_command(KVStore **kvs, char buffer[MAX_CLIENT_REQ_LEN], char reply_buf[MAX_CLIENT_REQ_LEN]) {

    char *op = strtok(buffer, " \t\r\n");
    if (op == NULL) {
        snprintf(reply_buf,  MAX_CLIENT_REQ_LEN, "ERR empty command");
        return 0;
    }
    if (*kvs == NULL && strcmp(op, "OPEN") == 0) {
        int open_ret = 0;
        char *name = strtok(NULL, " \t\r\n");
        size_t len;
        char *filename = NULL;

        snprintf(reply_buf,  MAX_CLIENT_REQ_LEN, "ERR file unavailable");
        if (name == NULL) goto opendone;
        if (strlen(name) > 32
            || strchr(name, '.') != NULL
            || strchr(name, '/') != NULL) goto opendone;
        len =  strlen("files/User_files/") + 1 + strlen(name) + 4 + 1;
        filename = calloc( len, 1);
        if (filename == NULL) goto opendone;
        snprintf(filename, len, "%s%s.bin", "files/User_files/", name);
        if (kv_get(openkv, filename)) goto opendone;
        *kvs = kv_open(filename);   //setiranje kv'a koji nije prije postojao
        if (*kvs == NULL) {
            snprintf(reply_buf, MAX_CLIENT_REQ_LEN, "ERR corrupt file");
            goto opendone;
        }
        int putsuccess = kv_put(openkv, (*kvs)->path, "1");
        if (putsuccess == -1) {
            snprintf(reply_buf, MAX_CLIENT_REQ_LEN, "ERR file unavailable");
            kv_close(kvs);
            goto opendone;
        }
        snprintf(reply_buf, MAX_CLIENT_REQ_LEN, "OK");
        open_ret = 0;

        opendone:
            free(filename);
            return open_ret;
    }

    if (*kvs != NULL && strcmp(op, "OPEN") == 0) {
        snprintf(reply_buf, MAX_CLIENT_REQ_LEN, "ERR already open");
        return 0;
    }

    if (*kvs == NULL) {
        snprintf(reply_buf,  MAX_CLIENT_REQ_LEN, "ERR store not open");
        return 0;
    }

    uint8_t operation = 0;
    if (strcmp(op, "PUT") == 0) {
        operation = OP_PUT;
    } else if (strcmp(op, "DELETE") == 0){
        operation = OP_DELETE;
    }

    if (operation == OP_DELETE) {
        char *key = NULL;
        int success;
        int delete_ret = 0;

        key = strtok(NULL, " \t\r\n\0");
        if (key == NULL || strlen(key) > MAX_KEY_LEN) {
            snprintf(reply_buf, MAX_CLIENT_REQ_LEN, "ERR keyname");
            goto deletedone;
        }
        success = kv_delete(*kvs, key);
        if (success == 0) {
            snprintf(reply_buf, MAX_CLIENT_REQ_LEN, "OK");
            goto deletedone;
        }

        snprintf(reply_buf, MAX_CLIENT_REQ_LEN, "ERR unknown key");
        delete_ret = 0;

        deletedone:
            return delete_ret;
    }


    if (operation == OP_PUT) {
        char *key = NULL;
        char *value = NULL;
        int success = 0;
        int put_ret = 0;

        key = strtok(NULL, " \t\r\n");
        value = strtok(NULL, "\r\n");
        if (key == NULL || strlen(key) > MAX_KEY_LEN) {
            snprintf(reply_buf, MAX_CLIENT_REQ_LEN, "ERR keyname");
            goto putdone;
        }
        if (value == NULL || strlen(value) > MAX_VALUE_LEN) {
            snprintf(reply_buf, MAX_CLIENT_REQ_LEN, "ERR valuename");
            goto putdone;
        }
        success = kv_put(*kvs, key, value);
        if (success == 0) {
            snprintf(reply_buf, MAX_CLIENT_REQ_LEN, "OK");
            goto putdone;
        }
        snprintf(reply_buf, MAX_CLIENT_REQ_LEN, "ERR storage failure");
        put_ret = -1;
        putdone:
            return put_ret;
    }


    if (strcmp(op, "GET") == 0) {
        char *key = NULL;
        const char *value = NULL;
        int get_ret = 0;

        key = strtok(NULL, " \t\r\n\0");
        if (key == NULL || strlen(key) > MAX_KEY_LEN) {
            snprintf(reply_buf, MAX_CLIENT_REQ_LEN, "ERR keyname");
            goto getdone;
        }
        value = kv_get(*kvs, key);
        if (value == NULL) {
            snprintf(reply_buf, MAX_CLIENT_REQ_LEN, "ERR key not present");
            goto getdone;
        }
        snprintf(reply_buf, MAX_CLIENT_REQ_LEN, "VALUE: %s", value);

        getdone:
            return get_ret;
    }

    /*if (strcmp(op, "pstore") == 0) {
        //kv_print_store(*kvs);
        return 0;
    }*/

    if (strcmp(op, "CLOSE") == 0) {
        close_client_store(kvs);
        snprintf(reply_buf, MAX_CLIENT_REQ_LEN, "OK");
        return 0;
    }

    if (strcmp(op, "OPTLOG") == 0) {
        int success = optimize_log(*kvs);
        if (success == 0) {
            snprintf(reply_buf, MAX_CLIENT_REQ_LEN, "OK");
            return 0;
        }
        snprintf(reply_buf, MAX_CLIENT_REQ_LEN, "ERR storage failure");
        return -1;
    }

    snprintf(reply_buf, MAX_CLIENT_REQ_LEN, "ERR unknown command");
    return 0;
}
