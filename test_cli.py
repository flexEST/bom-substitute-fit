import functools
import pathlib
import random
import subprocess
import sys
import tempfile
import unittest

BIN = pathlib.Path(sys.argv.pop(1)).resolve()
HERE = pathlib.Path(__file__).resolve().parent


def run_text(text, batch=1):
    with tempfile.TemporaryDirectory() as directory:
        plan = pathlib.Path(directory) / "plan"
        plan.write_text(text)
        return subprocess.run([BIN, plan, str(batch)], capture_output=True, text=True)


def fields(result, tag):
    return [row.split("\t")[1:] for row in result.stdout.splitlines() if row.startswith(tag + "\t")]


class FitTest(unittest.TestCase):
    def test_demo_fit(self):
        result = subprocess.run([BIN, HERE / "examples/workshop.plan", "6"], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(fields(result, "summary"), [["6", "18", "18"]])

    def test_demo_short(self):
        result = subprocess.run([BIN, HERE / "examples/workshop.plan", "8"], capture_output=True, text=True)
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertEqual(fields(result, "bottleneck_total"), [["24", "20"]])

    def test_reroute_avoids_greedy_failure(self):
        result = run_text("need a 1\nneed b 1\nstock x 1\nstock y 1\nallow a x\nallow a y\nallow b x\n")
        self.assertEqual(result.returncode, 0)
        self.assertEqual(fields(result, "allocate"), [["a", "y", "1"], ["b", "x", "1"]])

    def test_shared_shortage_excludes_unrelated_stock(self):
        result = run_text("need a 2\nneed b 2\nstock x 3\nstock y 100\nallow a x\nallow b x\n")
        self.assertEqual(result.returncode, 1)
        self.assertEqual(fields(result, "bottleneck_need"), [["a", "2"], ["b", "2"]])
        self.assertEqual(fields(result, "bottleneck_stock"), [["x", "3"]])
        self.assertEqual(fields(result, "bottleneck_total"), [["4", "3"]])

    def test_no_approval_is_not_implicit_exact_match(self):
        result = run_text("need a 1\nstock a 20\n")
        self.assertEqual(result.returncode, 1)
        self.assertEqual(fields(result, "bottleneck_total"), [["1", "0"]])

    def test_bounds_and_malformed(self):
        for text, batch in [("need a -1", 1), ("need a 1", 0), ("need a 1000001", 1),
                            ("need a 1\nneed a 2", 1), ("need a 1\nallow a x", 1),
                            ("need a 1\nstock x 1\nallow a x\nallow a x", 1)]:
            with self.subTest(text=text, batch=batch):
                result = run_text(text, batch)
                self.assertEqual(result.returncode, 2)
                self.assertEqual(result.stdout, "")

    def test_reordering_records_is_deterministic(self):
        rows = ["need a 1", "stock x 1", "stock y 1", "allow a x", "allow a y"]
        self.assertEqual(run_text("\n".join(rows)).stdout, run_text("\n".join(reversed(rows))).stdout)

    def test_large_demand_exact(self):
        result = run_text("need a 1000000\nstock x 1000000\nallow a x", 1000000)
        self.assertEqual(result.returncode, 1)
        self.assertEqual(fields(result, "short"), [["a", "999999000000"]])

    def test_exhaustive_oracle_across_random_small_cases(self):
        rng = random.Random(641)
        for _ in range(60):
            demand = tuple(rng.randrange(1, 4) for _ in range(3))
            stock = tuple(rng.randrange(4) for _ in range(3))
            allowed = [[rng.choice((False, True)) for _ in stock] for _ in demand]
            jobs = tuple(i for i, q in enumerate(demand) for _ in range(q))

            @functools.lru_cache(None)
            def best(pos, left):
                if pos == len(jobs):
                    return 0
                value = best(pos + 1, left)
                for j, q in enumerate(left):
                    if q and allowed[jobs[pos]][j]:
                        value = max(value, 1 + best(pos + 1, left[:j] + (q - 1,) + left[j + 1:]))
                return value

            rows = [f"need n{i} {q}" for i, q in enumerate(demand)]
            rows += [f"stock s{j} {q}" for j, q in enumerate(stock)]
            rows += [f"allow n{i} s{j}" for i in range(3) for j in range(3) if allowed[i][j]]
            result = run_text("\n".join(rows))
            expected = best(0, stock)
            self.assertEqual(fields(result, "summary"), [["1", str(sum(demand)), str(expected)]])
            self.assertEqual(result.returncode, int(expected != sum(demand)))
            if result.returncode:
                have, need = map(int, fields(result, "bottleneck_total")[0][::-1])
                self.assertEqual(need - have, sum(demand) - expected)


if __name__ == "__main__":
    unittest.main()
