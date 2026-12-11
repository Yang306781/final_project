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
    Batch *head;
    Batch *tail;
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

typedef struct Store {
    Product *products;
    Cart *carts;
    int has_promo;
    char promo_a[16];
    int promo_n;
    char promo_b[16];
    int promo_p;
    int revenue;
    int cogs;
    int gift_cost;
    int next_batch_id;
} Store;

void store_init(Store *s);
void store_free(Store *s);

void cmd_import(Store *s, const char *filename);
void cmd_price(Store *s, const char *pid, int price);
void cmd_promo(Store *s, const char *a, int n, const char *b, int p);
void cmd_cart(Store *s, const char *cid);
void cmd_add(Store *s, const char *cid, const char *pid, int qty);
void cmd_checkout(Store *s, const char *cid);
void cmd_query(const Store *s, const char *pid);
void cmd_report(const Store *s);
void cmd_save(const Store *s, const char *filename);
void cmd_load(Store *s, const char *filename);

#endif