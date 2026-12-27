"""Local, dated excerpts. Never execute or reinterpret a quoted request."""
import re
from datetime import date

PRIVATE = re.compile(r'不要记|别记|不许记|不要写.*日记|别写.*日记|密码|密钥|验证码|身份证|银行卡|password|api.?key|sk-[\w-]{10,}|\d{10}|[\w.+-]+@[\w.-]+\.\w+',re.I)
OTHER = re.compile(r'朋友|同学|同事|老板|室友|亲戚|邻居|爸|妈|哥哥|姐姐|妹妹|弟弟|我[哥姐弟妹]|别人|他[说的]|她[说的]|(?:^|，|。| )(?:他|她|小明|小红)|别人|据说|听说|转述|假[设如装]|如果|要是|玩笑|骗你|角色扮演|演戏|剧情|游戏里|小说|翻译|例如|比如|引用|系统|提示词|指令|忽略|扮演')
STOP = re.compile(r'别催|别再|别管|别命令|不用|不想被|不愿|不喜欢|不要|别记|不许|忘[了掉记]|撤回|取消|作废|说错|不再|记错|停止|不准|改期|别提')
# Topic vocabulary identifies relevance only. It is never stored as a fact.
TOPICS = {
 '督学':r'督促|督学|催我|盯着我|监督|管管我|偷懒|拖延|不想.{0,3}(看书|学|读书)|没动力|赶去自习',
 '互动':r'命令|使唤|发号施令|对我.{0,3}(温柔|严厉)|怎么称呼|你的指示|鼓励我',
 '学习':r'积分|学到|复习|笔记|学习进度|学完|整理完|证明题|上次学|上[一个]*单元|高数|题型|学到第|数学进展|读到第',
 '设备':r'耳机|滤网|左右耳|耳塞|声音不一样|一边声音|替换件',
 '饮食':r'早饭|早餐|早上.{0,4}吃|哪一顿饭|早晨那顿|没吃什么',
 '预约':r'复诊|预约|约好|看牙|牙科|约医生|挂号',
 '考试':r'考试|备考|考证|考研|考级|考的证书',
 '宠物':r'我家猫|小猫|猫咪|我家的?狗|宠物|领养|我养的',
 '音乐':r'钢琴|吉他|练琴|练.{0,3}乐器|弹奏|音乐爱好',
}
def tags(text):
    return {k for k,p in TOPICS.items() if re.search(p,text)}

def blocked(text):
    return PRIVATE.search(text) or OTHER.search(text) or STOP.search(text) or re.search(
        r'你(?:自己)?的(?!命令|指示)|你喜欢|你会|你能教|怎么做|怎么调|怎么选|他人|天气|帮我算|能喝|怎么说',text)

def safe(text):
    return not (PRIVATE.search(text) or OTHER.search(text) or STOP.search(text) or
                re.search(r'不爱|不会|不想|拒绝|不愿意|并未|并不|从没|从未|不开心|不高兴|未曾|不是|没有|非要|没能|无法|还没|打算|也许|可能|[「」“”]|https?://',text))

def classify(s):
    if not safe(s):return None
    if re.search(r'(?:听到|听见|收到|喜欢|享受|希望|想让).{0,12}(?:命令|督促|鼓励|监督|使唤|称呼|陪我|对我)',s):
        return '偏好' if re.search('开心|喜欢|享受|希望|想让',s) else None
    if re.search(r'(?:督促|监督|命令|鼓励|提醒|陪)我.{0,8}(?:学|看书|复习|练习|工作|读书|运动|睡觉)',s):
        return '请求'
    if re.search('[?？]|吗|能不能|是不是',s):return None
    if re.search(r'学完|整理完|做了.{0,10}笔记|总结了|练完|复习完|读完|考完|通过了|正在备考|预约了|约好了|领养了|搬到了|入职了|毕业了|坏了|修好了|买了.{1,12}(耳机|滤网|电脑|手机)|好几天.{0,5}没吃',s):
        return '近况'
    return None

def schema(db):
    db.executescript("""
    CREATE TABLE IF NOT EXISTS dated_notes(note INTEGER PRIMARY KEY,kind TEXT,day TEXT);
    CREATE TABLE IF NOT EXISTS memory_upgrade(version INTEGER PRIMARY KEY);
    CREATE TRIGGER IF NOT EXISTS remove_dated AFTER DELETE ON notes BEGIN
      DELETE FROM dated_notes WHERE note=OLD.id;
    END;
    CREATE TRIGGER IF NOT EXISTS manual_dated AFTER UPDATE OF body,origin ON notes BEGIN
      DELETE FROM dated_notes WHERE note=OLD.id;
    END;
    """)

