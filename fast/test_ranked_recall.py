"""Offline tests for ranked recall. No model files or personal data required."""
import sqlite3
import unittest
from datetime import date, timedelta

import episodes
import recency
import semantic
from life import related


class RecallTest(unittest.TestCase):
    def setUp(self):
        self.db=sqlite3.connect(':memory:')
        self.addCleanup(self.db.close)
        self.db.execute('CREATE TABLE notes(id INTEGER PRIMARY KEY,body TEXT)')
        self.db.execute('CREATE TABLE turns(id INTEGER PRIMARY KEY)')
        episodes.schema(self.db)
        self.rows=[]
        for i,s in enumerate(['我喜欢刻橡皮章。','我周末常去观鸟。','我最近在收集矿石。'],1):
            self.db.execute('INSERT INTO notes VALUES(?,?)',(i,s))
            self.db.execute('INSERT INTO dated_notes VALUES(?,?,?)',(i,'近况',date.today().isoformat()))
            self.rows.append((i,'メモ：'+s))

    def test_preserve_order_and_distinct_same_kind(self):
        q='我有什么业余爱好？'
        candidates=self.rows[::-1]
        result=episodes.recall(self.db,q,candidates)
        self.assertEqual([i for i,_ in result],[3,2,1])
        self.assertIn(date.today().isoformat(),result[0][1])
        block=recency.fit(result,q,3,len)
        self.assertLess(block.index('矿石'),block.index('观鸟'))
        self.assertNotIn('橡皮章',block)

    def test_expiry_and_privacy(self):
        old=(date.today()-timedelta(days=20)).isoformat()
        self.db.execute('UPDATE dated_notes SET day=?',(old,))
        self.assertFalse(episodes.recall(self.db,'我喜欢什么？',self.rows))
        self.assertTrue(episodes.recall(self.db,'以前我喜欢什么？',self.rows))
        for q in ['我朋友以前有什么爱好？','别提我以前的事','我以前的密码是什么？']:
            self.assertFalse(episodes.recall(self.db,q,self.rows))
            self.assertFalse(semantic.needs_memory(q))

    def test_evidence(self):
        self.assertFalse(episodes.supports('我跑了几分钟？','2026-01-01 近况「我跑了三天」'))
        self.assertTrue(episodes.supports('我跑了几分钟？','我跑了三十分钟'))
        self.assertFalse(episodes.supports('我考了几分？','我花了30分钟'))
        self.assertFalse(episodes.supports('后来我去了那里吗？','我计划去那里'))
        self.assertFalse(episodes.supports('我买的台灯花了多少钱？','我买杯子花了十元'))
        self.assertTrue(related('昨天刻橡皮章顺利吗？','我刻橡皮章了'))
        self.assertFalse(related('我朋友在刻橡皮章','我刻橡皮章了'))


if __name__=='__main__':
    unittest.main()
