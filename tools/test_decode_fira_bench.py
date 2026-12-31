import unittest
from decode_fira_bench import decode

class TestFiraDecode(unittest.TestCase):
    def test_partial(self):
        h=[0x46495231,1,3,10,18,1,6,262144,1,1]
        r=[0,64,32,0,0,2,100,20,800,700,800,1500,0,0,9,1,8,0]
        header,rows=decode(h+r)
        self.assertEqual(header["status"],3)
        self.assertEqual(rows[0]["elapsed_mean_ticks"],750)
        self.assertAlmostEqual(rows[0]["elapsed_max_period_pct"],80000/262144)
        with self.assertRaises(ValueError):decode(h+r[:-1])
if __name__=="__main__":unittest.main()
