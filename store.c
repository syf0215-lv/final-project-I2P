#include "store.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void strip_newline(char *str) {
    size_t len = strlen(str);
    while (len > 0 && (str[len - 1] == '\n' || str[len - 1] == '\r')) {
        str[--len] = '\0';
    }
}

static Product *find_product(const Store *s, const char *pid) {
    Product *curr = s->products;
    while (curr != NULL) {
        int cmp = strcmp(curr->id, pid);
        if (cmp == 0) return curr;
        if (cmp > 0) return NULL;
        curr = curr->next;
    }
    return NULL;
}

static Product *get_or_create_product(Store *s, const char *pid, const char *name) {
    Product *prev = NULL;
    Product *curr = s->products;
    while (curr != NULL && strcmp(curr->id, pid) < 0) {
        prev = curr;
        curr = curr->next;
    }
    if (curr != NULL && strcmp(curr->id, pid) == 0) {
        return curr;
    }

    Product *p = (Product *)malloc(sizeof(Product));
    if (p == NULL) exit(1);
    strcpy(p->id, pid);
    strcpy(p->name, name);
    p->price = -1;
    p->batch_head = NULL;
    p->batch_tail = NULL;
    p->next = curr;

    if (prev == NULL) {
        s->products = p;
    } else {
        prev->next = p;
    }
    return p;
}

static void append_batch(Product *p, int batch_id, int qty, int unit_cost) {
    Batch *b = (Batch *)malloc(sizeof(Batch));
    if (b == NULL) exit(1);
    b->id = batch_id;
    b->qty = qty;
    b->unit_cost = unit_cost;
    b->next = NULL;

    if (p->batch_tail == NULL) {
        p->batch_head = b;
    } else {
        p->batch_tail->next = b;
    }
    p->batch_tail = b;
}

static void remove_first_batch(Product *p) {
    Batch *b = p->batch_head;
    if (b == NULL) return;
    p->batch_head = b->next;
    if (p->batch_head == NULL) {
        p->batch_tail = NULL;
    }
    free(b);
}

static int product_total_stock(const Product *p) {
    int total = 0;
    const Batch *b = p->batch_head;
    while (b != NULL) {
        total += b->qty;
        b = b->next;
    }
    return total;
}

static int take_fifo_stock(Product *p, int qty_needed) {
    int cost = 0;
    while (qty_needed > 0 && p->batch_head != NULL) {
        Batch *b = p->batch_head;
        int take = (b->qty < qty_needed) ? b->qty : qty_needed;
        cost += take * b->unit_cost;
        b->qty -= take;
        qty_needed -= take;
        if (b->qty == 0) {
            remove_first_batch(p);
        }
    }
    return cost;
}

static Cart *find_cart(const Store *s, const char *cid) {
    Cart *curr = s->carts;
    while (curr != NULL) {
        if (strcmp(curr->id, cid) == 0) return curr;
        curr = curr->next;
    }
    return NULL;
}

static void close_cart(Store *s, const char *cid) {
    Cart *prev = NULL;
    Cart *curr = s->carts;
    while (curr != NULL && strcmp(curr->id, cid) != 0) {
        prev = curr;
        curr = curr->next;
    }
    if (curr == NULL) return;

    if (prev == NULL) {
        s->carts = curr->next;
    } else {
        prev->next = curr->next;
    }

    CartItem *item = curr->items;
    while (item != NULL) {
        CartItem *next_item = item->next;
        free(item);
        item = next_item;
    }
    free(curr);
}

static void clear_all_carts(Store *s) {
    while (s->carts != NULL) {
        close_cart(s, s->carts->id);
    }
}

static void clear_all_products(Store *s) {
    Product *p = s->products;
    while (p != NULL) {
        Product *next_p = p->next;
        while (p->batch_head != NULL) {
            remove_first_batch(p);
        }
        free(p);
        p = next_p;
    }
    s->products = NULL;
}

