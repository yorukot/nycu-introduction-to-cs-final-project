# <span class="report-label">Final Project Report:</span> Store Inventory and <span class="title-phrase">Multi-Batch Pricing System</span>

## 0. Basic Information

| Item | Content |
| --- | --- |
| Name | 蕭爾西 |
| Student ID | 115550133 |
| GitHub repo URL | <https://github.com/yorukot/nycu-introduction-to-cs-final-project> |
| Development environment | macOS 27.2.1 arm64, Apple Clang 21.0.0. Linux x86-64, GCC 14.3.0. |
| Did I use AI? | Yes. See Section 6. |

## 1. Program Structure

I split the program into two C files to keep command parsing separate from inventory operations.

| File | Responsibility | Main functions or types |
| --- | --- | --- |
| `main.c` | Command dispatch and file I/O | `main`, `import_stock`, `save_store`, `load_store` |
| `store.c` | Catalog, FIFO queues, carts and accounting | `append_batch`, `take_fifo`, `add_item`, `checkout`, `print_report`, `clear_store` |
| `store.h` | Shared types, limits and declarations | `Store`, `Product`, `Batch`, `Cart`, `Promotion` |

For `ADD c Tea 2`, `main` parses the IDs and quantity. `add_item` adds two to Tea's cart count and prints the new count. Stock changes at checkout.

## 2. Data Structures

```c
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
```

```text
Store.products -> Product A -> Product B -> NULL
                  A.head       B.head, B.tail
                    |            |
                    v            v
                  Batch 2      Batch 4
                    |
                    v
                  Batch 7 <- A.tail

Store.carts[i].quantity[A.slot] = units of A in cart i
```

I keep products in ASCII ID order. Each product owns a FIFO queue, and its `stock` equals the sum of its batch quantities. `append_batch` appends at the tail. `remove_head` frees an exhausted batch immediately and clears the tail when the queue empties. On LOAD or QUIT, `clear_store` frees each queue before its product.

## 3. Key Logic

### 3.1 IMPORT

`import_stock` splits each line at `###`, `@@@` and `&&&` with `strstr`, preserving every space in the name. New products start at price −1. Each line appends one batch and increments the global `next_batch`, even when the previous batch has the same product and cost.

### 3.2 CHECKOUT

1. **Validate.** I check the whole cart before changing stock or totals. `validate_cart` visits requested products in ASCII ID order, checking price before stock. The first error closes the cart.
2. **Charge and consume.** `checkout` uses current prices. When A reaches its threshold, B's entire line uses the promotion percentage. Other lines use 100. Each subtotal is `(price * quantity * percent + 50) / 100`. `take_fifo` consumes the oldest batches first and sums the actual costs.
3. **Give gifts.** After purchases, each full 1000 of discounted revenue earns one gift. `choose_gift` selects the priced, in-stock product with the lowest selling price minus oldest batch cost. Ties favor the smallest ID. I repeat the scan after each gift because consuming the head can change the winner. The receipt reports any shortfall.
4. **Record the sale.** `checkout` accumulates revenue, purchase cost and gift cost separately, then closes the cart. Profit equals revenue − COGS − gift cost.

### 3.3 SAVE and LOAD

`save_store` writes the next batch ID, all products (including sold-out ones), promotion, totals and remaining batches. I store the next ID explicitly because the highest-numbered batch may already be gone.

After opening a valid file, `load_store` clears the store and carts, recreates products and resolves promotion IDs to pointers. It restores totals and appends batches in saved FIFO order with their original IDs. `read_line` removes only the line ending, preserving names with spaces and accepting EOF after the final record.

### 3.4 Error Handling

| Operation | Error and precedence |
| --- | --- |
| `set_price`, `query_product` | Unknown product → `ERR NO_PRODUCT`. |
| `add_item` | Missing cart → `ERR NO_CART`. Only then can an unknown product produce `ERR NO_PRODUCT`. |
| `checkout`, `validate_cart` | Missing cart → `ERR NO_CART`. For each requested product, missing price → `ERR NO_PRICE`, then short stock → `ERR INSUFFICIENT <pid>`. |
| IMPORT, SAVE, LOAD | Failed `fopen` → `ERR FILE_OPEN`. Store and cart state are preserved. |

## 4. Testing

I ran the official checker with Codex.

```text
Program: /Users/yorukot/Documents/homework/nycu-introduction-to-cs/final-project/inventory
Tests:   /Users/yorukot/Documents/homework/nycu-introduction-to-cs/final-project/tests

PASS P01
PASS P02
PASS P03
PASS P04
PASS P05
PASS P06
PASS P07
PASS P08
PASS P09
PASS P10

Result: 10 of 10 tests passed.
```

`edge_tests.py` checks exit status, exact output and saved file contents.

| # | Additional test | Result |
| --- | --- | --- |
| 1 | Repeated imports and ADDs, FIFO across three batches, restock after sellout | Pass |
| 2 | Competing carts, error precedence, cart reuse, identical saves before and after failed checkout | Pass |
| 3 | Price and promotion changes after ADD, threshold boundaries, whole-line rounding at .49/.50/.51 | Pass |
| 4 | Negative margins, tied gifts, winner change after batch exhaustion, shortage and negative profit | Pass |
| 5 | File-open failures, LOAD with an open cart, missing final newline, saved next ID and restart | Pass |
| 6 | Padded and all-space names, CRLF, restored discount and no gift at 999 | Pass |
| 7 | Maximum catalog, cart count, ID, name, command length, price, cost and item quantity | Pass |
| 8 | One million batches, byte-exact serialization, reload, FIFO sale and cleanup | Pass |

Both platforms passed all 18 tests in clean and ASan/UBSan builds. Linux also passed with leak detection enabled. The parser assumes valid input as specified. Hidden tests were unavailable.

## 5. Problems and Fixes

### Problem 1: Keeping cart items attached during a later import

Importing A after Z moves Z's list position while an open cart may still contain Z. I use the stable `Product.slot` assigned by `create_product` to index cart quantities. Test 1 checks the receipt after this insertion.

### Problem 2: Checking leaks on the development host

Apple Clang rejected `detect_leaks=1` on macOS. I used a separate `leaks --atExit` check on a sale followed by SAVE and LOAD with an open cart. It reported zero leaked bytes with restricted process inspection.

## 6. AI Usage

| Item | Content |
| --- | --- |
| AI tools used | OpenAI Codex |
| Overall amount | I designed the program and used Codex to implement it in C. |

| Use | What I adopted or changed | How I verified it |
| --- | --- | --- |
| Implementation | I chose two C files, linear searches and simple loops. | I reviewed the source and revised parts for clarity. |
| Testing and documentation | I used Codex to write additional tests and draft the report and demo guide. | I used Codex to run the checker, edge cases and memory checks in Section 4. |
