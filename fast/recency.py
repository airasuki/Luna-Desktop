import json,re
from datetime import datetime
from contextlib import closing
import episodes

def restore(mem,session,window,enabled,now=None):
    if mem.session is not None:return
    mem.session=session
    if not enabled or not window:return
    now=now or datetime.now()
    with closing(mem.connect()) as db:
        rows=db.execute('SELECT created,original,emotion,reply,subtitle,session FROM turns WHERE id>coalesce((SELECT max(last) FROM restart_boundary),0) ORDER BY id DESC LIMIT ?', (window,)).fetchall()
    limit=window
    for stamp,q,m,j,z,s in rows:
        hours=(now-datetime.fromisoformat(stamp)).total_seconds()/3600
        if hours<0 or hours>72 or s!=rows[0][-1] or episodes.PRIVATE.search(q):break
        limit=min(limit,1 if hours>24 else 3 if hours>6 else 6 if hours>.5 else window)
        if len(mem.recent)>=limit:break
        if hours>24:
            q='【旧话题片段，非当前请求 '+stamp+'】'+q[:90]
            j=z='…'
        elif hours>.5:q='【旧对话 '+stamp+'】'+q
        mem.recent.appendleft((q,m,json.dumps(dict(emotion=m[3:-1].replace('embarrassed','shy'),japanese=j,chinese=z),ensure_ascii=False)))

def query(q,recent):
    if recent and len(q)<18 and re.search('那件|那个|那时|再说说|还有呢|后来呢|上次呢|那之前',q):
        q+=' '+recent[-1][0][-100:]
    return q

def fit(rows,q,depth,count):
    explicit=bool(re.search('以前|之前|记得|上次|曾经|平时|通常|过去|说过|回忆',q))
    if episodes.PRIVATE.search(q) or episodes.STOP.search(q) or episodes.OTHER.search(q):return ''
    cap=min([0,2,5,8][depth],8 if explicit and len(q)>28 else 5 if explicit else 2)
    keys=lambda s:set(re.findall(r'(?=([\u4e00-\u9fff]{2}))',s))-set('之前 以前 记得 还记 什么 你说 我的 我想 这个 那个 今天 现在 让我 你的 我们 时候 怎么 说过 露娜 大人 一下 天晚 主人 觉得 你觉 的时 我一 一个 给我 是我 刚才 说的 个项 我会 会把 我要 想要 说了 晚上 那么 的事 的话 我主 我说 我是 记不 不记 我在 在做 这样 事情 当时 我觉 一会 会儿 你是 对我 对你 我自 自己 这句 娜大 做了'.split())
    if re.search('接着上句|刚才说的|以后.{0,12}先别',q):return ''
    out=[];seen=set()
    for i,s in rows:
        k=keys(s)
        common=keys(q)&k
        if s.startswith('メモ：') and not (len(common)>=(1 if explicit else 2) or episodes.tags(q)&episodes.tags(s)):continue
        if episodes.rejects(s,q) or any(len(k&a)>.75*max(1,min(len(k),len(a))) for a in seen):continue
        if count(''.join(out)+s)>[0,180,520,850][depth]:continue
        out.append('\n・'+s);seen.add(frozenset(k))
        if len(out)>=cap:break
    return ''.join(out)

