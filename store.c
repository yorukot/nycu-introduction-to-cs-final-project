#include "store.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

Product *find_product(const Store *store, const char *id)
{
    for (Product *p = store->products; p; p = p->next) {
        if (strcmp(p->id, id) == 0)
            return p;
    }
    return NULL;
}

Product *create_product(Store *store, const char *id, const char *name)
{
    Product *p = malloc(sizeof *p);
    if (!p)
        exit(EXIT_FAILURE);
    *p = (Product){.price = -1, .slot = store->product_count++};
    strcpy(p->id, id);
    strcpy(p->name, name);

    /* Insert before the first larger ID, possibly at the catalog head. */
    Product *previous = NULL;
    Product *current = store->products;
    while (current && strcmp(current->id, id) < 0) {
        previous = current;
        current = current->next;
    }
    p->next = current;
    if (previous)
        previous->next = p;
    else
        store->products = p;
    return p;
}

void append_batch(Product *p, int id, int quantity, int unit_cost)
{
    Batch *batch = malloc(sizeof *batch);
    if (!batch)
        exit(EXIT_FAILURE);
    *batch = (Batch){.id = id, .quantity = quantity, .unit_cost = unit_cost};
    if (p->tail)
        p->tail->next = batch;
    else
        p->head = batch;
    p->tail = batch;
    p->stock += quantity;
}

static void remove_head(Product *p)
{
    Batch *old = p->head;
    p->head = old->next;
    if (!p->head)
        p->tail = NULL;
    free(old);
}

/* The caller has already checked that quantity is available. */
static int take_fifo(Product *p, int quantity)
{
    int cost = 0;
    p->stock -= quantity;
    while (quantity > 0) {
        Batch *batch = p->head;
        int taken = quantity < batch->quantity ? quantity : batch->quantity;
        cost += taken * batch->unit_cost;
        quantity -= taken;
        batch->quantity -= taken;
        if (batch->quantity == 0)
            remove_head(p);
    }
    return cost;
}

void clear_store(Store *store)
{
    while (store->products) {
        Product *p = store->products;
        store->products = p->next;
        while (p->head)
            remove_head(p);
        free(p);
    }
    *store = (Store){.next_batch = 1};
}

void set_price(Store *store, const char *id, int price)
{
    Product *p = find_product(store, id);
    if (!p) {
        puts("ERR NO_PRODUCT");
        return;
    }
    p->price = price;
    printf("OK PRICE %s %d\n", id, price);
}

void query_product(const Store *store, const char *id)
{
    Product *p = find_product(store, id);
    if (!p) {
        puts("ERR NO_PRODUCT");
        return;
    }
    printf("QUERY %s %s price=", id, p->name);
    if (p->price == -1)
        printf("none");
    else
        printf("%d", p->price);
    printf(" stock=%d\n", p->stock);
    for (Batch *b = p->head; b; b = b->next)
        printf("  #%d qty=%d cost=%d\n", b->id, b->quantity, b->unit_cost);
}

void print_report(const Store *store)
{
    puts("REPORT");
    for (Product *p = store->products; p; p = p->next) {
        if (p->stock == 0)
            continue;
        int value = 0;
        for (Batch *b = p->head; b; b = b->next)
            value += b->quantity * b->unit_cost;
        printf("  %s stock=%d value=%d\n", p->id, p->stock, value);
    }
    printf("REVENUE %d\nCOGS %d\nGIFTCOST %d\nPROFIT %d\n",
           store->revenue, store->cogs, store->gift_cost,
           store->revenue - store->cogs - store->gift_cost);
}

static Cart *find_cart(Store *store, const char *id)
{
    for (int i = 0; i < MAX_CARTS; ++i) {
        if (strcmp(store->carts[i].id, id) == 0)
            return &store->carts[i];
    }
    return NULL;
}

void open_cart(Store *store, const char *id)
{
    Cart *cart = find_cart(store, "");  /* Valid input guarantees a free slot. */
    strcpy(cart->id, id);
    printf("OK CART %s\n", id);
}

void add_item(Store *store, const char *cid, const char *pid, int quantity)
{
    Cart *cart = find_cart(store, cid);
    if (!cart) {
        puts("ERR NO_CART");
        return;
    }
    Product *p = find_product(store, pid);
    if (!p) {
        puts("ERR NO_PRODUCT");
        return;
    }
    cart->quantity[p->slot] += quantity;
    printf("OK ADD %s %s %d\n", cid, pid, cart->quantity[p->slot]);
}

static int validate_cart(const Store *store, const Cart *cart)
{
    for (Product *p = store->products; p; p = p->next) {
        int quantity = cart->quantity[p->slot];
        if (quantity == 0)
            continue;
        if (p->price == -1) {
            puts("ERR NO_PRICE");
            return 0;
        }
        if (quantity > p->stock) {
            printf("ERR INSUFFICIENT %s\n", p->id);
            return 0;
        }
    }
    return 1;
}

static Product *choose_gift(const Store *store)
{
    Product *best = NULL;
    int best_margin = 0;
    for (Product *p = store->products; p; p = p->next) {
        if (p->price == -1 || !p->head)
            continue;
        int margin = p->price - p->head->unit_cost;
        /* Equal margins keep the earlier (smaller) ID. */
        if (!best || margin < best_margin) {
            best = p;
            best_margin = margin;
        }
    }
    return best;
}

void checkout(Store *store, const char *cid)
{
    Cart *cart = find_cart(store, cid);
    if (!cart) {
        puts("ERR NO_CART");
        return;
    }
    if (!validate_cart(store, cart)) {
        *cart = (Cart){0};
        return;
    }

    Promotion promo = store->promo;
    int qualifies = promo.trigger && cart->quantity[promo.trigger->slot] >= promo.threshold;
    int total = 0, cost = 0;
    printf("RECEIPT %s\n", cid);
    for (Product *p = store->products; p; p = p->next) {
        int quantity = cart->quantity[p->slot];
        if (quantity == 0)
            continue;
        int percent = 100;
        printf("  %s x%d @%d", p->id, quantity, p->price);
        if (qualifies && p == promo.reward) {
            percent = promo.percent;
            printf(" *%d%%", percent);
        }
        int subtotal = (p->price * quantity * percent + 50) / 100;
        printf(" = %d\n", subtotal);
        total += subtotal;
        cost += take_fifo(p, quantity);
    }
    printf("TOTAL %d\nCOST %d\n", total, cost);

    int earned = total / 1000;
    int given = 0, gift_cost = 0;
    while (given < earned) {
        Product *gift = choose_gift(store);
        if (!gift)
            break;
        int unit_cost = take_fifo(gift, 1);
        printf("GIFT %s @%d\n", gift->id, unit_cost);
        gift_cost += unit_cost;
        ++given;
    }
    if (given == 0)
        puts("GIFT none");
    if (given < earned)
        printf("GIFT_SHORT %d\n", earned - given);
    printf("PROFIT %d\n", total - cost - gift_cost);
    store->revenue += total;
    store->cogs += cost;
    store->gift_cost += gift_cost;
    *cart = (Cart){0};
}
