"""Regression checks for strict comparison and error/speed tiers."""
from pathlib import Path
import re
import unittest
from rank110 import rank, CASES


def row(name,fps,error=0):
    return dict(case=name,group='control' if name=='control' else 'pending',
                machine='test',texture_bytes=123,free_vram=345,
                fps=fps,changed=int(error>0),mae=error)


class FillTests(unittest.TestCase):
    def test_cases(self):
        text=(Path(__file__).resolve().parents[1]/'src/fillnames.h').read_text()
        self.assertEqual(re.findall(r'"([a-z0-9]+)"',text),['off']+CASES)
        self.assertEqual(len(set(CASES)),41)

    def test_ranks(self):
        items=[row('control',10),row('large',11),row('bands',12),
               row('crop',15,.5),row('corners',13,.1),row('nearest',14,.6)]
        self.assertTrue(rank(items))
        self.assertEqual([i['rank'] for i in items[1:]],[2,1,1,1,2])
        self.assertEqual([i['group'] for i in items],
                         ['control','exact','exact','quality','quality','quality'])

    def test_noisy_or_missing(self):
        for controls in ([],[row('control',10,.01)]):
            exact=row('local',15)
            self.assertFalse(rank(controls+[exact]))
            self.assertEqual(exact['group'],'excluded')

    def test_memory_and_build(self):
        a,b=row('control',12),row('walls',13)
        b['free_vram']-=1
        rank([a,b])
        self.assertEqual(b['group'],'excluded')
        b['machine']='different'
        with self.assertRaises(ValueError):
            rank([a,b])


if __name__=='__main__':
    unittest.main()