void store_init(Store *s) {
    s->products = NULL;
    s->carts = NULL;
    s->promo.active = 0;
    s->promo.pid_a[0] = '\0';
    s->promo.min_qty_a = 0;
    s->promo.pid_b[0] = '\0';
    s->promo.percent_b = 100;
    s->next_batch_id = 1;
    s->revenue = 0;
    s->cogs = 0;
    s->gift_cost = 0;
}

void store_free_all(Store *s) {
    clear_all_carts(s);
    clear_all_products(s);
}

void cmd_import(Store *s, const char *filename) {
    FILE *fp = fopen(filename, "r");
    if (fp == NULL) {
        printf("ERR FILE_OPEN\n");
        return;
    }

    char line[256];
    int count = 0;
    while (fgets(line, sizeof(line), fp) != NULL) {
        strip_newline(line);
        if (line[0] == '\0') continue;

        char *sep1 = strstr(line, "###");
        if (sep1 == NULL) continue;
        char *sep2 = strstr(sep1 + 3, "@@@");
        if (sep2 == NULL) continue;
        char *sep3 = strstr(sep2 + 3, "&&&");
        if (sep3 == NULL) continue;

        *sep1 = '\0';
        *sep2 = '\0';
        *sep3 = '\0';

        const char *pid = line;
        const char *name = sep1 + 3;
        int qty = atoi(sep2 + 3);
        int unit_cost = atoi(sep3 + 3);

        Product *p = get_or_create_product(s, pid, name);
        append_batch(p, s->next_batch_id++, qty, unit_cost);
        count++;
    }

    fclose(fp);
    printf("OK IMPORT %d\n", count);
}

void cmd_price(Store *s, const char *pid, int price) {
    Product *p = find_product(s, pid);
    if (p == NULL) {
        printf("ERR NO_PRODUCT\n");
        return;
    }
    p->price = price;
    printf("OK PRICE %s %d\n", pid, price);
}

void cmd_promo(Store *s, const char *pid_a, int min_qty, const char *pid_b, int percent) {
    s->promo.active = 1;
    strcpy(s->promo.pid_a, pid_a);
    s->promo.min_qty_a = min_qty;
    strcpy(s->promo.pid_b, pid_b);
    s->promo.percent_b = percent;
    printf("OK PROMO\n");
}

void cmd_cart(Store *s, const char *cid) {
    Cart *c = (Cart *)malloc(sizeof(Cart));
    if (c == NULL) exit(1);
    strcpy(c->id, cid);
    c->items = NULL;
    c->next = s->carts;
    s->carts = c;
    printf("OK CART %s\n", cid);
}

void cmd_add(Store *s, const char *cid, const char *pid, int qty) {
    Cart *c = find_cart(s, cid);
    if (c == NULL) {
        printf("ERR NO_CART\n");
        return;
    }
    Product *p = find_product(s, pid);
    if (p == NULL) {
        printf("ERR NO_PRODUCT\n");
        return;
    }

    CartItem *prev = NULL;
    CartItem *curr = c->items;
    while (curr != NULL && strcmp(curr->pid, pid) < 0) {
        prev = curr;
        curr = curr->next;
    }

    int total_qty;
    if (curr != NULL && strcmp(curr->pid, pid) == 0) {
        curr->qty += qty;
        total_qty = curr->qty;
    } else {
        CartItem *item = (CartItem *)malloc(sizeof(CartItem));
        if (item == NULL) exit(1);
        strcpy(item->pid, pid);
        item->qty = qty;
        item->next = curr;
        if (prev == NULL) {
            c->items = item;
        } else {
            prev->next = item;
        }
        total_qty = qty;
    }

    printf("OK ADD %s %s %d\n", cid, pid, total_qty);
}

