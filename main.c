#include "store.h"
#include <stdio.h>
#include <string.h>

int main(void) {
    Store store;
    store_init(&store);

    char line[256];
    while (fgets(line, sizeof(line), stdin) != NULL) {
        char cmd[32];
        if (sscanf(line, "%31s", cmd) != 1) {
            continue;
        }

        if (strcmp(cmd, "IMPORT") == 0) {
            char file[128];
            if (sscanf(line, "%*s %127s", file) == 1) {
                cmd_import(&store, file);
            }
        } else if (strcmp(cmd, "PRICE") == 0) {
            char pid[16];
            int price;
            if (sscanf(line, "%*s %15s %d", pid, &price) == 2) {
                cmd_price(&store, pid, price);
            }
        } else if (strcmp(cmd, "PROMO") == 0) {
            char a[16], b[16];
            int n, p;
            if (sscanf(line, "%*s %15s %d %15s %d", a, &n, b, &p) == 4) {
                cmd_promo(&store, a, n, b, p);
            }
        } else if (strcmp(cmd, "CART") == 0) {
            char cid[16];
            if (sscanf(line, "%*s %15s", cid) == 1) {
                cmd_cart(&store, cid);
            }
        } else if (strcmp(cmd, "ADD") == 0) {
            char cid[16], pid[16];
            int qty;
            if (sscanf(line, "%*s %15s %15s %d", cid, pid, &qty) == 3) {
                cmd_add(&store, cid, pid, qty);
            }
        } else if (strcmp(cmd, "CHECKOUT") == 0) {
            char cid[16];
            if (sscanf(line, "%*s %15s", cid) == 1) {
                cmd_checkout(&store, cid);
            }
        } else if (strcmp(cmd, "QUERY") == 0) {
            char pid[16];
            if (sscanf(line, "%*s %15s", pid) == 1) {
                cmd_query(&store, pid);
            }
        } else if (strcmp(cmd, "REPORT") == 0) {
            cmd_report(&store);
        } else if (strcmp(cmd, "SAVE") == 0) {
            char file[128];
            if (sscanf(line, "%*s %127s", file) == 1) {
                cmd_save(&store, file);
            }
        } else if (strcmp(cmd, "LOAD") == 0) {
            char file[128];
            if (sscanf(line, "%*s %127s", file) == 1) {
                cmd_load(&store, file);
            }
        } else if (strcmp(cmd, "QUIT") == 0) {
            printf("BYE\n");
            break;
        }
    }

    store_free_all(&store);
    return 0;
}