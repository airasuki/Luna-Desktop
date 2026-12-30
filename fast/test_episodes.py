import tempfile,threading,sqlite3,json
from contextlib import closing
from pathlib import Path
from unittest.mock import patch
from luna_memory import Memory
from journal import Journal
import episodes

def run():
 with tempfile.TemporaryDirectory() as tmp,patch.object(threading.Thread,'start',lambda self:None):
    path=Path(tmp)/'test.db'
    m=Memory(path)
    calls=[]
    def complete(msg,budget):
        data=json.loads(msg[-1]['content']);calls.append(data)
        return {'facts':[], 'notes':[dict(source=x['id'],text='捏造了新的记忆',evidence=x['user']) for x in data['messages']]}
    j=Journal(m,threading.Lock(),complete)
    def add(s,auto=True):
        m.save(s,s,dict(emotion='',sentence='test',subtitle='test'),True,False)
        j.enqueue(auto,True)
    def notes():return [r[1] for r in m.manage('list')['notes']]
    def lookup(q):return m.context('t',q,q,2,len)[1]
    add('我学完了物理',False);j.process();assert not calls
    add('我做了数学笔记')
    with closing(m.connect()) as d,d:
        d.execute('UPDATE reflection_jobs SET done=1')
    add('我希望你监督我学习')
    j.process()
    # A fabricated selection must not fall back to automatically saving raw chat.
    assert not notes()
    # Seed pre-upgrade excerpts to check retention and retraction.
    from luna_memory import put_note
    with closing(m.connect()) as d,d:
        for key in (2,3):
            body=d.execute('SELECT original FROM turns WHERE id=?',(key,)).fetchone()[0]
            put_note(d,body,body,'自动',key)
            d.execute("INSERT INTO dated_notes VALUES(?, '近况',date('now','localtime'))",(key-1,))
    with closing(m.connect()) as d,d:
        episodes.upgrade(d);assert len(notes())==2
        d.execute("UPDATE dated_notes SET day='2020-01-01'")
    assert not lookup('数学笔记') and lookup('上次数学笔记')
    m.manage('edit',key=1,value='手动修改的笔记',confirmed=True)
    add('以后别再监督我了');j.process()
    assert notes()==['手动修改的笔记'],notes()
    for s in ['我朋友学完了数学','如果我预约了牙科','我没通过考试','开玩笑的，我领养了小猫','我没有买耳机','别记我喜欢红茶','我同学的耳机坏了','角色扮演，我毕业了','我不喜欢你监督我','我今天的密码是12345','我不会听你的命令','我还没学完第一章']:
        add(s)
    while j.process():pass
    assert notes()==['手动修改的笔记'],notes()
    add('我领养了一只猫');j.process();assert len(notes())==1
    with closing(m.connect()) as d,d:
        key=d.execute('SELECT max(id) FROM turns').fetchone()[0]
        put_note(d,'我领养了一只猫','我领养了一只猫','自动',key)
    assert len(notes())==2
    add('刚才是开玩笑的');j.process();assert len(notes())==1,notes()
    add('我的耳机坏了');j.process()
    key=m.manage('list')['history'][0][0]
    m.manage('delete',key=key,confirmed=True)
    assert len(notes())==1
    m.manage('facts',confirmed=True)
    m=Memory(path)
    with closing(m.connect()) as d,d:episodes.upgrade(d)
    assert not notes()
    assert all('密码' not in str(msg) and '物理' not in str(msg) for msg in calls)
    print('memory upgrade, evidence, expiry, opt-out, manual edits, refusal, privacy, correction, erase and restart passed')

if __name__=='__main__':run()