void cmd_checkout(Store *s, const char *cid) {
    Cart *c = find_cart(s, cid);
    if (c == NULL) {
        printf("ERR NO_CART\n");
        return;
    }

    
    CartItem *it = c->items;
    while (it != NULL) {
        Product *p = find_product(s, it->pid);
        if (p == NULL || p->price < 0) {
            printf("ERR NO_PRICE\n");
            close_cart(s, cid);
            return;
        }
        if (product_total_stock(p) < it->qty) {
            printf("ERR INSUFFICIENT %s\n", p->id);
            close_cart(s, cid);
            return;
        }
        it = it->next;
    }

    
    int promo_qualified = 0;
    if (s->promo.active) {
        it = c->items;
        while (it != NULL) {
            if (strcmp(it->pid, s->promo.pid_a) == 0 && it->qty >= s->promo.min_qty_a) {
                promo_qualified = 1;
                break;
            }
            it = it->next;
        }
    }

    
    printf("RECEIPT %s\n", cid);
    int total = 0;
    int cost = 0;

    it = c->items;
    while (it != NULL) {
        Product *p = find_product(s, it->pid);
        int pct = 100;
        if (promo_qualified && strcmp(it->pid, s->promo.pid_b) == 0) {
            pct = s->promo.percent_b;
        }

        int subtotal = (p->price * it->qty * pct + 50) / 100;
        total += subtotal;
        cost += take_fifo_stock(p, it->qty);

        if (pct < 100) {
            printf("  %s x%d @%d *%d%% = %d\n", p->id, it->qty, p->price, pct, subtotal);
        } else {
            printf("  %s x%d @%d = %d\n", p->id, it->qty, p->price, subtotal);
        }
        it = it->next;
    }

    printf("TOTAL %d\n", total);
    printf("COST %d\n", cost);

    /* Step 4: Pilih hadiah (1 hadiah tiap kelipatan penuh 1000 dari TOTAL) */
    int gifts_earned = total / 1000;
    int gifts_given = 0;
    int gift_cost = 0;

    for (int g = 0; g < gifts_earned; g++) {
        Product *best = NULL;
        int best_diff = 0;

        Product *p = s->products;
        while (p != NULL) {
            if (p->price >= 0 && p->batch_head != NULL) {
                int diff = p->price - p->batch_head->unit_cost;
                if (best == NULL || diff < best_diff) {
                    best = p;
                    best_diff = diff;
                }
            }
            p = p->next;
        }

        if (best == NULL) {
            break;
        }

        int ucost = take_fifo_stock(best, 1);
        gift_cost += ucost;
        gifts_given++;
        printf("GIFT %s @%d\n", best->id, ucost);
    }

    if (gifts_given == 0) {
        printf("GIFT none\n");
    }
    if (gifts_given < gifts_earned) {
        printf("GIFT_SHORT %d\n", gifts_earned - gifts_given);
    }

    
    int profit = total - cost - gift_cost;
    printf("PROFIT %d\n", profit);

    s->revenue += total;
    s->cogs += cost;
    s->gift_cost += gift_cost;

    close_cart(s, cid);
}

void cmd_query(const Store *s, const char *pid) {
    const Product *p = find_product(s, pid);
    if (p == NULL) {
        printf("ERR NO_PRODUCT\n");
        return;
    }

    int stock = product_total_stock(p);
    if (p->price < 0) {
        printf("QUERY %s %s price=none stock=%d\n", p->id, p->name, stock);
    } else {
        printf("QUERY %s %s price=%d stock=%d\n", p->id, p->name, p->price, stock);
    }

    const Batch *b = p->batch_head;
    while (b != NULL) {
        printf("  #%d qty=%d cost=%d\n", b->id, b->qty, b->unit_cost);
        b = b->next;
    }
}

void cmd_report(const Store *s) {
    printf("REPORT\n");
    const Product *p = s->products;
    while (p != NULL) {
        int stock = 0;
        int value = 0;
        const Batch *b = p->batch_head;
        while (b != NULL) {
            stock += b->qty;
            value += b->qty * b->unit_cost;
            b = b->next;
        }
        if (stock > 0) {
            printf("  %s stock=%d value=%d\n", p->id, stock, value);
        }
        p = p->next;
    }

    int profit = s->revenue - s->cogs - s->gift_cost;
    printf("REVENUE %d\n", s->revenue);
    printf("COGS %d\n", s->cogs);
    printf("GIFTCOST %d\n", s->gift_cost);
    printf("PROFIT %d\n", profit);
}

