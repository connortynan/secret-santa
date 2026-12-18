"""End-to-end tests for keygen and santa.

Run from the repo root with `make test` (or `python3 -m unittest discover -s tests -v`).
The binaries are built with `make` before the tests run.
"""

import collections
import datetime
import os
import re
import stat
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
KEYGEN = os.path.join(ROOT, "build", "keygen")
SANTA = os.path.join(ROOT, "build", "santa")

TOKEN_HEX_LEN = 2 * (8 + 5 + 16 + 4)
WRONG_KEY_EXIT = 67


def read_names():
    with open(os.path.join(ROOT, "NAME_LIST.h")) as f:
        src = f.read()
    block = re.search(r"NAMES\[\]\s*=\s*\{(.*?)\};", src, re.S).group(1)
    return re.findall(r'"([^"]*)"', block)


NAMES = read_names()


def setUpModule():
    subprocess.run(["make", "-C", ROOT, "all"], check=True, capture_output=True)


def run(args):
    return subprocess.run(args, capture_output=True, text=True)


def keygen(outdir):
    res = run([KEYGEN, outdir])
    if res.returncode != 0:
        raise AssertionError(f"keygen failed: {res.stderr}")
    return res


def santa(key):
    return run([SANTA, key])


def giftee_of(result):
    m = re.search(r"You must get a gift for (.+)!", result.stdout)
    return m.group(1) if m else None


def key_path(outdir, name):
    return os.path.join(outdir, f"{name}.key")


def read_key(outdir, name):
    with open(key_path(outdir, name)) as f:
        return f.read().strip()


def mapping(outdir):
    out = {}
    for name in NAMES:
        res = santa(key_path(outdir, name))
        assert res.returncode == 0, res.stderr
        out[name] = giftee_of(res)
    return out


class OneGame(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.dir = os.path.join(self.tmp.name, "keys")
        self.keygen_result = keygen(self.dir)

    def tearDown(self):
        self.tmp.cleanup()

    def test_one_key_file_per_player(self):
        self.assertEqual(sorted(os.listdir(self.dir)), sorted(f"{n}.key" for n in NAMES))

    def test_key_files_private(self):
        for name in NAMES:
            mode = stat.S_IMODE(os.stat(key_path(self.dir, name)).st_mode)
            self.assertEqual(mode, 0o600, name)

    def test_keys_same_length_hex(self):
        for name in NAMES:
            self.assertRegex(read_key(self.dir, name), rf"^[0-9a-f]{{{TOKEN_HEX_LEN}}}$")

    def test_mapping_is_single_cycle(self):
        m = mapping(self.dir)
        self.assertEqual(sorted(m.values()), sorted(NAMES), "everyone receives exactly once")
        for gifter, giftee in m.items():
            self.assertNotEqual(gifter, giftee)
        # Following the chain from anyone visits everyone before returning.
        seen, cur = [], NAMES[0]
        while cur not in seen:
            seen.append(cur)
            cur = m[cur]
        self.assertEqual(len(seen), len(NAMES))

    def test_key_as_string_matches_file(self):
        for name in NAMES:
            by_file = santa(key_path(self.dir, name))
            by_str = santa(read_key(self.dir, name))
            self.assertEqual(by_str.returncode, 0)
            self.assertEqual(giftee_of(by_str), giftee_of(by_file))

    def test_year_tag(self):
        res = santa(key_path(self.dir, NAMES[0]))
        self.assertIn(f"Secret Santa {datetime.date.today().year}", res.stdout)

    def test_keygen_output_leaks_nothing(self):
        out = self.keygen_result.stdout
        written = re.findall(r"wrote .*/(.+)\.key", out)
        self.assertEqual(written, NAMES, "files reported in NAMES order, not cycle order")
        self.assertNotIn("gift for", out)

    def test_refuses_to_overwrite_existing_keys(self):
        before = {n: read_key(self.dir, n) for n in NAMES}
        res = run([KEYGEN, self.dir])
        self.assertNotEqual(res.returncode, 0)
        self.assertIn("already exists", res.stderr)
        self.assertEqual(before, {n: read_key(self.dir, n) for n in NAMES})

    def test_every_single_digit_typo_rejected(self):
        key = read_key(self.dir, NAMES[0])
        for i, ch in enumerate(key):
            for repl in "0123456789abcdef":
                if repl == ch:
                    continue
                bad = key[:i] + repl + key[i + 1:]
                res = santa(bad)
                self.assertEqual(res.returncode, WRONG_KEY_EXIT, f"typo at {i} accepted")
                self.assertIsNone(giftee_of(res))

    def test_truncated_or_extended_key_rejected(self):
        key = read_key(self.dir, NAMES[0])
        for bad in (key[:-2], key + "00", key[:-1], ""):
            self.assertEqual(santa(bad).returncode, WRONG_KEY_EXIT, repr(bad))


class BadInput(unittest.TestCase):
    def test_no_args(self):
        res = run([SANTA])
        self.assertEqual(res.returncode, 2)
        self.assertIn("usage", res.stderr)

    def test_too_many_args(self):
        self.assertEqual(run([SANTA, "a", "b"]).returncode, 2)
        self.assertEqual(run([KEYGEN, "a", "b"]).returncode, 2)

    def test_garbage(self):
        for bad in ("hello", "z" * TOKEN_HEX_LEN, "0" * TOKEN_HEX_LEN):
            self.assertEqual(santa(bad).returncode, WRONG_KEY_EXIT, bad)


def chi2_threshold(df, z=5.2):
    """Wilson-Hilferty approximation of the chi-square quantile (z=5.2 is p~1e-7)."""
    a = 2 / (9 * df)
    return df * (1 - a + z * a ** 0.5) ** 3


class Randomness(unittest.TestCase):
    # 2000 runs: the old Sattolo+adjacency bias would score chi2 ~300 vs threshold ~80.
    RUNS = 2000

    def test_runs_differ_and_pairs_uniform(self):
        n = len(NAMES)
        pairs = collections.Counter()
        keys_seen = set()
        with tempfile.TemporaryDirectory() as tmp:
            for r in range(self.RUNS):
                d = os.path.join(tmp, str(r))
                keygen(d)
                for gifter, giftee in mapping(d).items():
                    pairs[(gifter, giftee)] += 1
                for name in NAMES:
                    keys_seen.add(read_key(d, name))

        self.assertEqual(len(keys_seen), self.RUNS * n, "every key ever generated is unique")

        # Each gifter->giftee pair should occur RUNS/(n-1) times.
        expected = self.RUNS / (n - 1)
        chi2 = sum((pairs[(g, h)] - expected) ** 2 / expected
                   for g in NAMES for h in NAMES if g != h)
        limit = chi2_threshold(n * (n - 2))
        self.assertLess(chi2, limit, f"pair counts not uniform: {dict(pairs)}")


if __name__ == "__main__":
    unittest.main()
