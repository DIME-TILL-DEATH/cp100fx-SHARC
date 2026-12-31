import unittest
from decode_dsp_bench import decode, compare, chorus_probe_pairs, PHASES

def fixture(ticks=10, clock=1, pmctl=16):
    # one case, six phases; deliberately minimal synthetic decoder fixture
    header = [0x44534231,1,2,17,108,96,1,1,400000000,262144,pmctl,0,32,48828,1,0,clock]
    row = [1,1,0,64,0,1,1,1,1,0,0,0]
    phase = [2,2,2,ticks,ticks,0,2*ticks,0,0,0,123,0x3f000000,0,0,0,0]
    return header + row + phase * len(PHASES)

class DecodeTests(unittest.TestCase):
    def report(self, words):
        h, r = decode(words)
        return {"header": h, "rows": r}

    def test_decode(self):
        h, r = decode(fixture())
        self.assertEqual(h["rows_written"], 1)
        self.assertEqual(len(r), 6)
        self.assertEqual(r[0]["mean_ticks"], 10)
        self.assertEqual(r[0]["peak"], .5)
        self.assertAlmostEqual(r[0]["max_budget_pct"], 1000/262144)
        self.assertEqual(r[0]["mean_budget_pct"], r[0]["max_budget_pct"])

    def test_word_count(self):
        with self.assertRaises(ValueError):
            decode(fixture()[:-1])

    def test_comparison(self):
        delta = compare(self.report(fixture()), self.report(fixture(8)))
        self.assertEqual(len(delta), 6)
        self.assertEqual(delta[0]["max_delta_ticks"], -2)
        self.assertAlmostEqual(delta[0]["max_delta_pct"], -20)
        self.assertFalse(delta[0]["hash_changed"])

    def test_expanded_common_cases(self):
        old = fixture()
        extra = fixture()[17:]
        extra[0] = 13
        expanded = old[:17] + old[17:] + extra
        expanded[6] = expanded[7] = 2
        with self.assertRaises(ValueError):
            compare(self.report(old), self.report(expanded))
        self.assertEqual(len(compare(self.report(old), self.report(expanded), True)), 6)
        expanded[2] = 3
        expanded[15] = 1
        expanded[17+108+4] = 64
        self.assertEqual(len(compare(self.report(old), self.report(expanded), True)), 6)
        expanded[17+4] = 64
        with self.assertRaises(ValueError):
            compare(self.report(old), self.report(expanded), True)

    def test_chorus_same_run_probe(self):
        old = fixture()
        old[17:20] = [3, 1, 2]
        new = fixture(8)[17:]
        new[0:3] = [3, 1, 6]
        both = old + new
        both[6] = both[7] = 2
        pairs = chorus_probe_pairs(self.report(both))
        self.assertEqual(len(pairs), 6)
        self.assertTrue(all(p["comparable"] and p["hash_equal"] and p["peak_equal"] for p in pairs))
        self.assertEqual(pairs[0]["candidate_max_ticks"], 8)
        self.assertAlmostEqual(pairs[0]["candidate_max_budget_pct"], 800/262144)
        both[17+108+12+10] = 456
        self.assertFalse(chorus_probe_pairs(self.report(both))[0]["hash_equal"])
        both[17+108+4] = 64
        self.assertFalse(chorus_probe_pairs(self.report(both))[0]["comparable"])

    def test_chorus_block_probe(self):
        old = fixture()
        old[17:20] = [3, 2, 3]
        new = fixture(7)[17:]
        new[0:3] = [3, 2, 9]
        both = old + new
        both[6] = both[7] = 2
        pairs = chorus_probe_pairs(self.report(both))
        self.assertEqual(len(pairs), 6)
        self.assertTrue(all(p["comparable"] and p["hash_equal"] and p["reference_variant"] == 3 for p in pairs))

    def test_reject_incompatible(self):
        for other in (fixture(clock=0), fixture(pmctl=17)):
            with self.assertRaises(ValueError):
                compare(self.report(fixture()), self.report(other))
        with self.assertRaises(ValueError):
            compare(self.report(fixture(clock=0)), self.report(fixture(clock=0)))

if __name__ == "__main__":
    unittest.main()
