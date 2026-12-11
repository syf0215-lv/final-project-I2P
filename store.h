#ifndef STORE_H
#define STORE_H

typedef struct Batch {
    int id;
    int qty;
    int unit_cost;
    struct Batch *next;
} Batch;

typedef struct Product {
    char id[16];
    char name[32];
    int price;          
    Batch *batch_head;
    Batch *batch_tail;
    struct Product *next;
} Product;

typedef struct CartItem {
    char pid[16];
    int qty;
    struct CartItem *next;
} CartItem;

typedef struct Cart {
    char id[16];
    CartItem *items;
    struct Cart *next;
} Cart;

typedef struct {
    int active;
    char pid_a[16];
    int min_qty_a;
    char pid_b[16];
    int percent_b;
} Promotion;

typedef struct {
    Product *products;
    Cart *carts;
    Promotion promo;
    int next_batch_id;
    int revenue;
    int cogs;
    int gift_cost;
} Store;

void store_init(Store *s);
void store_free_all(Store *s);

void cmd_import(Store *s, const char *filename);
void cmd_price(Store *s, const char *pid, int price);
void cmd_promo(Store *s, const char *pid_a, int min_qty, const char *pid_b, int percent);
void cmd_cart(Store *s, const char *cid);
void cmd_add(Store *s, const char *cid, const char *pid, int qty);
void cmd_checkout(Store *s, const char *cid);
void cmd_query(const Store *s, const char *pid);
void cmd_report(const Store *s);
void cmd_save(const Store *s, const char *filename);
void cmd_load(Store *s, const char *filename);

#endif