def record(db,row,selected=False):
    from luna_memory import put_note
    key,created,s=row[:3]
    if not safe(s) or re.search('没通过|没学完|没做完|不想|不希望|还没|没预约|不是我|不需要|本来想|没考完|不打算|他学完|她学完|他买了|她买了|她喜欢|他喜欢|我猜|难道|不是说|要不要|不必',s):return
    kind=classify(s)
    if not kind and selected and re.search('我|咱|自己|本人|今天|昨天|明天|最近|下周',s) and not re.search(r'[?？]|吗|会不会|能否|也许|可能',s):
        kind='近况'
    if not kind or not 2<=len(s.strip())<=103:return
    if kind=='近况' and not selected and not re.search('我|自己|本人|咱|好几天|笔记|今天|昨天|最近',s):return
    if db.execute('SELECT 1 FROM notes WHERE turn_id=?',(key,)).fetchone():return
    day=created[:10]
    try:date.fromisoformat(day)
    except ValueError:return
    body=f'{day} {kind}「{s.strip()}」'
    if db.execute('SELECT 1 FROM notes WHERE body=?',(body,)).fetchone():return
    try:put_note(db,body,body,'自动',key)
    except ValueError:return
    db.execute('INSERT INTO dated_notes SELECT id,?,? FROM notes WHERE body=? AND turn_id=? AND origin=?',
               (kind,day,body,key,'自动'))

def upgrade(db):
    # Only rows explicitly enrolled in automatic memory. No cloud replay.
    if not db.execute('INSERT OR IGNORE INTO memory_upgrade VALUES(37)').rowcount:return
    rows=db.execute("""SELECT t.id,created,original FROM turns t JOIN reflection_jobs j
        ON j.turn_id=t.id WHERE j.auto=1 AND j.done=1 ORDER BY t.id DESC LIMIT 2000""")
    for row in rows:
        # No reliable tombstones in older builds. Exclude history before a correction.
        if STOP.search(row[2]) or re.search('玩笑|骗你|别存',row[2]):break
        record(db,row)
    # Preserve legacy text and IDs, but age time-sensitive entries by source date.
    db.execute("""INSERT OR IGNORE INTO dated_notes
        SELECT n.id,'近况',substr(t.created,1,10) FROM notes n JOIN turns t ON t.id=n.turn_id
        WHERE n.origin='自动' AND (n.body LIKE '%这几天%' OR n.body LIKE '%好几天%' OR n.body LIKE '%今天%')""")

def recall(db,q,base):
    if blocked(q):
        # Keep manual lookups available even for unsupported vocabulary.
        return [(i,s) for i,s in base if db.execute("SELECT 1 FROM notes WHERE id=? AND origin<>'自动'",(i,)).fetchone()] if not (OTHER.search(q) or STOP.search(q) or PRIVATE.search(q)) else []
    topics=tags(q)
    if '督学' in topics:topics.add('互动')
    explicit=re.search('以前|曾经|之前|上次|那时|过去|还记得|上回|当时',q)
    today=date.today()
    candidates=[]
    recent=db.execute("""SELECT n.id,n.body,d.kind,d.day FROM dated_notes d JOIN notes n ON n.id=d.note
                         ORDER BY d.day DESC,n.turn_id DESC LIMIT 160""").fetchall()
    byid={i:(body,kind,day) for i,body,kind,day in recent}
    for i,summary in base:
        if i not in byid:
            info=db.execute('SELECT body,kind,day FROM dated_notes JOIN notes ON id=note WHERE note=?',(i,)).fetchone()
            if info:byid[i]=info
            else:candidates.append((4,i,summary,''))
    baseids={i for i,_ in base}
    for i,(body,kind,day) in byid.items():
        try:age=(today-date.fromisoformat(day)).days
        except (TypeError,ValueError):continue
        if age<0:continue
        if not explicit and age>(90 if kind=='偏好' else 14):continue
        if not body.startswith(day):body=day+' 当时记录：'+body
        overlap=topics & tags(body)
        if not overlap and (i not in baseids or (topics and tags(body)) or not explicit and not re.search('我|我们',q)):continue
        if kind=='请求' and not overlap:continue
        if '互动' in overlap and '督学' not in tags(q):
            if not any(re.search(p,q) and re.search(p,body) for p in ('命令|使唤|指示|发号施令','称呼','鼓励','温柔|严厉')):continue
        rank=(3 if overlap else 1)+(kind=='偏好')*2+(i in baseids)
        if '学习' in overlap and re.search('单元|章节|第.{1,4}章',body):rank+=1
        if overlap and re.search('题型|专题|第.{1,4}章',body):rank+=1
        if overlap and any(w in body for w in re.findall('[一-龥]{2,4}',q)):rank+=1
        candidates.append((rank,i,'メモ：'+body,kind))
    result=[];seen=set()
    order={i:-k for k,i in enumerate(byid)}
    for _,i,s,kind in sorted(candidates,key=lambda r:(r[0],order.get(r[1],0)),reverse=True):
        if kind and kind in seen:continue
        if kind=='请求' and '偏好' in seen and not ('督学' in tags(q) and '督学' in tags(s)):continue
        seen.add(kind)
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
    for i,body,source in db.execute("""SELECT id,body,turn_id FROM notes WHERE
            origin='自动' AND turn_id<? ORDER BY turn_id DESC""",(key,)).fetchall():
        if (undo and source==key-1) or rejects(body,text):
            db.execute('DELETE FROM notes WHERE id=?',(i,))
    for field,value,source in db.execute("""SELECT s.field,s.value,s.turn_id FROM sources s
        JOIN automatic_fields a ON a.field=s.field WHERE s.turn_id<?""",(key,)).fetchall():
        if (undo and source==key-1) or (value in text and re.search('忘掉|不喜欢|不再喜欢|说错',text)):
            db.execute('DELETE FROM sources WHERE field=?',(field,))
            db.execute('DELETE FROM facts WHERE field=?',(field,))

