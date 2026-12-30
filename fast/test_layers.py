"""Offline checks for the layered memory lifecycle using a disposable SQLite file."""
import json, tempfile, threading, unittest
from contextlib import closing
from pathlib import Path
from journal import Journal
from luna_memory import Memory


class Layers(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.m=Memory(Path(tmp.name)/'test.db')
        self.calls=[]
        self.answer={}
        self.j=Journal(self.m,threading.Lock(),self.complete,background=False)

    def complete(self,msg,budget):
        self.calls.append(json.loads(msg[-1]['content']))
        return dict({'facts':[],'notes':[]},**self.answer)

    def add(self,text):
        self.m.save(text,text,dict(emotion='',sentence='',subtitle='收到'),True,False)
        self.j.enqueue(True,False)
        with closing(self.m.connect()) as db:
            source=db.execute('SELECT max(id) FROM turns').fetchone()[0]
        return dict(source=source,evidence=text)

    def state(self):
        return self.m.manage('list')

    def tomorrow(self):
        with closing(self.m.connect()) as db,db:
            db.execute("UPDATE memory_queue SET day=date('now','localtime','-1 day')")
            db.execute("UPDATE turns SET created=datetime('now','localtime','-1 day')")

    def test_review(self):
        from journal import review_history
        self.add('我喜欢下围棋')
        self.add('今天终于赢了第一局围棋')
        def model(msg,**kw):
            rule=msg[0]['content']
            if '只复核 recent' in rule:
                return dict(recent=[dict(ids=[2],text='朝日赢了第一局围棋')],long=[dict(ids=[1],text='朝日喜欢下围棋')])
            if '从候选索引' in rule or '只复核 shared' in rule:
                return dict(shared=[dict(ids=[1,2],text='朝日分享了第一局围棋获胜的喜悦'),dict(ids=[999],text='无来源')])
            return dict(items=[])
        with closing(self.m.connect()) as db:
            preview=review_history(db,model)
        self.assertEqual(len(preview['items']),3)
        self.assertFalse(self.state()['notes'] or self.state()['rolling'])
        picks=[dict(key=x['id'],ids=x['ids'],kind=x['kind'],value=x['text']) for x in preview['items']]
        saved=self.m.manage('batch_pick',picks=picks,confirmed=True)
        self.assertEqual(len(saved['rolling']),1)
        self.assertEqual({x[2] for x in saved['notes']},{'长期','共同经历'})

    def test_batch(self):
        for i in range(11):self.add('我再学一会吧')
        self.assertFalse(self.j.process(force=False))
        self.add('我洗完澡了')
        self.assertTrue(self.j.process(force=False))
        self.assertEqual(len(self.calls),1)
        self.assertFalse(self.state()['notes'] or self.state()['rolling'])
        self.tomorrow()
        self.assertTrue(self.j.process())
        self.assertFalse(self.j.process())
        self.assertCountEqual([c['mode'] for c in self.calls],['recent','long','shared','daily'])
        self.assertEqual(set(self.calls[-1]['drafts']),{'long','shared'})
        self.assertFalse(self.state()['notes'])

    def test_progress(self):
        for text,status in [('我最近在练习陶艺拉坯','进行中'),('我终于学会陶艺拉坯了','已解决')]:
            item=self.add(text)
            self.answer=dict(recent=[dict(item,topic='陶艺拉坯',text=text,state=status)])
            self.j.process()
        rows=self.state()['rolling']
        self.assertEqual(len(rows),1)
        self.assertFalse(self.state()['notes'])
        self.assertIn('终于学会',self.m.context('a','我的陶艺拉坯进展如何？','',3,len,20,False,True)[1])
        with closing(self.m.connect()) as db,db:
            db.execute("UPDATE rolling_memory SET expires=date('now','localtime')")
        self.j.process()
        self.assertFalse(self.state()['rolling'])

    def test_boundary(self):
        item=self.add('以后不要再说自己碍事了')
        self.answer=dict(notes=[dict(item,kind='长期',text='朝日希望露娜不要再说自己碍事')])
        self.assertTrue(self.j.process(force=False))
        row=self.state()['notes'][0]
        self.assertEqual(row[2],'长期')
        self.m.manage('drop',key=row[0],confirmed=True)
        self.tomorrow()
        self.assertFalse(self.j.process())
        self.assertFalse(self.state()['notes'])

    def test_shared(self):
        a=self.add('我练陶艺时总是把泥坯弄歪')
        b=self.add('你鼓励我以后我终于做好了陶艺杯子')
        self.j.process()
        self.tomorrow()
        item=dict(b,kind='共同经历',text='朝日练陶艺时泥坯总歪，后来在露娜鼓励下做好了杯子',
                  earlier=a['source'],before=a['evidence'])
        self.answer=dict(notes=[item])
        self.j.process()
        self.assertEqual(self.state()['notes'][0][2],'共同经历')
        self.m.manage('delete',key=a['source'],confirmed=True)
        self.assertEqual(self.state()['notes'][0][2],'共同经历')
        self.m.manage('delete',key=b['source'],confirmed=True)
        self.assertEqual(self.state()['notes'][0][2],'共同经历')
        self.assertIsNone(self.state()['notes'][0][5])

    def test_restart_and_shared_across_days(self):
        a=self.add('第一次参加合唱排练我一直跟不上节奏')
        self.answer=dict(recent=[dict(a,topic='合唱排练',text='合唱排练跟不上节奏',state='受阻')])
        self.j.process()
        self.tomorrow()
        self.answer={}
        self.j.process()
        self.j=Journal(Memory(self.m.path),threading.Lock(),self.complete,background=False)
        b=self.add('多亏你帮我数拍子，我终于跟上合唱排练的节奏了')
        self.answer=dict(recent=[dict(b,topic='合唱排练',text='已跟上合唱排练的节奏',state='已解决')])
        self.j.process()
        self.tomorrow()
        self.answer=dict(notes=[dict(b,kind='共同经历',text='朝日合唱排练跟不上节奏，后来经露娜帮助跟上了',
                                    earlier=a['source'],before=a['evidence'])])
        self.j.process()
        self.assertEqual(self.calls[-1]['earlier_context'][0]['id'],a['source'])
        self.assertEqual(self.state()['notes'][0][2],'共同经历')
        self.assertFalse(self.state()['rolling'])

    def test_erase_during_generation(self):
        item=self.add('以后请叫我小禾')
        def erase(*args,**kwargs):
            self.m.manage('facts',confirmed=True)
            return dict(facts=[],notes=[dict(item,text='以后请叫我小禾',kind='长期')])
        self.j.complete=erase
        self.j.process()
        self.assertFalse(self.state()['notes'])
        self.tomorrow()
        self.assertFalse(self.j.process())

    def test_independent_delete(self):
        from life import Life
        from diary14 import Book
        life=Life(self.m.path)
        Book(life,None,None,None)
        item=self.add('我准备完成一个陶艺项目')
        key=item['source']
        self.answer=dict(recent=[dict(item,text='用户准备完成一个陶艺项目',topic='陶艺',state='进行中')])
        self.j.process()
        self.assertIn('朝日',self.state()['rolling'][0][2])
        with closing(self.m.connect()) as db,db:
            db.execute("INSERT INTO diaries(day,body) SELECT substr(created,1,10),'独立保存' FROM turns")
            db.execute("INSERT INTO life_events(topic,body,source) VALUES('陶艺','陶艺项目',?)",(key,))
        self.m.manage('delete',key=key,confirmed=True)
        self.assertFalse(self.state()['history'])
        self.assertTrue(self.state()['rolling'])
        self.assertEqual(len(self.j.listing()['diaries']),1)
        with closing(self.m.connect()) as db:
            self.assertEqual(db.execute('SELECT body,source FROM life_events').fetchone(),('陶艺项目',None))

    def test_reject_imagined_meal(self):
        a=self.add('我已经几天没吃早餐了')
        b=self.add('我买好早餐回来了')
        self.j.process()
        self.tomorrow()
        self.answer=dict(notes=[dict(b,kind='共同经历',text='朝日买好早餐后和露娜一起吃早餐',
                                    earlier=a['source'],before=a['evidence'])])
        self.j.process()
        self.assertFalse(self.state()['notes'])

    def test_negative_preference(self):
        item=self.add('以后不要再叫我小禾')
        self.answer=dict(notes=[dict(item,kind='长期',text='请叫我小禾')])
        self.j.process()
        self.assertFalse(self.state()['notes'])

    def test_erase(self):
        self.add('我的密码是123456')
        a=self.add('我准备完成一个陶艺项目')
        self.answer=dict(recent=[dict(a,text=a['evidence'],topic='陶艺',state='进行中')])
        self.j.process()
        self.assertNotIn('123456',str(self.calls))
        key=self.state()['rolling'][0][0]
        self.m.manage('drop_recent',key=key,confirmed=True)
        self.assertFalse(self.state()['rolling'])
        self.tomorrow()
        self.j.process()
        self.assertEqual(len(self.calls),1)



    def test_rebuild(self):
        from unittest.mock import patch
        import sqlite3
        from journal import rebuild_history
        self.add('我喜欢去看海')
        self.m.manage('note',value='旧笔记',confirmed=True)
        def read(path):
            with closing(sqlite3.connect(path)) as db:
                return (db.execute('select * from turns').fetchall(),db.execute('select body from notes').fetchall())
        old=read(self.m.path)
        def rebuild(fn):
            with patch('journal.layered_review',side_effect=fn):
                return rebuild_history(self.m,self.j.lock,self.complete)
        def good(batch,_):
            return dict(recent=[],shared=[],long=[dict(ids=[batch[0]['id']],text='朝日喜欢看海。')])
        with self.assertRaises(ValueError):
            rebuild(lambda *_:dict(recent=[],shared=[],long=[]))
        self.assertEqual(old,read(self.m.path))
        def stale(*args):
            self.add('今天出门了')
            return good(*args)
        with self.assertRaisesRegex(ValueError,'记录发生变化'):rebuild(stale)
        self.assertEqual(old[1],read(self.m.path)[1])
        old=read(self.m.path)
        result=rebuild(good)
        self.assertEqual(read(result['backup']),old)
        self.assertEqual(read(self.m.path),(old[0],[('朝日喜欢看海。',)]))


    def test_full_history(self):
        from unittest.mock import patch
        from journal import rebuild_history
        self.add('第一条')
        with closing(self.m.connect()) as db,db:
            columns=','.join(x[1] for x in db.execute('pragma table_info(turns)') if x[1]!='id')
            for _ in range(300):
                db.execute(f'INSERT INTO turns({columns}) SELECT {columns} FROM turns LIMIT 1')
        batches=[]
        def extract(batch,_):
            batches.append(len(batch))
            return dict(recent=[],shared=[],long=[dict(ids=[x['id']],text=f"朝日记忆第{x['id']}条") for x in batch[:10]])
        with patch('journal.layered_review',side_effect=extract):
            result=rebuild_history(self.m,self.j.lock,self.complete)
        self.assertEqual(batches,[300,1])
        self.assertEqual(result['saved'],11)


if __name__=='__main__':unittest.main(verbosity=2)
