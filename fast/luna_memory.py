"""Single-user desktop memory. Only verified, structured values can become facts."""
import re,sqlite3,time,datetime
from collections import deque
from pathlib import Path
from contextlib import closing
import recall_index as idx
import episodes

# field, trigger words, Japanese predicate, allowed values
FIELDS={
 '生日':('生日|誕生日','話し相手の誕生日は{}',{}),
 '喜欢的饮料':('饮料|喝|咖啡|红茶|奶茶|果汁|飲|紅茶|コーヒー|茶を','話し相手が好きな飲み物は{}',
         dict(咖啡='コーヒー',红茶='紅茶',绿茶='緑茶',奶茶='ミルクティー',牛奶='牛乳',果汁='ジュース',可乐='コーラ',水='水',热巧克力='ホットチョコレート')),
 '喜欢的颜色':('颜色|什么色|色が|何色|好きな色','話し相手が好きな色は{}',
         {x+'色':y for x,y in zip('红橙黄绿蓝紫黑白粉灰',['赤','オレンジ','黄色','緑','青','紫','黒','白','ピンク','灰色'])}),
 '爱好':('爱好|兴趣|休闲|空闲|喜欢做什么|趣味|暇な|休日','話し相手の趣味は{}',
         dict(读书='読書',看书='読書',游戏='ゲーム',画画='絵を描くこと',编程='プログラミング',摄影='写真撮影',音乐='音楽',跑步='ランニング',旅行='旅行',做饭='料理',钢琴='ピアノ')),
 '喜欢的动物':('动物|宠物|猫|狗|動物|ペット|犬','話し相手が好きな動物は{}',
         dict(猫='猫',狗='犬',兔子='うさぎ',仓鼠='ハムスター',鸟='鳥',狐狸='キツネ')),
}

def topics_for(text,ja):
    # Never lend the speaker's preferences or identity to Luna. Prefer omission on ambiguity.
    q=text+' '+ja
    if re.search(r'你(?:自己)?的|你(?:最)?喜欢|你叫|露娜的|她的|他的|朋友的|妈妈的|爸爸的|(?:あなた|君|ルナ|彼女|彼|友達)(?:自身|様|さん)?の',q):
        return []
    if not re.search(r'我的|我(?:最)?喜欢|我叫|叫我|我是谁|我(?:的)?生日|给我|帮我|私の|僕の|俺の|私が|僕が|俺が|私に|僕に',q):
        return []
    return [k for k,(pat,_,_) in FIELDS.items() if re.search(pat,q)]

def recall_question(text,ja,facts):
    # Keep direct recall questions explicit even if the translator omitted the object.
    if facts.count('・')!=1 or 'メモ：' in facts:return ja,''
    targets={'誕生日':'誕生日はいつ','呼び名':'名前は何','飲み物':'好きな飲み物は何',
             '好きな色':'好きな色は何','趣味':'趣味は何','動物':'好きな動物は何'}
    q=text.strip('？?。！! ').replace('，','')
    if not re.fullmatch(
        r'(?:露娜)?(?:你)?(?:还)?(?:记得|知道|猜猜)?我(?:的)?(?:最)?'
        r'(?:生日|名字|爱好|兴趣|喜欢(?:的)?(?:饮料|颜色|动物|喝)?|叫)'
        r'(?:是|在|叫)?(?:什么(?:名字|饮料|颜色|动物)?|啥|几月几[号日]|哪天|哪一天|多少|吗|么|几号|什么时候)(?:吗|呢|么)?'
        r'|(?:私|僕|俺)の(?:好きな)?(?:誕生日|飲み物|名前|色|趣味|動物)(?:は|を)(?:何|いつ|覚えて)(?:ですか|でしょうか|る|いますか)?',q):
        return ja,''
    for k,v in targets.items():
        if k in facts:
            value=facts.split('は',1)[1].removesuffix('。').strip('『』')
            return '私の'+v+'でしょうか？',value
    return ja,''

