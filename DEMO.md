# Inventory demo guide

Start in the directory containing the Makefile. Build with `make`, then try the following session with `./inventory`. The public P08 stock file contains two batches of coffee and one batch of mugs.

```text
IMPORT tests/P08/stock.txt
PRICE P001 300
PRICE P002 250
CART C1
ADD C1 P002 1
ADD C1 P001 3
PROMO P001 3 P002 80
CHECKOUT C1
QUERY P001
REPORT
QUIT
```

Predict the receipt before running it. Coffee sells for 900. The mug contributes 200 after the discount. The coffee costs 2 × 100 + 1 × 120 and the mug costs 150, so purchased units cost 470. The remaining mug margin is 100 and the remaining coffee margin is 180. One mug becomes the gift. The profit is 1100 − 470 − 150 = 480. The coffee query should start at batch 2 with three units left.

## Follow one command

1. Open `main.c`. `main` creates a zero-initialized `Store` with `next_batch = 1`. `read_line` removes the line ending. `sscanf` splits a command into at most five words. The first argument buffer also fits a file name from a 128-character command.
2. Find the `strcmp` branch for `ADD`. It converts the quantity and passes the store pointer, cart ID, product ID and quantity to `add_item`.
3. In `store.c`, `add_item` calls `find_cart` first, then `find_product`. It adds the quantity to the cart and prints the new total. Two carts can request the last unit because this command changes only one cart.
4. Follow `CHECKOUT` to `checkout`. It finds the cart and calls `validate_cart`. Only after validation does it print a receipt and call `take_fifo`.
5. Follow `QUIT` back to `main`. It prints `BYE`, leaves the loop, calls `clear_store` and returns 0.

The other branches follow the same pattern. `set_price`, `query_product` and `print_report` live in `store.c`. `open_cart` finds a free cart. The `PROMO` branch replaces the four promotion fields. File commands call `import_stock`, `save_store` and `load_store` in `main.c`. `store.h` is the shared declaration of the types and of the functions called across files.

## Draw the state

```text
Store.products ---> Product A -------> Product Z ---> NULL
                     head |  tail |     head, tail
                          v       v         |
                        batch -> batch      v
                                         batch
Store.promo.trigger / reward ----------> catalog products
Store.carts[i].quantity[p->slot] ------> count requested for p
```

| Type in `store.h` | Fields and meaning |
| --- | --- |
| `Batch` | `id` is the global import number, `quantity` is the number left, `unit_cost` is the cost per unit, and `next` links to the next later batch for this product. |
| `Product` | `id` and `name` are embedded strings. `price` is −1 until priced. `stock` equals the sum of its batch quantities. `slot` is the product's permanent cart index within this loaded catalog. `head` is the oldest batch, `tail` the newest and `next` the next product in ASCII order. |
| `Cart` | `id` is empty in a free slot. `quantity[i]` holds the requested units of the product whose slot is i. Zero means absent. |
| `Promotion` | `trigger` and `reward` point at existing products. A null trigger means no promotion. `threshold` is the required trigger quantity. `percent` is the percentage of the reward product's price the customer pays. |
| `Store` | `products` owns the catalog head. `product_count` counts all products and gives the next new slot. `next_batch` gives the next global batch ID. `promo` holds the current rule. `carts` contains ten cart slots. `revenue`, `cogs` and `gift_cost` accumulate completed sales. |

**Why is a slot different from a list position?** Import Z first and it gets slot 0. Add Z to a cart. Then import A and it gets slot 1, even though it goes at the front of the list. Z's requested quantity still lives in `cart->quantity[0]`. Iterating A then Z now gives sorted output with both quantities still attached to the right products.

**Who frees what?** `create_product` allocates a product, copies both strings and links the node into the catalog. `append_batch` allocates one node per stock record and links it after the tail. The product owns that queue. No cart owns a product or batch. A promotion borrows its two pointers. `clear_store` saves the next product by advancing the catalog head, frees each of the current product's batches, then frees the product. Finally it resets the whole store, including carts and promotion. Valid IDs, names and the official cart/product limits let the remaining fields use fixed-size storage.

## Explain checkout at the board

