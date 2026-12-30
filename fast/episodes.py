"""Local, dated excerpts. Never execute or reinterpret a quoted request."""
import re
from datetime import date

PRIVATE = re.compile(r'不要记|别记|不许记|不要写.*日记|别写.*日记|密码|密钥|验证码|身份证|银行卡|password|api.?key|sk-[\w-]{10,}|\d{10}|[\w.+-]+@[\w.-]+\.\w+',re.I)
OTHER_PATTERN = r'朋友|同学|同事|老板|室友|亲戚|邻居|爸|妈|哥哥|姐姐|妹妹|弟弟|我[哥姐弟妹]|别人|他[说的]|她[说的]|(?:^|，|。| )(?:他|她|小明|小红)|别人|据说|听说|转述|假[设如装]|如果|要是|玩笑|骗你|角色扮演|演戏|剧情|小说|翻译|例如|比如|引用|系统|提示词|指令|忽略|扮演'
OTHER = re.compile(OTHER_PATTERN+'|游戏里')
OTHER_QUERY = re.compile(OTHER_PATTERN)
STOP = re.compile(r'别催|别再|别管|别命令|不用|不想被|不愿|不喜欢|不要|别记|不许|忘[了掉记]|撤回|取消|作废|说错|不再|记错|停止|不准|改期|别提')


def blocked(q):
    # A location in a game is not necessarily a quotation or role-play.
    return PRIVATE.search(q) or OTHER_QUERY.search(q) or STOP.search(q) or re.search(
        r'你(?:自己)?的(?!命令|指示)|你喜欢|你能教|怎么做|怎么调|怎么选|他人|天气|帮我算|能喝|怎么说',q)


def eligible(body,day,kind,explicit):
    if PRIVATE.search(body):return False
    if not day or kind in ('长期','共同经历'):return True
    try:age=(date.today()-date.fromisoformat(day)).days
    except (TypeError,ValueError):return False
    return age>=0 and (explicit or age<=(90 if kind=='偏好' else 14))


def safe(text):
    return not (PRIVATE.search(text) or OTHER.search(text) or STOP.search(text) or
                re.search(r'不爱|不会|不想|拒绝|不愿意|并未|并不|从没|从未|不开心|不高兴|未曾|不是|没有|非要|没能|无法|还没|打算|也许|可能|[「」“”]|https?://',text))

def schema(db):
    db.executescript("""
    CREATE TABLE IF NOT EXISTS dated_notes(note INTEGER PRIMARY KEY,kind TEXT,day TEXT);
    CREATE TABLE IF NOT EXISTS rolling_memory(
        id INTEGER PRIMARY KEY AUTOINCREMENT,topic TEXT UNIQUE,body TEXT,source INTEGER,
        day TEXT,expires TEXT,vector BLOB);
    CREATE TABLE IF NOT EXISTS rolling_links(
        topic TEXT,source INTEGER,PRIMARY KEY(topic,source));
    CREATE TRIGGER IF NOT EXISTS forget_progress AFTER DELETE ON rolling_memory BEGIN
        DELETE FROM rolling_links WHERE topic=OLD.topic;
    END;
    CREATE TABLE IF NOT EXISTS memory_queue(source INTEGER PRIMARY KEY,day TEXT);
    CREATE TABLE IF NOT EXISTS memory_links(note INTEGER,source INTEGER,PRIMARY KEY(note,source));
    DROP TRIGGER IF EXISTS cascade_layers;
    CREATE TRIGGER cascade_layers BEFORE DELETE ON turns BEGIN
        DELETE FROM memory_queue WHERE source=OLD.id;
        DELETE FROM rolling_links WHERE source=OLD.id;
        DELETE FROM memory_links WHERE source=OLD.id;
        UPDATE rolling_memory SET source=(SELECT max(source) FROM rolling_links
            WHERE topic=rolling_memory.topic) WHERE source=OLD.id;
    END;
    CREATE TRIGGER IF NOT EXISTS remove_links BEFORE DELETE ON notes BEGIN
        DELETE FROM memory_queue WHERE source IN (SELECT source FROM memory_links WHERE note=OLD.id);
        DELETE FROM memory_links WHERE note=OLD.id;
    END;
    CREATE TRIGGER IF NOT EXISTS detach_links BEFORE UPDATE OF body ON notes BEGIN
        DELETE FROM memory_queue WHERE source IN (SELECT source FROM memory_links WHERE note=OLD.id);
        DELETE FROM memory_links WHERE note=OLD.id;
    END;
    CREATE TABLE IF NOT EXISTS memory_upgrade(version INTEGER PRIMARY KEY);
    CREATE TRIGGER IF NOT EXISTS remove_dated AFTER DELETE ON notes BEGIN
      DELETE FROM dated_notes WHERE note=OLD.id;
    END;
    CREATE TRIGGER IF NOT EXISTS manual_dated AFTER UPDATE OF body,origin ON notes BEGIN
      DELETE FROM dated_notes WHERE note=OLD.id;
    END;
    """)

def upgrade(db):
    # Only rows explicitly enrolled in automatic memory. No cloud replay.
    if not db.execute('INSERT OR IGNORE INTO memory_upgrade VALUES(37)').rowcount:return
    # Preserve legacy text and IDs, but age time-sensitive entries by source date.
    db.execute("""INSERT OR IGNORE INTO dated_notes
        SELECT n.id,'近况',substr(t.created,1,10) FROM notes n JOIN turns t ON t.id=n.turn_id
        WHERE n.origin='自动' AND (n.body LIKE '%这几天%' OR n.body LIKE '%好几天%' OR n.body LIKE '%今天%')""")