void cmd_save(const Store *s, const char *filename) {
    FILE *fp = fopen(filename, "w");
    if (fp == NULL) {
        printf("ERR FILE_OPEN\n");
        return;
    }

    fprintf(fp, "NEXT_BATCH %d\n", s->next_batch_id);

    int prod_count = 0;
    int batch_count = 0;
    const Product *p = s->products;
    while (p != NULL) {
        prod_count++;
        const Batch *b = p->batch_head;
        while (b != NULL) {
            if (b->qty > 0) batch_count++;
            b = b->next;
        }
        p = p->next;
    }

    fprintf(fp, "PRODUCTS %d\n", prod_count);
    p = s->products;
    while (p != NULL) {
        fprintf(fp, "%s %d\n", p->id, p->price);
        fprintf(fp, "%s\n", p->name);
        p = p->next;
    }

    if (s->promo.active) {
        fprintf(fp, "PROMO 1\n");
        fprintf(fp, "%s %d %s %d\n",
                s->promo.pid_a, s->promo.min_qty_a,
                s->promo.pid_b, s->promo.percent_b);
    } else {
        fprintf(fp, "PROMO 0\n");
    }

    fprintf(fp, "TOTALS %d %d %d\n", s->revenue, s->cogs, s->gift_cost);

    fprintf(fp, "BATCHES %d\n", batch_count);
    p = s->products;
    while (p != NULL) {
        const Batch *b = p->batch_head;
        while (b != NULL) {
            if (b->qty > 0) {
                fprintf(fp, "%s %d %d %d\n", p->id, b->id, b->qty, b->unit_cost);
            }
            b = b->next;
        }
        p = p->next;
    }

    fclose(fp);
    printf("OK SAVE\n");
}

void cmd_load(Store *s, const char *filename) {
    FILE *fp = fopen(filename, "r");
    if (fp == NULL) {
        printf("ERR FILE_OPEN\n");
        return;
    }

    clear_all_carts(s);
    clear_all_products(s);
    s->promo.active = 0;

    char line[256];
    int next_batch = 1;
    if (fgets(line, sizeof(line), fp) != NULL) {
        sscanf(line, "NEXT_BATCH %d", &next_batch);
    }
    s->next_batch_id = next_batch;

    int prod_count = 0;
    if (fgets(line, sizeof(line), fp) != NULL) {
        sscanf(line, "PRODUCTS %d", &prod_count);
    }
    for (int i = 0; i < prod_count; i++) {
        char pid[16];
        int price = -1;
        char name[64] = "";

        if (fgets(line, sizeof(line), fp) != NULL) {
            sscanf(line, "%15s %d", pid, &price);
        }
        if (fgets(line, sizeof(line), fp) != NULL) {
            strip_newline(line);
            strncpy(name, line, 31);
            name[31] = '\0';
        }
        Product *p = get_or_create_product(s, pid, name);
        p->price = price;
    }

    int promo_count = 0;
    if (fgets(line, sizeof(line), fp) != NULL) {
        sscanf(line, "PROMO %d", &promo_count);
    }
    if (promo_count == 1 && fgets(line, sizeof(line), fp) != NULL) {
        s->promo.active = 1;
        sscanf(line, "%15s %d %15s %d",
               s->promo.pid_a, &s->promo.min_qty_a,
               s->promo.pid_b, &s->promo.percent_b);
    }

    if (fgets(line, sizeof(line), fp) != NULL) {
        sscanf(line, "TOTALS %d %d %d", &s->revenue, &s->cogs, &s->gift_cost);
    }

    int batch_count = 0;
    if (fgets(line, sizeof(line), fp) != NULL) {
        sscanf(line, "BATCHES %d", &batch_count);
    }
    for (int i = 0; i < batch_count; i++) {
        char pid[16];
        int batch_id = 0, qty = 0, unit_cost = 0;
        if (fgets(line, sizeof(line), fp) != NULL) {
            sscanf(line, "%15s %d %d %d", pid, &batch_id, &qty, &unit_cost);
            Product *p = find_product(s, pid);
            if (p != NULL) {
                append_batch(p, batch_id, qty, unit_cost);
            }
        }
    }

    fclose(fp);
    printf("OK LOAD\n");
}