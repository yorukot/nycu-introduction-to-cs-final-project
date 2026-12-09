#include "store.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { LINE_SIZE = 128 + 3 };  /* Up to 128 characters, CRLF and terminator. */

static int read_line(FILE *file, char line[LINE_SIZE])
{
    if (!fgets(line, LINE_SIZE, file))
        return 0;
    line[strcspn(line, "\r\n")] = '\0';
    return 1;
}

static void import_stock(Store *store, const char *path)
{
    FILE *file = fopen(path, "r");
    if (!file) {
        puts("ERR FILE_OPEN");
        return;
    }
    int count = 0;
    char line[LINE_SIZE];
    while (read_line(file, line)) {
        /* Split only at the three delimiters so spaces in the name survive. */
        char *name_mark = strstr(line, "###");
        char *qty_mark = strstr(name_mark + 3, "@@@");
        char *cost_mark = strstr(qty_mark + 3, "&&&");
        *name_mark = *qty_mark = *cost_mark = '\0';
        Product *p = find_product(store, line);
        if (!p)
            p = create_product(store, line, name_mark + 3);
        append_batch(p, store->next_batch++, atoi(qty_mark + 3), atoi(cost_mark + 3));
        ++count;
    }
    fclose(file);
    printf("OK IMPORT %d\n", count);
}

static void save_store(const Store *store, const char *path)
{
    FILE *file = fopen(path, "w");
    if (!file) {
        puts("ERR FILE_OPEN");
        return;
    }
    fprintf(file, "NEXT_BATCH %d\nPRODUCTS %d\n", store->next_batch, store->product_count);
    int batches = 0;
    for (Product *p = store->products; p; p = p->next) {
        fprintf(file, "%s %d\n%s\n", p->id, p->price, p->name);
        for (Batch *b = p->head; b; b = b->next)
            ++batches;
    }
    Promotion promo = store->promo;
    if (promo.trigger)
        fprintf(file, "PROMO 1\n%s %d %s %d\n", promo.trigger->id,
                promo.threshold, promo.reward->id, promo.percent);
    else
        fputs("PROMO 0\n", file);
    fprintf(file, "TOTALS %d %d %d\nBATCHES %d\n",
            store->revenue, store->cogs, store->gift_cost, batches);
    for (Product *p = store->products; p; p = p->next) {
        for (Batch *b = p->head; b; b = b->next)
            fprintf(file, "%s %d %d %d\n", p->id, b->id, b->quantity, b->unit_cost);
    }
    fclose(file);
    puts("OK SAVE");
}

static void load_store(Store *store, const char *path)
{
    FILE *file = fopen(path, "r");
    if (!file) {
        puts("ERR FILE_OPEN");
        return;
    }
    /* The assignment guarantees a complete, valid save once the file opens. */
    clear_store(store);
    char line[LINE_SIZE], id[ID_SIZE];
    int count;
    read_line(file, line);
    sscanf(line, "NEXT_BATCH %d", &store->next_batch);
    read_line(file, line);
    sscanf(line, "PRODUCTS %d", &count);
    for (int i = 0; i < count; ++i) {
        int price;
        read_line(file, line);
        sscanf(line, "%15s %d", id, &price);
        read_line(file, line);
        Product *p = create_product(store, id, line);
        p->price = price;
    }
    read_line(file, line);
    sscanf(line, "PROMO %d", &count);
    if (count) {
        char reward[ID_SIZE];
        read_line(file, line);
        sscanf(line, "%15s %d %15s %d", id, &store->promo.threshold, reward, &store->promo.percent);
        store->promo.trigger = find_product(store, id);
        store->promo.reward = find_product(store, reward);
    }
    read_line(file, line);
    sscanf(line, "TOTALS %d %d %d", &store->revenue, &store->cogs, &store->gift_cost);
    read_line(file, line);
    sscanf(line, "BATCHES %d", &count);
    for (int i = 0; i < count; ++i) {
        int batch_id, quantity, unit_cost;
        read_line(file, line);
        sscanf(line, "%15s %d %d %d", id, &batch_id, &quantity, &unit_cost);
        append_batch(find_product(store, id), batch_id, quantity, unit_cost);
    }
    fclose(file);
    puts("OK LOAD");
}

int main(void)
{
    Store store = {.next_batch = 1};
    char line[LINE_SIZE];
    while (read_line(stdin, line)) {
        char command[16], first[LINE_SIZE], second[ID_SIZE], third[ID_SIZE], fourth[ID_SIZE];
        sscanf(line, "%15s %128s %15s %15s %15s", command, first, second, third, fourth);
        if (strcmp(command, "IMPORT") == 0)
            import_stock(&store, first);
        else if (strcmp(command, "PRICE") == 0)
            set_price(&store, first, atoi(second));
        else if (strcmp(command, "PROMO") == 0) {
            store.promo.trigger = find_product(&store, first);
            store.promo.threshold = atoi(second);
            store.promo.reward = find_product(&store, third);
            store.promo.percent = atoi(fourth);
            puts("OK PROMO");
        } else if (strcmp(command, "CART") == 0)
            open_cart(&store, first);
        else if (strcmp(command, "ADD") == 0)
            add_item(&store, first, second, atoi(third));
        else if (strcmp(command, "CHECKOUT") == 0)
            checkout(&store, first);
        else if (strcmp(command, "QUERY") == 0)
            query_product(&store, first);
        else if (strcmp(command, "REPORT") == 0)
            print_report(&store);
        else if (strcmp(command, "SAVE") == 0)
            save_store(&store, first);
        else if (strcmp(command, "LOAD") == 0)
            load_store(&store, first);
        else if (strcmp(command, "QUIT") == 0) {
            puts("BYE");
            break;
        }
    }
    clear_store(&store);
    return 0;
}
