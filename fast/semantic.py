"""CPU-only note retrieval. The embedding cache follows SQLite note transactions."""
import sys,re,sqlite3,logging
from pathlib import Path
from contextlib import closing
ROOT=Path(__file__).resolve().parents[1]
sys.path.append(str(ROOT/'semantic-deps'))

OTHER=r'朋友的|我朋友|我的朋友|同事|我[爸妈哥姐弟妹]|[他她]的|露娜的|^露娜喜欢|あなたの|友達の|ルナの|姉の|彼女の'
STALE=r'取消|作废|失效|不再有效|已过期|改期|取り消|キャンセル|中止|期限切れ|(?:以前|曾经|过去)(?:说|很|最)?喜欢|昔は.*好き'
GROUPS=[r'考试|入学|录取|考上|考研|受験|合格|試験',r'电影|影院|映画|シネマ',
        r'面试|应聘|就职|面接|就職',r'猫|ねこ|ネコ',r'旅行|旅游|出游|旅先|旅に',
        r'毕业论文|論文|通宵|徹夜',r'礼服|衣服|ドレス|洋服|洋装',r'初次|初めて会|出会|第一次见|相遇',
        r'约定|约好|約束|安排|予定',r'生日|誕生日',r'咖啡|コーヒー',r'图书馆|図書館',
        r'毕业|卒業',r'宠物|ペット',r'搬家|搬到|引っ越',r'演唱会|ライブ|コンサート',
        r'喜欢喝|爱喝|饮料|好きな飲み物|好みの飲み物']
def groups(s):
    return {i for i,p in enumerate(GROUPS) if re.search(p,s)}

class Index:
    def __init__(self):
        import onnxruntime as ort,numpy as np,sqlite_vec
        from tokenizers import Tokenizer
        self.vec=sqlite_vec
        self.np=np
        folder=ROOT/'models/e5-small'
        self.tok=Tokenizer.from_file(str(folder/'tokenizer.json'))
        self.tok.enable_truncation(max_length=160)
        opts=ort.SessionOptions()
        opts.intra_op_num_threads=2
        opts.add_session_config_entry('session.intra_op.allow_spinning','0')
        self.s=ort.InferenceSession(str(folder/'model_quantized.onnx'),opts,providers=['CPUExecutionProvider'])
        self.inputs=[i.name for i in self.s.get_inputs()]
        self.encode('query: こんにちは')

    def encode(self,text):
        np=self.np
        ids=np.array([self.tok.encode(text).ids],dtype=np.int64)
        feed={'input_ids':ids,'attention_mask':np.ones_like(ids),'token_type_ids':ids*0}
        v=self.s.run(None,{k:feed[k] for k in self.inputs})[0][0].mean(0)
        return (v/np.linalg.norm(v)).astype('f').tobytes()

    def sync(self,db,limit=32):
        missing=db.execute('SELECT id,body FROM notes WHERE id NOT IN (SELECT note FROM e5_cache) LIMIT ?', (limit,)).fetchall()
        for key,body in missing:
            db.execute('INSERT OR IGNORE INTO e5_cache VALUES(?,?)',(key,self.encode('passage: '+body)))
        return len(missing)

    def search(self,db,text,ja,lex):
        if re.search(OTHER+'|你的|你自己|你喜欢|君の',text):return []
        if not db.execute('SELECT 1 FROM e5_cache LIMIT 1').fetchone():return lex
        db.enable_load_extension(True)
        try:self.vec.load(db)
        finally:db.enable_load_extension(False)
        query=self.encode('query: '+text)
        candidates=db.execute("""SELECT note,1-vec_distance_cosine(vector,?) AS score
                       FROM e5_cache ORDER BY score DESC LIMIT 20""",(query,)).fetchall()
        scores=dict(candidates)
        # Cross-language scores run lower. A substantial lead over unrelated
        # alternatives is stronger evidence than an absolute cutoff alone.
        japanese=bool(re.search('[ぁ-んァ-ヶ]',text))
        distinct=None
        if len(candidates)>=3:
            (first,best),(_,runner)=candidates[:2]
            if best-runner>=.045 and best>=(.76 if japanese else .85):
                distinct=first
        keys={n for n,_ in lex}
        selected=[]
        tags=groups(text+' '+ja)
        for k in keys | scores.keys():
            body,jp,origin=db.execute('SELECT body,ja,origin FROM notes WHERE id=?',(k,)).fetchone()
            if re.search(OTHER+'|'+STALE,body):continue
            similarity=scores.get(k,0)
            common=tags & groups(body+' '+jp)
            if k not in keys and not common and k!=distinct and similarity<.89:continue
            if tags and not common and k not in keys:continue
            if not common and k not in keys and not re.search('我|记得|以前|前に|私|覚え|[？?]',text):continue
            if not common and k in keys and tags and similarity<.85:continue
            score=similarity+.09*(k in keys)+.12*len(common)+.02*(origin!='自动')
            selected.append((score,k,'メモ：'+jp))
        selected.sort(reverse=True)
        # A borderline semantic match alone is insufficient for a second memory.
        return [(k,n) for score,k,n in selected[:4] if score>=selected[0][0]-.065]

def start(db_path):
    try:
        index=Index()
        with closing(sqlite3.connect(db_path)) as db,db:
            while index.sync(db,256):pass
        return index
    except Exception:
        logging.exception('Semantic search unavailable, using keyword matching')
        return None
