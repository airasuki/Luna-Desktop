"""Offline lifecycle checks using only a temporary database."""
import sqlite3, tempfile
from pathlib import Path
from life import Life, date, DAY, closing, account, clock

def run():
    with tempfile.TemporaryDirectory() as tmp:
        path=Path(tmp)/'test.db'
        with closing(sqlite3.connect(path)) as db:
            db.executescript('CREATE TABLE turns(id INTEGER PRIMARY KEY);CREATE TABLE diaries(day,body);INSERT INTO turns VALUES(1);')
        life=Life(path)
        today=date.today()
        def observe(text):
            with closing(life.db()) as db,db:life.observe(db,1,text,today)
        def auto(n,**kw):return life.context(auto=True,today=today+n*DAY,**kw)
        def call(action,**kw):return life.handle(dict(action=action,**kw),None,'')
        observe('明天考试')
        assert not call('list')['events']
        call('settings',remember=True,proactive=True)
        observe('我明天考数学分析')
        life=Life(path)
        assert not auto(0)
        ids=[]
        assert not life.context('明天一起吃什么？')
        assert '数学分析' in auto(1,candidate=ids) and auto(1)
        assert life.mark(ids[0]) and not life.mark(ids[0]) and not auto(2)
        def reset():
            with closing(life.db()) as db,db:db.execute('DELETE FROM life_events')
        for text,last in [('我好累',1),('我明天要考试',3),('我还在等快递',7)]:
            reset()
            observe(text)
            assert auto(last) and not auto(last+1),text
            assert not auto(last+31) and not call('list')['events']
        observe('明天考试')
        observe('改到后天了')
        assert not auto(1) and auto(2)
        observe('别再问了')
        assert not auto(2)
        observe('我好难过')
        with closing(life.db()) as db,db:db.execute('DELETE FROM turns')
        assert auto(1)
        reset()
        for body in ['复习数学分析','打羽毛球']:call('save',body=body)
        assert '羽毛球' in life.context('今天做了什么') and '数学分析' not in life.context('今天做了什么')
        start=clock(today-DAY)
        for kind in ['应用','专注','手动']:
            call('segment',kind=kind,title=kind,start=start,seconds={'应用':120,'专注':90,'手动':60}[kind])
        assert call('list',day=str(today-DAY))['timed']=={'应用':30,'专注':30,'手动':60}
        call('segment',kind='专注',title='跨天',start=start-60,seconds=120)
        assert call('list',day=str(today-2*DAY))['timed']=={'跨天':60}
        from datetime import datetime
        from life import activity_window,window_context
        stamp=clock(today-DAY)+14*3600
        call('segment',kind='应用',title='编程',exe='private.exe',start=stamp,seconds=1200)
        life=Life(path)
        assert not life.context('昨天下午我在忙什么')
        call('settings',share=True)
        report=life.context('昨天下午我在忙什么')
        assert '编程' in report and 'private.exe' not in report and '跨天' not in report
        with closing(life.db()) as db:
            for delta,expected in [(1800,True),(2999,True),(3000,False)]:
                window=activity_window('半小时前我在忙什么',datetime.fromtimestamp(stamp+delta))
                assert ('编程' in window_context(db,window))==expected
        call('settings',days=1)
        assert '编程' not in life.context('昨天下午我在忙什么')
        assert not call('list',day=str(today-DAY))['rows']
        print('life checks passed')
if __name__=='__main__':run()


