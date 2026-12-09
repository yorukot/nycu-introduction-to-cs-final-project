"""Independent end-to-end tests. Run python3 edge_tests.py [./inventory]."""

from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

PROGRAM = Path(sys.argv.pop(1) if len(sys.argv) > 1 else "inventory").resolve()


class InventoryTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)

    def file(self, name, content):
        (self.root / name).write_bytes(content.encode("ascii"))

    def session(self, steps):
        # Each pair supplies one command and all of its expected output lines.
        commands = "\n".join(command for command, _ in steps)
        expected = "".join(output + "\n" for _, output in steps)
        result = subprocess.run([PROGRAM], cwd=self.root, input=commands.encode(),
                                capture_output=True, timeout=60)
        self.assertEqual(result.returncode, 0, result.stderr.decode())
        self.assertEqual(result.stderr, b"")
        self.assertEqual(result.stdout, expected.encode())

    def test_fifo_and_restock(self):
        self.file("one", "Z###Tea@@@1&&&2\nZ###Tea@@@2&&&2\n")
        self.file("two", "A###Milk@@@1&&&1\nZ###Tea@@@3&&&5")
        self.session([
            ("IMPORT one", "OK IMPORT 2"), ("PRICE Z 3", "OK PRICE Z 3"),
            ("CART c", "OK CART c"), ("ADD c Z 1", "OK ADD c Z 1"),
            ("IMPORT two", "OK IMPORT 2"),
            ("QUERY Z", "QUERY Z Tea price=3 stock=6\n  #1 qty=1 cost=2\n  #2 qty=2 cost=2\n  #4 qty=3 cost=5"),
            ("ADD c Z 5", "OK ADD c Z 6"),
            ("CHECKOUT c", "RECEIPT c\n  Z x6 @3 = 18\nTOTAL 18\nCOST 21\nGIFT none\nPROFIT -3"),
            ("QUERY Z", "QUERY Z Tea price=3 stock=0"),
            ("IMPORT one", "OK IMPORT 2"),
            ("QUERY Z", "QUERY Z Tea price=3 stock=3\n  #5 qty=1 cost=2\n  #6 qty=2 cost=2"),
            ("QUIT", "BYE")])

    def test_failures_close_only_the_requested_cart(self):
        self.file("stock", "z###Z@@@1&&&9\nA###A@@@1&&&5\n1###One@@@1&&&2")
        self.session([
            ("IMPORT stock", "OK IMPORT 3"), ("PRICE 1 8", "OK PRICE 1 8"),
            ("PRICE z 7", "OK PRICE z 7"), ("CART a", "OK CART a"),
            ("ADD a 1 1", "OK ADD a 1 1"), ("CART b", "OK CART b"),
            ("ADD b z 2", "OK ADD b z 2"), ("ADD b A 2", "OK ADD b A 2"),
            ("ADD b 1 1", "OK ADD b 1 1"), ("SAVE before", "OK SAVE"),
            ("CHECKOUT b", "ERR NO_PRICE"), ("CHECKOUT b", "ERR NO_CART"),
            ("SAVE after", "OK SAVE"), ("ADD b missing 1", "ERR NO_CART"),
            ("ADD a missing 1", "ERR NO_PRODUCT"), ("CART b", "OK CART b"),
            ("ADD b A 2", "OK ADD b A 2"), ("ADD b 1 1", "OK ADD b 1 1"),
            ("CHECKOUT a", "RECEIPT a\n  1 x1 @8 = 8\nTOTAL 8\nCOST 2\nGIFT none\nPROFIT 6"),
            ("CHECKOUT b", "ERR INSUFFICIENT 1"), ("ADD b 1 1", "ERR NO_CART"),
            ("QUIT", "BYE")])
        self.assertEqual((self.root / "before").read_bytes(), (self.root / "after").read_bytes())

    def test_promotion_boundaries(self):
        self.file("s", "A###Trigger@@@10&&&1\nB###Reward@@@10&&&1")
        steps = [("IMPORT s", "OK IMPORT 2"), ("PRICE A 1", "OK PRICE A 1"),
                 ("PRICE B 9", "OK PRICE B 9"), ("PROMO B 1 A 99", "OK PROMO")]
        # Below threshold, exact threshold at .49 and .50, above threshold at .51,
        # then two units rounded once for the whole discounted line.
        for trigger, reward, percent, line, subtotal in [
                (1, 1, 50, "  B x1 @1 = 1", 1),
                (2, 1, 49, "  B x1 @1 *49% = 0", 0),
                (2, 1, 50, "  B x1 @1 *50% = 1", 1),
                (3, 1, 51, "  B x1 @1 *51% = 1", 1),
                (2, 2, 50, "  B x2 @1 *50% = 1", 1)]:
            total = trigger + subtotal
            cost = trigger + reward
            steps.extend([
                ("CART c", "OK CART c"), (f"ADD c B {reward}", f"OK ADD c B {reward}"),
                (f"ADD c A {trigger}", f"OK ADD c A {trigger}"), ("PRICE B 1", "OK PRICE B 1"),
                (f"PROMO A 2 B {percent}", "OK PROMO"),
                ("CHECKOUT c", f"RECEIPT c\n  A x{trigger} @1 = {trigger}\n{line}\n"
                               f"TOTAL {total}\nCOST {cost}\nGIFT none\nPROFIT {total-cost}")])
        self.session(steps + [("QUIT", "BYE")])

    def test_gift_reselection_and_shortage(self):
        self.file("s", "X###Sale@@@1&&&6000\na###a@@@2&&&8\nA###A@@@1&&&8\n"
                       "A###A@@@1&&&1\nU###Unpriced@@@9&&&99")
        self.session([
            ("IMPORT s", "OK IMPORT 5"), ("PRICE X 5000", "OK PRICE X 5000"),
            ("PRICE a 2", "OK PRICE a 2"), ("PRICE A 2", "OK PRICE A 2"),
            ("CART c", "OK CART c"), ("ADD c X 1", "OK ADD c X 1"),
            ("CHECKOUT c", "RECEIPT c\n  X x1 @5000 = 5000\nTOTAL 5000\nCOST 6000\n"
                           "GIFT A @8\nGIFT a @8\nGIFT a @8\nGIFT A @1\nGIFT_SHORT 1\nPROFIT -1025"),
            ("REPORT", "REPORT\n  U stock=9 value=891\nREVENUE 5000\nCOGS 6000\nGIFTCOST 25\nPROFIT -1025"),
            ("QUIT", "BYE")])

    def test_saved_state_and_file_errors(self):
        spaces = " " * 31
        state = (f"NEXT_BATCH 1000000\nPRODUCTS 3\nA 2000\n Sale \nB -1\n{spaces}\n"
                 "C 1\nC\nPROMO 1\nA 1 C 1\nTOTALS 40 50 2\nBATCHES 1\nA 73 1 9")
        self.file("given", state)
        self.file("last", f"B###{spaces}@@@1&&&30")
        self.session([
            ("CART old", "OK CART old"), ("LOAD given", "OK LOAD"),
            ("CHECKOUT old", "ERR NO_CART"), ("SAVE copy", "OK SAVE"),
            ("QUERY B", f"QUERY B {spaces} price=none stock=0"),
            ("QUERY A", "QUERY A  Sale  price=2000 stock=1\n  #73 qty=1 cost=9"),
            ("CART old", "OK CART old"), ("ADD old A 1", "OK ADD old A 1"),
            ("IMPORT missing", "ERR FILE_OPEN"), ("LOAD missing", "ERR FILE_OPEN"),
            ("SAVE absent/state", "ERR FILE_OPEN"), ("SAVE still", "OK SAVE"),
            ("CHECKOUT old", "RECEIPT old\n  A x1 @2000 = 2000\nTOTAL 2000\nCOST 9\n"
                             "GIFT none\nGIFT_SHORT 2\nPROFIT 1991"),
            ("IMPORT last", "OK IMPORT 1"), ("SAVE final", "OK SAVE"), ("QUIT", "BYE")])
        for name in ["copy", "still"]:
            self.assertEqual((self.root / name).read_bytes(), (state + "\n").encode())
        final = state.replace("NEXT_BATCH 1000000", "NEXT_BATCH 1000001").replace(
            "40 50 2", "2040 59 2").replace("A 73 1 9", "B 1000000 1 30") + "\n"
        self.assertEqual((self.root / "final").read_bytes(), final.encode())
        self.session([("LOAD final", "OK LOAD"), ("SAVE again", "OK SAVE"), ("QUIT", "BYE")])
        self.assertEqual((self.root / "again").read_bytes(), final.encode())

    def test_import_names_and_restored_discount(self):
        blank = " " * 31
        self.file("s", f"B###  Tea  @@@1&&&300\r\nA###{blank}@@@2&&&1")
        self.session([
            ("IMPORT s", "OK IMPORT 2"), ("PRICE A 500", "OK PRICE A 500"),
            ("PRICE B 997", "OK PRICE B 997"), ("PROMO A 1 B 50", "OK PROMO"),
            ("SAVE state", "OK SAVE"), ("QUIT", "BYE")])
        self.session([
            ("LOAD state", "OK LOAD"), ("QUERY A", f"QUERY A {blank} price=500 stock=2\n  #2 qty=2 cost=1"),
            ("QUERY B", "QUERY B   Tea   price=997 stock=1\n  #1 qty=1 cost=300"),
            ("CART c", "OK CART c"), ("ADD c A 1", "OK ADD c A 1"),
            ("ADD c B 1", "OK ADD c B 1"),
            ("CHECKOUT c", "RECEIPT c\n  A x1 @500 = 500\n  B x1 @997 *50% = 499\n"
                           "TOTAL 999\nCOST 301\nGIFT none\nPROFIT 698"), ("QUIT", "BYE")])

    def test_maximum_catalog_carts_and_line_length(self):
        ids = [f"P{n:014d}" for n in range(100)]
        carts = [f"C{n:014d}" for n in range(10)]
        name = "A" * 31
        filename = "s" * 121  # "IMPORT " and this path total exactly 128 characters.
        self.file(filename, "\r\n".join(f"{pid}###{name}@@@1000&&&10000" for pid in reversed(ids)))
        steps = [(f"IMPORT {filename}", "OK IMPORT 100")]
        steps.extend((f"CART {cid}", f"OK CART {cid}") for cid in carts)
        cid = carts[-1]
        for pid in reversed(ids):
            steps.extend([(f"PRICE {pid} 10000", f"OK PRICE {pid} 10000"),
                          (f"ADD {cid} {pid} 1000", f"OK ADD {cid} {pid} 1000")])
        steps.append((f"PROMO {ids[-1]} 100 {ids[0]} 99", "OK PROMO"))
        lines = [f"  {ids[0]} x1000 @10000 *99% = 9900000"]
        lines.extend(f"  {pid} x1000 @10000 = 10000000" for pid in ids[1:])
        receipt = "\n".join([f"RECEIPT {cid}", *lines, "TOTAL 999900000", "COST 1000000000",
                             "GIFT none", "GIFT_SHORT 999900", "PROFIT -100000"])
        self.session(steps + [(f"CHECKOUT {cid}", receipt), ("QUIT", "BYE")])

    def test_one_million_batches(self):
        with (self.root / "bulk").open("wb") as f:
            for _ in range(1000):
                f.write(b"P###P@@@1&&&1\n" * 1000)
        self.session([
            ("IMPORT bulk", "OK IMPORT 1000000"), ("SAVE many", "OK SAVE"),
            ("LOAD many", "OK LOAD"), ("PRICE P 1", "OK PRICE P 1"),
            ("CART c", "OK CART c"), ("ADD c P 1000", "OK ADD c P 1000"),
            ("CHECKOUT c", "RECEIPT c\n  P x1000 @1 = 1000\nTOTAL 1000\nCOST 1000\nGIFT P @1\nPROFIT -1"),
            ("REPORT", "REPORT\n  P stock=998999 value=998999\nREVENUE 1000\nCOGS 1000\nGIFTCOST 1\nPROFIT -1"),
            ("QUIT", "BYE")])
        with (self.root / "many").open("rb") as f:
            self.assertEqual([f.readline() for _ in range(7)],
                             [b"NEXT_BATCH 1000001\n", b"PRODUCTS 1\n", b"P -1\n",
                              b"P\n", b"PROMO 0\n", b"TOTALS 0 0 0\n", b"BATCHES 1000000\n"])
            for batch_id in range(1, 1000001):
                self.assertEqual(f.readline(), f"P {batch_id} 1 1\n".encode())
            self.assertEqual(f.read(), b"")


if __name__ == "__main__":
    unittest.main(verbosity=2)
