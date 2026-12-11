#include "store.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void strip_newline(char *s) {
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r')) {
        s[--len] = '\0';
    }
}

static Product *find_product(const Store *s, const char *pid) {
    for (Product *p = s->products; p != NULL; p = p->next) {
        int cmp = strcmp(p->id, pid);
        if (cmp == 0) {
            return p;
        }
        if (cmp > 0) {
            break;
        }
    }
    return NULL;
}

static Product *get_or_create_product(Store *s, const char *pid, const char *name) {
    Product *prev = NULL;
    Product *curr = s->products;

    while (curr != NULL) {
        int cmp = strcmp(curr->id, pid);
        if (cmp == 0) {
            return curr;
        }
        if (cmp > 0) {
            break;
        }
        prev = curr;
        curr = curr->next;
    }

    Product *p = (Product *)malloc(sizeof(Product));
    if (p == NULL) {
        exit(1);
    }
    snprintf(p->id, sizeof(p->id), "%s", pid);
    snprintf(p->name, sizeof(p->name), "%s", name);
    p->price = -1;
    p->head = NULL;
    p->tail = NULL;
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
    if (b == NULL) {
        exit(1);
    }
    b->id = batch_id;
    b->qty = qty;
    b->unit_cost = unit_cost;
    b->next = NULL;

    if (p->tail == NULL) {
        p->head = b;
    } else {
        p->tail->next = b;
    }
    p->tail = b;
}

static int get_product_stock(const Product *p) {
    int total = 0;
    for (const Batch *b = p->head; b != NULL; b = b->next) {
        total += b->qty;
    }
    return total;
}

static int take_fifo(Product *p, int qty) {
    int cost = 0;
    while (qty > 0 && p->head != NULL) {
        Batch *b = p->head;
        int take = (b->qty < qty) ? b->qty : qty;
        cost += take * b->unit_cost;
        b->qty -= take;
        qty -= take;
        if (b->qty == 0) {
            p->head = b->next;
            if (p->head == NULL) {
                p->tail = NULL;
            }
            free(b);
        }
    }
    return cost;
}

static void free_products(Product *head) {
    while (head != NULL) {
        Product *next_p = head->next;
        Batch *b = head->head;
        while (b != NULL) {
            Batch *next_b = b->next;
            free(b);
            b = next_b;
        }
        free(head);
        head = next_p;
    }
}

static void free_cart_items(CartItem *head) {
    while (head != NULL) {
        CartItem *next = head->next;
        free(head);
        head = next;
    }
}

static void free_carts(Cart *head) {
    while (head != NULL) {
        Cart *next = head->next;
        free_cart_items(head->items);
        free(head);
        head = next;
    }
}

static Cart *find_cart(const Store *s, const char *cid) {
    for (Cart *c = s->carts; c != NULL; c = c->next) {
        if (strcmp(c->id, cid) == 0) {
            return c;
        }
    }
    return NULL;
}

static void close_cart(Store *s, const char *cid) {
    Cart *prev = NULL;
    Cart *curr = s->carts;
    while (curr != NULL) {
        if (strcmp(curr->id, cid) == 0) {
            if (prev == NULL) {
                s->carts = curr->next;
            } else {
                prev->next = curr->next;
            }
            free_cart_items(curr->items);
            free(curr);
            return;
        }
        prev = curr;
        curr = curr->next;
    }
}

void store_init(Store *s) {
    s->products = NULL;
    s->carts = NULL;
    s->has_promo = 0;
    s->promo_a[0] = '\0';
    s->promo_n = 0;
    s->promo_b[0] = '\0';
    s->promo_p = 100;
    s->revenue = 0;
    s->cogs = 0;
    s->gift_cost = 0;
    s->next_batch_id = 1;
}

