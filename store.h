#ifndef STORE_H
#define STORE_H

enum { ID_SIZE = 16, NAME_SIZE = 32, MAX_PRODUCTS = 100, MAX_CARTS = 10 };

typedef struct Batch {
    int id, quantity, unit_cost;
    struct Batch *next;
} Batch;

typedef struct Product {
    char id[ID_SIZE], name[NAME_SIZE];
    int price, stock;
    int slot;  /* Stable index into each cart's quantity array. */
    Batch *head, *tail;
    struct Product *next;
} Product;

typedef struct {
    char id[ID_SIZE];  /* An empty ID marks an available cart. */
    int quantity[MAX_PRODUCTS];
} Cart;

typedef struct {
    Product *trigger, *reward;
    int threshold, percent;
} Promotion;

typedef struct {
    Product *products;
    int product_count, next_batch;
    Promotion promo;
    Cart carts[MAX_CARTS];
    int revenue, cogs, gift_cost;
} Store;

Product *find_product(const Store *store, const char *id);
Product *create_product(Store *store, const char *id, const char *name);
void append_batch(Product *product, int id, int quantity, int unit_cost);
void clear_store(Store *store);
void set_price(Store *store, const char *id, int price);
void query_product(const Store *store, const char *id);
void print_report(const Store *store);
void open_cart(Store *store, const char *id);
void add_item(Store *store, const char *cid, const char *pid, int quantity);
void checkout(Store *store, const char *cid);

#endif