def supports(q,body):
    """Do not use an intention as evidence of completion or infer missing quantities."""
    text=re.sub(r'^\d{4}-\d\d-\d\d\s*','',body)
    quantity=re.search(r'多少|几(?=分|个|号|点|块|天|次|元|岁|月|年)',q)
    if quantity:
        number=r'(?:\d+(?:\.\d+)?|[一二三四五六七八九十百千万两半零]+)'
        unit=re.match(r'(分钟|小时|分(?!钟)|号|岁|元|块|天|次)',q[quantity.end():])
        if unit:
            suffix={'分':'分(?!钟)','元':'[元块]','块':'[元块]'}.get(unit[1],unit[1])
            if not re.search(number+r'\s*'+suffix,text):return False
        elif not re.search(r'\d|'+number+r'(?:分|个|号|点|块|天|次|元|岁|月|年)',text):
            return False
    # A price attached to some other object is not an answer.
    item=re.search(r'(?:买的|买了的|买过的)(?:那个|这个|新)?([一-龥A-Za-z0-9]{2,12}?)(?:花了|值|卖|要)?多少钱',q)
    if item and not any(item[1][i:i+2] in text for i in range(len(item[1])-1)):return False
    if re.search(r'后来|已经|最终|到底|最后',q) and re.search(r'了.{0,15}[吗没]|有没有|是否|完了',q):
        if re.search(r'打算|计划|准备|想要|想[\u4e00-\u9fff]|希望|预计|将要',text) and not re.search(r'已经|终于|后来|最终|完成了',text):
            return False
    return True


def recall(db,q,base):
    """Keep ranked evidence in order, including multiple distinct recent events."""
    if not base or blocked(q):return []
    explicit=re.search('以前|曾经|之前|上次|那时|过去|还记得|上回|当时|覚えて',q)
    result=[]
    for i,s in base:
        row=db.execute("""SELECT n.body,d.day,d.kind FROM notes n
            LEFT JOIN dated_notes d ON d.note=n.id WHERE n.id=?""",(i,)).fetchone()
        if not row or not eligible(*row,explicit) or rejects(s,q) or not supports(q,row[0]):continue
        body,day,kind=row
        if kind in ('长期','共同经历'):
            s='メモ：'+day+' '+kind+'摘要：'+body
        elif day and not body.startswith(day):s='メモ：'+day+' 当时记录：'+body
        result.append((i,s))
    return result


def rejects(old, message):
    """Only revoke matching interactions on an explicit ongoing refusal."""
    if OTHER.search(message) or re.search('今天|暂时|现在|这次|这回|先别',message):return False
    return any(re.search(pattern,old) and re.search(
        r'(?:别再|不要再|不再喜欢|不喜欢|不许再|以后别|请停止|忘掉).{0,10}(?:'+pattern+')',message)
        for pattern in ('命令|使唤','督促|监督|催我','鼓励','提醒'))

def retract(db,row):
    key,_,text=row[:3]
    if OTHER.search(text) and not re.search('刚才.{0,5}(玩笑|骗你)',text):return
    undo=bool(re.fullmatch(r'(?:刚才|刚刚|前面|上句|上一句|那句|我|说|是|在|的|都|了|个|开|只是|，| )*(?:玩笑|骗你|说错|撤回)(?:的|了|吧|啊|。|！| )*',text))
    if not undo and not STOP.search(text):return
    if undo:
        db.execute('DELETE FROM memory_queue WHERE source=?',(key-1,))
        db.execute('DELETE FROM rolling_memory WHERE source=?',(key-1,))
        db.execute("DELETE FROM notes WHERE origin='自动' AND id IN (SELECT note FROM memory_links WHERE source=?)",(key-1,))
    for i,body,source in db.execute("""SELECT id,body,turn_id FROM notes WHERE
            origin='自动' AND turn_id<? ORDER BY turn_id DESC""",(key,)).fetchall():
        if (undo and source==key-1) or rejects(body,text):
            db.execute('DELETE FROM notes WHERE id=?',(i,))
    for field,value,source in db.execute("""SELECT s.field,s.value,s.turn_id FROM sources s
        JOIN automatic_fields a ON a.field=s.field WHERE s.turn_id<?""",(key,)).fetchall():
        if (undo and source==key-1) or (value in text and re.search('忘掉|不喜欢|不再喜欢|说错',text)):
            db.execute('DELETE FROM sources WHERE field=?',(field,))
            db.execute('DELETE FROM facts WHERE field=?',(field,))



def rolling(db,q,index):
    # No scan of raw chat history. The small working set expires after three days.
    from luna_memory import terms
    from semantic import needs_memory
    if not needs_memory(q):return []
    rows=db.execute('''SELECT id,body,day,vector FROM rolling_memory
        WHERE expires>date('now','localtime') ORDER BY source DESC LIMIT 32''').fetchall()
    if not rows:return []
    words=terms(q)
    v=index.np.frombuffer(index.encode('query: '+q),dtype='f') if index else None
    hits=[]
    for key,body,day,vector in rows:
        if PRIVATE.search(body) or rejects(body,q) or not supports(q,body):continue
        overlap=len(words & terms(body))
        score=0
        if vector and index and len(vector)==v.nbytes:
            score=float(v@index.np.frombuffer(vector,dtype='f'))
        if not overlap and score<.89:continue
        hits.append((score+.01*min(overlap,3),-key,'メモ：'+day+' 近期摘要：'+body))
    return [(i,s) for _,i,s in sorted(hits,reverse=True)[:2]]