- **Validation.** Walk the sorted catalog. Skip zero cart quantities. For a requested product, test price first and stock second. Return on the first failure. The caller clears that cart on either failure or success. No FIFO or accounting update appears in the validation pass.
- **Promotion.** Look up the trigger's quantity in this cart using its slot. If it meets the threshold, apply `(price * quantity * percent + 50) / 100` to the whole reward line. At 50%, two units priced at 1 total 1. Rounding each unit first would charge 2. The receipt shows the original unit price.
- **FIFO.** `take_fifo` subtracts the request from cached stock. In each iteration it takes the smaller of the remaining request and the oldest batch's quantity. It adds the actual cost of those units and advances only when the head is empty. `remove_head` frees the old head and clears the tail when the last batch goes. This permits a later import into a sold-out product.
- **Gifts.** After *all* purchase lines have taken stock, divide the discounted total by 1000. For each earned gift, `choose_gift` scans priced products with a head. A strictly smaller margin replaces the best candidate. Equal margins keep the first ID visited, and a negative margin can win. `take_fifo(p, 1)` returns the gift cost and may expose a different head for the next scan.
- **Shortage.** If no candidate remains, stop giving gifts. Print `GIFT none` when zero were given. Independently, print `GIFT_SHORT` and the number missing when fewer were given than earned. At a total of 999, print only `GIFT none`.
- **Accounting.** Add the discounted total to revenue, the purchase cost to COGS, and the sum of actual gift costs to gift cost. Calculate profit by subtraction. `print_report` calculates the value of stock still on the shelves by summing quantity × cost for remaining batches.

## Read a save file aloud

`save_store` emits five headers in Appendix A order. It prints even sold-out products, and writes the name as a whole separate line. It counts remaining batches while writing the catalog. Finally it traverses each queue from head to tail to write its records. Cart slots, addresses and computed profit have no file records.

`load_store` opens the file **before** clearing the current store. The assignment guarantees a complete and valid file after opening. Read the saved next ID, create each product, reconnect promotion pointers by ID, read the three totals, then append each saved batch with its own ID. Appending a batch does not advance the import counter. Cart slots may differ after reconstruction because every cart is closed. `read_line` removes only CR or LF. Spaces survive even on a name-only line, and the last record can end at EOF.

## Questions to rehearse

| TA question | Answer to demonstrate |
| --- | --- |
| Can ADD succeed when a checkout would fail? | Yes. Add an unpriced or sold-out product. A subsequent price update or import may make checkout succeed. |
| Which error wins if A is short and B is unpriced? | With A priced and both requested, A is visited first, so the result is `ERR INSUFFICIENT A`. Missing price has precedence within each product. |
| What if a different cart buys the last item? | The second checkout sees current stock, fails validation, and closes. Its former ID is immediately available for a fresh cart. |
| Why remember the next batch number? | The highest-numbered batch may already be gone. A file with next ID 90 and one remaining batch numbered 4 must give the next import ID 90. |
| Why is a sold-out product still present? | Its ID, name, slot and price persist. QUERY shows zero stock and a new import reuses that node. REPORT omits it. |
| What costs the most time in checkout? | With p products and g gifts given, the gift scan can visit p products for each gift. Each exhausted batch is removed once. The catalog limit is 100. |
| Why is a failed sale atomic? | Show the call to `validate_cart` above the first receipt line and first `take_fifo`. The expected error paths have already been checked before either happens. |

## Practice changing a rule

| Hypothetical change | Where to edit and what to test |
| --- | --- |
| One gift per 500 dollars | Change the divisor in `checkout`. Try totals 499, 500 and 1000, including a shortage. |
| Largest margin gets the gift | Reverse the margin comparison in `choose_gift`. Keep strict comparison for the same ID tie-break. Check an all-negative-margin example. |
| Round discounted lines down | Remove the rounding offset in `checkout`. Test a one-dollar line at 50% and confirm both the receipt and gift count. |
| Keep a failed cart open | Change the validation-failure branch of `checkout`. Restock and retry the same ID, then confirm successful checkout still closes it. |

## Repeat the checks

```sh
make
gcc checker.c -o checker
./checker
python3 edge_tests.py
```

The official checker keeps inputs and results in `runs/P01` through `runs/P10`. The independent script uses a fresh temporary directory for each test and removes it afterward. It accepts a different executable as its first argument. To instrument the application separately, run the following in a toolchain with sanitizer support.

```sh
gcc -std=c11 -Wall -Wextra -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer main.c store.c -o inventory-san
./checker ./inventory-san --runs runs-san
python3 edge_tests.py ./inventory-san
```