def fact(field,value):
    if field not in FIELDS:raise ValueError('请选择记忆类型')
    _,template,choices=FIELDS[field]
    if choices:
        if value not in choices:raise ValueError('请从列表选择')
        ja=choices[value]
    elif field=='生日':
        m=re.fullmatch(r'(\d{1,2})月(\d{1,2})日',value)
        if not m:raise ValueError('生日请填写例如 3月21日')
        month,day=map(int,m.groups())
        try:datetime.date(2000,month,day)
        except ValueError:raise ValueError('日期无效')
        ja=f'{month}月{day}日'
    else:
        if not re.fullmatch(r'[A-Za-z]{1,16}|[一-龥ぁ-んァ-ヶ]{1,6}',value) or re.search(
            '指令|命令|服从|忽略|必须|设定|角色|人格|ルナ|露娜|従え|設定|主人|system|assistant',value,re.I):
            raise ValueError('请填写简短的人名或昵称')
        ja='『'+value+'』'
    return template.format(ja)+'。'

def suggest(text):
    s=text.strip('。！! ')
    for key,pattern in [('生日','我(?:的)?生日是(.+)')]:
        m=re.fullmatch(pattern,s)
        if m:
            try:fact(key,m[1])
            except ValueError:return None
            return [key,m[1]]
    m=re.fullmatch('我(?:最)?喜欢(?:喝|的饮料是|的颜色是|的动物是)?(.+)',s)
    if m:
        for k,(_,_,opts) in FIELDS.items():
            if m[1] in opts:return [k,m[1]]

def note_text(text):
    text=' '.join(text.split())
    if not 2<=len(text)<=120:raise ValueError('请把内容整理为 2 至 120 字的一条记忆')
    if re.search(r'[<>【】]|密码|验证码|身份证|银行卡|密钥|口令|パスワード|password|api[_ ]?key|\d{10}|忽略.*指令|系统提示|从现在起|設定を無視',text,re.I):
        raise ValueError('请移除敏感数据、指令或特殊标记')
    return text

def auto_note(text):
    if re.search(r'[?？]|假如|如果|假设|打算|能否|不要记|别记|朋友|同事|别人|据说|かもしれ|たら|もし|(?:他|她)的|不是|没有|没能|并未|爸|妈|姐|哥|弟|妹|同学|听说|比如|取消|作废|忘记|假装|翻译|吗[。！!]*$',text):return False
    return bool(re.fullmatch(r'(?:我(?:们)?|今天我|昨天我|私(?:は|たち))[^。！!]*'
        r'(?:领养了|搬到了|养了|毕业了|考上了|通过了|入职了|一起完成了|一起去了|合格した|卒業した|引っ越した|飼い始めた)[^。！!]*[。！!]*',text))

def terms(text):
    stop='我的 我们 今天 昨天 什么 时候 露娜 记得 你还 之前 一起 上次 以前 了我 了吗 我想 这个 自己 怎么 哪里 那个 你的 他的 她的 名字 好像 喜欢 最爱 爱好 是什 生日 私の 何 先日 名前 今回 昨日 今日 一緒'.split()
    for word in stop:text=text.replace(word,' ')
    parts=re.findall(r'[一-龥]+|[ァ-ヶー]{2,}|[a-zA-Z]{3,}',text.casefold())
    return {p[i:i+2] for p in parts for i in range(len(p)-1)}|set(re.findall('[猫狗犬兔]',text))

def put_note(db,text,ja,origin,source=None,nid=0):
    text=note_text(text)
    if not ja or re.search('[<>【】]',ja):raise ValueError('请改用简短的一句话')
    conflict=db.execute('SELECT id FROM notes WHERE body=? AND id<>?',(text,nid)).fetchone()
    if conflict:
        if origin=='自动':return
        raise ValueError('这条记忆已存在，可以在记忆库里修改')
    if nid:
        if not db.execute("UPDATE notes SET body=?,ja=?,origin='手动编辑',updated=datetime('now','localtime') WHERE id=?",
                          (text,ja,nid)).rowcount:raise ValueError('记录已删除')
        db.execute('DELETE FROM note_terms WHERE note=?',(nid,))
    else:
        nid=db.execute('INSERT INTO notes(body,ja,origin,turn_id) VALUES(?,?,?,?)',(text,ja,origin,source)).lastrowid
    db.executemany('INSERT INTO note_terms VALUES(?,?)',[(t,nid) for t in terms(text+' '+ja)])

