"""Qt-compatible local speech server. A URL is available before the WAV is ready."""
# Keep numerical library pools local to the dedicated GPU speech process.
import os
os.environ.update(OPENBLAS_NUM_THREADS='1', OMP_NUM_THREADS='4', MKL_NUM_THREADS='4')
from pathlib import Path
import sys, time, uuid, threading, functools, logging
from concurrent.futures import ThreadPoolExecutor, TimeoutError
from collections import OrderedDict
import soundfile as sf
import uvicorn
from fastapi import FastAPI, Query, HTTPException
from fastapi.responses import FileResponse
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'origin'))
from gsv import api,service
args=api.parse_args()
app=FastAPI(title='Luna Fast Voice')
pool=ThreadPoolExecutor(1)
pending=OrderedDict()
guard=threading.Lock()
directory=Path(args.out_dir)/'fast'
directory.mkdir(parents=True,exist_ok=True)
svc=service.TTSService(args.device,not args.full_precision,args.hubert_path,args.bert_path,args.gpt_path,args.sovits_path,lazy_bert=True)
# Single immutable voice per service process. Replace entries if the reference file changes.
def memo(fn, key):
    saved=None
    def call(*a,**kw):
        nonlocal saved
        k=key(*a,**kw)
        if saved is None or saved[0]!=k:
            saved=(k,fn(*a,**kw))
        return saved[1]
    return call

def ref_key(p):
    f=Path(p)
    s=f.stat()
    return (str(f.resolve()),s.st_mtime_ns,s.st_size)
# Only cache misses execute this function. The single worker owns the encoder.
_encode_reference=svc._encode_prompt_semantics
def encode_reference(path):
    if svc.ssl is None:
        svc.ssl=service.load_ssl(args.hubert_path,svc.device,svc.is_half)
    try:
        return _encode_reference(path)
    finally:
        svc.ssl=None

svc._encode_prompt_semantics=memo(encode_reference,ref_key)

def finish_warmup():
    # One-time cleanup only. Keep the graph and live inference buffers intact.
    import gc
    gc.collect()
    if str(args.device).startswith('cuda'):
        service.torch.cuda.empty_cache()

service.get_spepc=memo(service.get_spepc,lambda h,p,*a:(id(h),ref_key(p),a))
if svc.sv is not None:
    svc.sv.compute_embedding3=memo(svc.sv.compute_embedding3,lambda wav:(ref_key(args.ref_wav),wav.data_ptr()))
phones=svc.textfe.get_phones_and_bert
ref_text=svc._ensure_sentence_final_punc(args.ref_text.strip(),args.ref_lang)
ref_phones=functools.lru_cache(maxsize=1)(phones)
def frontend(text,lang,version,final=False):
    if text==ref_text and lang==args.ref_lang and not final:
        return ref_phones(text,lang,version)
    return phones(text,lang,version,final)
svc.textfe.get_phones_and_bert=frontend

decoder=svc.gpt.t2s_model.model
if str(args.device).startswith('cuda'):
    try:
        import voice_graph
        voice_graph.install(decoder)
    except Exception:
        logging.exception('Voice accelerator unavailable')

def sustained_tone(wav,sr):
    """Reject long, nearly stationary voiced spectra, ignoring pauses."""
    import numpy as np
    width=int(sr)//10
    audio=np.asarray(wav,dtype=float).reshape(-1)
    count=len(audio)//width
    if count<20:return False
    frames=audio[:count*width].reshape(count,width)
    power=np.mean(frames**2,axis=1)
    spectra=np.abs(np.fft.rfft(frames*np.hanning(width)))
    spectra/=np.maximum(np.linalg.norm(spectra,axis=1,keepdims=True),1e-12)
    similar=(spectra[1:]*spectra[:-1]).sum(axis=1)
    stable=(similar>.9)&(power[1:]>max(1e-7,power.max()*.001))
    return bool(np.max(np.convolve(stable,np.ones(19),mode='valid'))>=16)


def render(text,lang,name=None):
    start=time.perf_counter()
    for attempt in range(2):
        sr,wav=svc.synth(args.ref_wav,args.ref_text,args.ref_lang,text,lang,
            top_k=15,top_p=.6,temperature=.6,speed=1.,sample_steps=32)
        if not sustained_tone(wav,sr):break
        logging.warning('Stationary tone detected during synthesis (attempt %d)',attempt+1)
    else:
        raise RuntimeError('Repeated stationary tone in voice output')
    if name:
        path=directory/name
        sf.write(path,wav,sr)
        print('TTS seconds',round(time.perf_counter()-start,3),'audio',round(len(wav)/sr,2),flush=True)
        return path

@app.get('/health')
def health():
    accel=getattr(decoder,'accelerator',None)
    return dict(ok=True,cache_hits=ref_phones.cache_info().hits,graph=bool(accel and accel.enabled and accel.graph is not None))

@app.get('/speak')
def speak(text:str=Query(min_length=1,max_length=1024),text_lang:str='ja'):
    if text_lang!='ja':raise HTTPException(400,'Japanese only')
    name=uuid.uuid4().hex+'.wav'
    with guard:
        if sum(not f.done() for f in pending.values())>=4:raise HTTPException(429,'Busy')
        pending[name]=pool.submit(render,text,text_lang,name)
        while len(pending)>32:
            old,f=pending.popitem(last=False)
            try:(directory/old).unlink(missing_ok=True)
            except OSError:pass
    return dict(ok=True,url='/audio/'+name,sample_rate=32000,text_lang=text_lang)

@app.api_route('/audio/{name}',methods=['GET','HEAD'])
def audio(name:str):
    with guard:f=pending.get(name)
    if not f:raise HTTPException(404)
    try:path=f.result(timeout=100)
    except TimeoutError:raise HTTPException(504)
    except Exception:
        logging.exception('Speech failed')
        raise HTTPException(500,'Speech failed')
    return FileResponse(path,media_type='audio/wav')

if __name__=='__main__':
    pool.submit(render,'おはよう。','ja').result()
    pool.submit(finish_warmup).result()
    uvicorn.run(app,host='127.0.0.1',port=args.port,access_log=False)