void store_free(Store *s) {
    free_products(s->products);
    free_carts(s->carts);
    store_init(s);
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
        if (line[0] == '\0') {
            continue;
        }

        char *p1 = strstr(line, "###");
        if (p1 == NULL) continue;
        char *p2 = strstr(p1 + 3, "@@@");
        if (p2 == NULL) continue;
        char *p3 = strstr(p2 + 3, "&&&");
        if (p3 == NULL) continue;

        char pid[16];
        char name[32];
        size_t pid_len = (size_t)(p1 - line);
        size_t name_len = (size_t)(p2 - (p1 + 3));

        if (pid_len >= sizeof(pid)) pid_len = sizeof(pid) - 1;
        if (name_len >= sizeof(name)) name_len = sizeof(name) - 1;

        memcpy(pid, line, pid_len);
        pid[pid_len] = '\0';

        memcpy(name, p1 + 3, name_len);
        name[name_len] = '\0';

        int qty = (int)strtol(p2 + 3, NULL, 10);
        int unit_cost = (int)strtol(p3 + 3, NULL, 10);

        Product *prod = get_or_create_product(s, pid, name);
        append_batch(prod, s->next_batch_id++, qty, unit_cost);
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

void cmd_promo(Store *s, const char *a, int n, const char *b, int p) {
    s->has_promo = 1;
    snprintf(s->promo_a, sizeof(s->promo_a), "%s", a);
    s->promo_n = n;
    snprintf(s->promo_b, sizeof(s->promo_b), "%s", b);
    s->promo_p = p;
    printf("OK PROMO\n");
}

void cmd_cart(Store *s, const char *cid) {
    Cart *c = (Cart *)malloc(sizeof(Cart));
    if (c == NULL) {
        exit(1);
    }
    snprintf(c->id, sizeof(c->id), "%s", cid);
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
    if (find_product(s, pid) == NULL) {
        printf("ERR NO_PRODUCT\n");
        return;
    }

    CartItem *prev = NULL;
    CartItem *curr = c->items;
    while (curr != NULL) {
        int cmp = strcmp(curr->pid, pid);
        if (cmp == 0) {
            curr->qty += qty;
            printf("OK ADD %s %s %d\n", cid, pid, curr->qty);
            return;
        }
        if (cmp > 0) {
            break;
        }
        prev = curr;
        curr = curr->next;
    }

    CartItem *item = (CartItem *)malloc(sizeof(CartItem));
    if (item == NULL) {
        exit(1);
    }
    snprintf(item->pid, sizeof(item->pid), "%s", pid);
    item->qty = qty;
    item->next = curr;

    if (prev == NULL) {
        c->items = item;
    } else {
        prev->next = item;
    }
    printf("OK ADD %s %s %d\n", cid, pid, item->qty);
}

void cmd_checkout(Store *s, const char *cid) {
    Cart *c = find_cart(s, cid);
    if (c == NULL) {
        printf("ERR NO_CART\n");
        return;
    }

    for (CartItem *it = c->items; it != NULL; it = it->next) {
        Product *p = find_product(s, it->pid);
        if (p == NULL || p->price == -1) {
            printf("ERR NO_PRICE\n");
            close_cart(s, cid);
            return;
        }
        if (get_product_stock(p) < it->qty) {
            printf("ERR INSUFFICIENT %s\n", it->pid);
            close_cart(s, cid);
            return;
        }
    }

    int promo_active = 0;
    if (s->has_promo) {
        for (CartItem *it = c->items; it != NULL; it = it->next) {
            if (strcmp(it->pid, s->promo_a) == 0 && it->qty >= s->promo_n) {
                promo_active = 1;
                break;
            }
        }
    }

    printf("RECEIPT %s\n", cid);

    int total = 0;
    int cost = 0;

    for (CartItem *it = c->items; it != NULL; it = it->next) {
        Product *p = find_product(s, it->pid);
        int discount = (promo_active && strcmp(it->pid, s->promo_b) == 0) ? s->promo_p : 100;
        int subtotal = (int)(((long long)p->price * it->qty * discount + 50) / 100);
        total += subtotal;
        cost += take_fifo(p, it->qty);

        if (discount != 100) {
            printf("  %s x%d @%d *%d%% = %d\n", p->id, it->qty, p->price, discount, subtotal);
        } else {
            printf("  %s x%d @%d = %d\n", p->id, it->qty, p->price, subtotal);
        }
    }

    printf("TOTAL %d\n", total);
    printf("COST %d\n", cost);

    int gifts_earned = total / 1000;
    int gifts_given = 0;
    int gift_cost = 0;

    for (int g = 0; g < gifts_earned; g++) {
        Product *best = NULL;
        int best_margin = 0;

        for (Product *p = s->products; p != NULL; p = p->next) {
            if (p->price != -1 && p->head != NULL) {
                int margin = p->price - p->head->unit_cost;
                if (best == NULL || margin < best_margin) {
                    best = p;
                    best_margin = margin;
                }
            }
        }

        if (best == NULL) {
            break;
        }

        int unit_cost = best->head->unit_cost;
        take_fifo(best, 1);
        gift_cost += unit_cost;
        gifts_given++;
        printf("GIFT %s @%d\n", best->id, unit_cost);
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
    Product *p = find_product(s, pid);
    if (p == NULL) {
        printf("ERR NO_PRODUCT\n");
        return;
    }

    int stock = get_product_stock(p);
    if (p->price == -1) {
        printf("QUERY %s %s price=none stock=%d\n", p->id, p->name, stock);
    } else {
        printf("QUERY %s %s price=%d stock=%d\n", p->id, p->name, p->price, stock);
    }

    for (const Batch *b = p->head; b != NULL; b = b->next) {
        printf("  #%d qty=%d cost=%d\n", b->id, b->qty, b->unit_cost);
    }
}

void cmd_report(const Store *s) {
    printf("REPORT\n");
    for (const Product *p = s->products; p != NULL; p = p->next) {
        int stock = 0;
        int value = 0;
        for (const Batch *b = p->head; b != NULL; b = b->next) {
            stock += b->qty;
            value += b->qty * b->unit_cost;
        }
        if (stock > 0) {
            printf("  %s stock=%d value=%d\n", p->id, stock, value);
        }
    }
    printf("REVENUE %d\n", s->revenue);
    printf("COGS %d\n", s->cogs);
    printf("GIFTCOST %d\n", s->gift_cost);
    printf("PROFIT %d\n", s->revenue - s->cogs - s->gift_cost);
}

void cmd_save(const Store *s, const char *filename) {
    FILE *fp = fopen(filename, "w");
    if (fp == NULL) {
        printf("ERR FILE_OPEN\n");
        return;
    }

    int product_count = 0;
    int batch_count = 0;
    for (const Product *p = s->products; p != NULL; p = p->next) {
        product_count++;
        for (const Batch *b = p->head; b != NULL; b = b->next) {
            if (b->qty > 0) {
                batch_count++;
            }
        }
    }

    fprintf(fp, "NEXT_BATCH %d\n", s->next_batch_id);
    fprintf(fp, "PRODUCTS %d\n", product_count);
    for (const Product *p = s->products; p != NULL; p = p->next) {
        fprintf(fp, "%s %d\n", p->id, p->price);
        fprintf(fp, "%s\n", p->name);
    }

    fprintf(fp, "PROMO %d\n", s->has_promo);
    if (s->has_promo) {
        fprintf(fp, "%s %d %s %d\n", s->promo_a, s->promo_n, s->promo_b, s->promo_p);
    }

    fprintf(fp, "TOTALS %d %d %d\n", s->revenue, s->cogs, s->gift_cost);

    fprintf(fp, "BATCHES %d\n", batch_count);
    for (const Product *p = s->products; p != NULL; p = p->next) {
        for (const Batch *b = p->head; b != NULL; b = b->next) {
            if (b->qty > 0) {
                fprintf(fp, "%s %d %d %d\n", p->id, b->id, b->qty, b->unit_cost);
            }
        }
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

    store_free(s);

    char line[256];

    if (fgets(line, sizeof(line), fp) != NULL) {
        sscanf(line, "NEXT_BATCH %d", &s->next_batch_id);
    }

    int product_count = 0;
    if (fgets(line, sizeof(line), fp) != NULL) {
        sscanf(line, "PRODUCTS %d", &product_count);
    }

    for (int i = 0; i < product_count; i++) {
        char pid[16] = "";
        int price = -1;
        char name[32] = "";

        if (fgets(line, sizeof(line), fp) != NULL) {
            sscanf(line, "%15s %d", pid, &price);
        }
        if (fgets(line, sizeof(line), fp) != NULL) {
            strip_newline(line);
            snprintf(name, sizeof(name), "%s", line);
        }

        Product *p = get_or_create_product(s, pid, name);
        p->price = price;
    }

    int promo_count = 0;
    if (fgets(line, sizeof(line), fp) != NULL) {
        sscanf(line, "PROMO %d", &promo_count);
    }
    if (promo_count == 1 && fgets(line, sizeof(line), fp) != NULL) {
        s->has_promo = 1;
        sscanf(line, "%15s %d %15s %d", s->promo_a, &s->promo_n, s->promo_b, &s->promo_p);
    }

    if (fgets(line, sizeof(line), fp) != NULL) {
        sscanf(line, "TOTALS %d %d %d", &s->revenue, &s->cogs, &s->gift_cost);
    }

    int batch_count = 0;
    if (fgets(line, sizeof(line), fp) != NULL) {
        sscanf(line, "BATCHES %d", &batch_count);
    }

    for (int i = 0; i < batch_count; i++) {
        if (fgets(line, sizeof(line), fp) != NULL) {
            char pid[16];
            int batch_id, qty, unit_cost;
            if (sscanf(line, "%15s %d %d %d", pid, &batch_id, &qty, &unit_cost) == 4) {
                Product *p = find_product(s, pid);
                if (p != NULL) {
                    append_batch(p, batch_id, qty, unit_cost);
                }
            }
        }
    }

    fclose(fp);
    printf("OK LOAD\n");
}