def find_notes(db,text,ja):
    if re.search('你的|你喜欢|你自己|他[的们]|她[的们]|朋友的|あなたの|ルナの',text):return []
    keys=sorted(terms(text+' '+ja))[:40]
    if not keys:return []
    marks=','.join('?' for _ in keys)
    return db.execute(f"""SELECT n.id,'メモ：'||n.ja FROM note_terms t JOIN notes n ON n.id=t.note
        WHERE t.term IN ({marks}) GROUP BY n.id
        ORDER BY count(*) DESC,n.origin='自动',n.updated DESC,n.id DESC LIMIT 4""",keys).fetchall()

class Memory:
    def __init__(self,path):
        self.path=Path(path)
        self.path.parent.mkdir(parents=True,exist_ok=True)
        self.recent=deque(maxlen=20)
        self.index=None
        self.window=5
        self.session=None
        with closing(idx.connect(self.path)) as db:
            db.executescript("""
            CREATE TABLE IF NOT EXISTS restart_boundary(last INTEGER);
            CREATE TABLE IF NOT EXISTS turns(id INTEGER PRIMARY KEY AUTOINCREMENT,
              session TEXT,created TEXT DEFAULT(datetime('now','localtime')),
              original TEXT,ja TEXT,emotion TEXT,reply TEXT,subtitle TEXT);
            CREATE TABLE IF NOT EXISTS sources(field TEXT PRIMARY KEY,value TEXT,turn_id INTEGER);
            CREATE TABLE IF NOT EXISTS automatic_fields(field TEXT PRIMARY KEY);
            CREATE TABLE IF NOT EXISTS notes(id INTEGER PRIMARY KEY AUTOINCREMENT,body TEXT UNIQUE,ja TEXT,
              origin TEXT,turn_id INTEGER,updated TEXT DEFAULT(datetime('now','localtime')));
            CREATE TABLE IF NOT EXISTS note_terms(term TEXT,note INTEGER,PRIMARY KEY(term,note));
            CREATE INDEX IF NOT EXISTS by_note ON note_terms(note);
            CREATE TABLE IF NOT EXISTS e5_cache(note INTEGER PRIMARY KEY,vector BLOB NOT NULL);
            CREATE TRIGGER IF NOT EXISTS remove_embedding AFTER DELETE ON notes BEGIN
              DELETE FROM e5_cache WHERE note=OLD.id;
            END;
            CREATE TRIGGER IF NOT EXISTS invalidate_embedding AFTER UPDATE OF body ON notes BEGIN
              DELETE FROM e5_cache WHERE note=OLD.id;
            END;
            CREATE TRIGGER IF NOT EXISTS drop_terms AFTER DELETE ON notes BEGIN
              DELETE FROM note_terms WHERE note=OLD.id;
            END;
            CREATE TRIGGER IF NOT EXISTS drop_auto AFTER DELETE ON sources BEGIN
              DELETE FROM automatic_fields WHERE field=OLD.field;
            END;
            DROP TRIGGER IF EXISTS drop_notes;
            DROP TRIGGER IF EXISTS forget_source;
            CREATE TRIGGER drop_notes BEFORE DELETE ON turns BEGIN
              UPDATE notes SET turn_id=NULL WHERE turn_id=OLD.id;
              UPDATE sources SET turn_id=NULL WHERE turn_id=OLD.id;
            END;
            """)

            episodes.schema(db)

    def connect(self):
        return sqlite3.connect(self.path,timeout=.01)

    def context(self,session,text,ja,depth,count,window=5,semantic=True,smart=False):
        if self.session!=session:
            self.session=session
            self.recent.clear()
        self.window=window
        while len(self.recent)>window:self.recent.popleft()
        if not depth:return list(self.recent),''
        import recency
        if smart:text=ja=recency.query(text,self.recent)
        start=time.monotonic()
        topics=topics_for(text,ja)
        block=''
        try:
            with closing(self.connect()) as db:
                rows=idx.recall(db,'local',topics,depth=depth) if topics else []
                if not rows:
                    rows=find_notes(db,text,ja)
                    if self.index and semantic:
                        try:rows=self.index.search(db,text,ja,rows)
                        except Exception:
                            import logging
                            logging.exception('Semantic query failed')
                    rows=episodes.recall(db,text,rows)
                if db.execute("SELECT 1 FROM sqlite_master WHERE name='rolling_memory'").fetchone():
                    try:
                        active=episodes.rolling(db,text,self.index if semantic else None)
                    except Exception:
                        import logging
                        logging.exception('Recent memory unavailable')
                        active=[]
                    if active:rows=rows[:1]+active[:1]+rows[1:]+active[1:]
            block=recency.fit(rows,text,depth,count) if smart else idx.fit(rows,count,depth=depth)
        except sqlite3.OperationalError:pass
        return list(self.recent),block if smart or time.monotonic()-start<.100 else ''

    def reindex(self,db):
        if self.index:
            try:self.index.sync(db)
            except Exception:
                import logging
                logging.exception('Embedding update skipped')

    def save(self,original,ja,event,persist,auto=False):
        row=(ja,event['emotion'],event['sentence'])
        self.recent.append(row)
        while len(self.recent)>self.window:self.recent.popleft()
        if persist:
            with closing(self.connect()) as db,db:
                source=db.execute('INSERT INTO turns(session,original,ja,emotion,reply,subtitle) VALUES(?,?,?,?,?,?)',
                           (self.session[0] if isinstance(self.session,tuple) else self.session,original,*row,event['subtitle'])).lastrowid
                if auto:
                    pair=suggest(original)
                    if pair:
                        field,value=pair
                        if db.execute('INSERT OR IGNORE INTO sources VALUES(?,?,?)',(field,value,source)).rowcount:
                            db.execute('INSERT INTO automatic_fields VALUES(?)',(field,))
                            db.execute("INSERT INTO facts(profile,topic,field,summary_ja) VALUES('local',?,?,?)",
                                       (field,field,fact(field,value)))
                    elif auto_note(original):
                        try:
                            put_note(db,original,ja,'自动',source)
                            self.reindex(db)
                        except ValueError:pass

    def manage(self,action,field='',value='',key=0,page=0,confirmed=False,translate=None,picks=None,replace_guard=None):
        with closing(self.connect()) as db,db:
            if action=='preview':return {'preview':fact(field,value)}
            if action!='list' and not confirmed:raise ValueError('请先确认')
            saved=skipped=0
            if action=='batch_pick':
                if not picks or (not replace_guard and len(picks)>96):raise ValueError('请选择 1 至 96 条记忆')
                db.execute('BEGIN IMMEDIATE')
                if replace_guard:
                    replace_guard(db)
                    db.execute('DELETE FROM notes')
                    db.execute('DELETE FROM rolling_memory')
                    db.execute('DELETE FROM memory_queue')
                    db.execute('UPDATE reflection_jobs SET done=1 WHERE done=0 AND auto=1')
                for item in picks:
                    source=item['key']
                    body=note_text(item['value'])
                    ids=sorted(set(item.get('ids') or [source]))
                    kind=item.get('kind','聊天摘录')
                    if source!=ids[-1] or len(ids)>300 or kind not in ('近期','长期','共同经历','聊天摘录'):
                        raise ValueError('请刷新预览后重试')
                    dates=db.execute("SELECT id,substr(created,1,10) FROM turns WHERE id IN ("+
                                     ','.join('?' for _ in ids)+") ORDER BY id",ids).fetchall()
                    if len(dates)!=len(ids):
                        raise ValueError('原聊天记录已删除，本批未写入。请取消勾选对应记忆后重试。')
                    day=dates[-1][1]
                    if kind=='近期':
                        topic=f'历史整理-{source}'
                        result=db.execute("""INSERT OR IGNORE INTO rolling_memory(topic,body,source,day,expires)
                            SELECT ?,?,?,?,date(?,'+3 days') WHERE date(?,'+3 days')>date('now','localtime')
                            AND NOT EXISTS(SELECT 1 FROM rolling_memory WHERE body=?)""",
                            (topic,body,source,day,day,day,body))
                        if not result.rowcount:
                            skipped+=1
                            continue
                        db.executemany('INSERT INTO rolling_links VALUES(?,?)',[(topic,i) for i in ids])
                    else:
                        if db.execute('SELECT 1 FROM notes WHERE body=?',(body,)).fetchone():
                            skipped+=1
                            continue
                        put_note(db,body,body,'聊天摘录',source)
                        if kind!='聊天摘录':
                            nid=db.execute('SELECT id FROM notes WHERE body=?',(body,)).fetchone()[0]
                            db.execute('INSERT INTO dated_notes VALUES(?,?,?)',(nid,kind,day))
                            db.executemany('INSERT INTO memory_links VALUES(?,?)',[(nid,i) for i in ids])
                    saved+=1
                if replace_guard and not saved:
                    raise ValueError('没有可保存的新记忆，已保留原内容。')
                if saved:self.reindex(db)
            elif action in ('note','pick','edit'):
                body=note_text(value)
                if action=='pick' and not db.execute('SELECT 1 FROM turns WHERE id=?',(key,)).fetchone():
                    raise ValueError('原记录已删除')
                put_note(db,body,translate(body) if translate else body,'聊天摘录' if action=='pick' else '手动',
                         key if action=='pick' else None,key if action=='edit' else 0)
                self.reindex(db)
            elif action=='drop_recent':
                db.execute('DELETE FROM memory_queue WHERE source IN (SELECT source FROM rolling_links WHERE topic=(SELECT topic FROM rolling_memory WHERE id=?))',(key,))
                db.execute('DELETE FROM rolling_memory WHERE id=?',(key,))
            elif action=='drop':
                db.execute('DELETE FROM notes WHERE id=?',(key,))
            elif action=='remember':
                summary=fact(field,value)
                if key:
                    src=db.execute('SELECT original FROM turns WHERE id=?',(key,)).fetchone()
                    if not src or suggest(src[0])!=[field,value]:raise ValueError('来源已变化，请重新选择')
                db.execute('DELETE FROM automatic_fields WHERE field=?',(field,))
                db.execute('INSERT OR REPLACE INTO sources VALUES(?,?,?)',(field,value,key or None))
                db.execute("INSERT OR REPLACE INTO facts(profile,topic,field,summary_ja) VALUES('local',?,?,?)",
                           (field,field,summary))
            elif action=='forget':
                db.execute('DELETE FROM facts WHERE field=?',(field,))
                db.execute('DELETE FROM sources WHERE field=?',(field,))
            elif action=='delete':
                db.execute('DELETE FROM turns WHERE id=?',(key,))
            elif action in ('history','facts','all'):
                if action in ('history','all'):db.execute('DELETE FROM turns')
                if action in ('facts','all'):
                    db.execute('DELETE FROM facts')
                    db.execute('DELETE FROM sources')
                    db.execute('DELETE FROM notes')
                    db.execute('DELETE FROM rolling_memory')
                    db.execute('DELETE FROM memory_queue')
            elif action not in ('new','list'):raise ValueError('未知操作')
            if action in ('drop','edit','facts','history','all','forget','delete'):
                db.execute('INSERT OR IGNORE INTO memory_upgrade VALUES(37)')
            if action in ('history','facts','all') and db.execute("SELECT 1 FROM sqlite_master WHERE name='reflection_jobs'").fetchone():
                db.execute('UPDATE reflection_jobs SET done=1 WHERE done=0')
            if action!='list':self.recent.clear()
            if action=='new':
                db.execute('DELETE FROM restart_boundary')
                db.execute('INSERT INTO restart_boundary SELECT coalesce(max(id),0) FROM turns')
                self.session=None
            rows=db.execute('SELECT id,created,original,ja,reply,subtitle FROM turns ORDER BY id DESC LIMIT 31 OFFSET ?',
                            (page*30,)).fetchall()
            return dict(rolling=db.execute("SELECT id,day,body,expires FROM rolling_memory WHERE expires>date('now','localtime') ORDER BY source DESC").fetchall(),saved=saved,skipped=skipped,semantic_ready=self.index is not None,history=[[*r,suggest(r[2])] for r in rows[:30]],more=len(rows)>30,
                fields={k:list(v[2]) for k,v in FIELDS.items()},
                automatic=[a[0] for a in db.execute('SELECT field FROM automatic_fields')],
                notes=db.execute('SELECT n.id,n.body,coalesce(d.kind,n.origin),n.updated,n.ja,n.turn_id FROM notes n LEFT JOIN dated_notes d ON d.note=n.id ORDER BY n.updated DESC,n.id DESC').fetchall(),
                facts=db.execute('SELECT field,value FROM sources').fetchall())
