# Final Project Report: Store Inventory and Multi-Batch Pricing System

<!--
HOW TO USE THIS TEMPLATE (delete this comment block before you submit)

1. Keep every section number and heading as written, in English and in this order.
   Do not remove, merge or reorder sections.
2. You may write the content in Chinese or in English.
3. Delete all "> Guide:" blocks and replace every <placeholder> before you submit.
4. Explain in your own words, and name the file and function for each point,
   e.g. "store.c: take_fifo()". Short and specific is better than long.
5. Export the report as report.pdf and put it in the root of your repo.
-->

## 0. Basic Information

| Item | Content |
| --- | --- |
| Name | <your name> |
| Student ID | <student ID> |
| GitHub repo URL | <https://github.com/...> |
| Development environment | <OS, editor/IDE, gcc version> |
| Did you use AI? | <Yes / No> |

## 1. Program Structure

> Guide: One row per `.c` and `.h` file: its job and its main functions. Then explain
> in a few sentences how `main` handles one command, from reading the line to calling
> the function in another file.

| File | Job | Main functions / contents |
| --- | --- | --- |
| `<main.c>` | <...> | <...> |
| `<....c>` | <...> | <...> |
| `<....h>` | <...> | <...> |

<how one command is handled>

## 2. Data Structures

> Guide: Show your structs and explain the fields that are not obvious. Draw how the
> products, batches and carts link together (a hand drawing or any tool is fine).
> Then answer briefly:
> - How do you keep the batches of a product in FIFO order?
> - When is a batch freed, and how do you free all memory at QUIT?

```c
<your struct definitions>
```

<diagram>

<answers>

## 3. Key Logic

> Guide: Explain how your code does the parts below. Pseudocode or a few steps
> with function names is enough; do not repeat the assignment text.

### 3.1 IMPORT

> Guide: How do you split a stock file line into ID, name, quantity and unit cost,
> keeping the name exactly as given (including spaces)? How are batch IDs assigned,
> and what happens when the product already exists?

<...>

### 3.2 CHECKOUT

> Guide: How do you make sure a failed CHECKOUT changes no stock or totals? How do you
> take stock by FIFO across several batches? How do you choose each gift?

<...>

### 3.3 SAVE and LOAD

> Guide: How does LOAD rebuild the lists with the same batch IDs and FIFO order? How
> do you read back a product name that contains spaces?

<...>

### 3.4 Error Handling

> Guide: Where in your code is each error detected? If an ADD command has both a
> closed cart and an unknown product, which error do you print, and how does your
> code make sure of it? If LOAD cannot open the file, how do you make sure the
> current data stays unchanged?

<...>

## 4. Testing

> Guide: Paste the output of `./checker` for the submitted version. If you wrote your
> own tests, list a few and what each one checks; otherwise delete the table. If any
> test fails or any feature is missing, say so.

```text
<checker output>
```

| # | What it checks | Result |
| --- | --- | --- |
| 1 | <...> | <Pass/Fail> |

Known issues: <... or "None known.">

## 5. Problems and Fixes

> Guide: The problems that cost you the most time. Add more blocks as needed.

### Problem 1: <short title>

- **Problem:** <what went wrong and how you noticed>
- **Cause:** <the real reason>
- **Fix:** <what you changed, in which file and function>

## 6. AI Usage

> Guide: Required. If you did not use AI, write only "I did not use any AI tools in
> this project." and delete the rest of this section.
> Otherwise, fill in the table and add one row per main use.

| Item | Content |
| --- | --- |
| AI tools used | <e.g. ChatGPT, Claude, GitHub Copilot ...> |
| Overall amount | <which parts you used it for and roughly how much, e.g. share of the final code, or how often you asked it for explanations or debugging> |

| # | What you used it for | What you adopted, changed or rejected | How you verified it |
| --- | --- | --- | --- |
| 1 | <...> | <...> | <...> |
