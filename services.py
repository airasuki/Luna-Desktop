from pathlib import Path
import sys,os,json,subprocess,time,urllib.request,urllib.parse
ROOT=Path(__file__).resolve().parent
BASE=ROOT/'origin'
PY=ROOT/'app/Scripts/python.exe'
REF='ただまあ――正直に言ってしまえば、私の身の回りの世話を最低限できそうな人なら誰でも良かったんだ'
WAV='gsv/extracted_ogg/v_lun0022.ogg'
SERVICES={
 'voice': (9880,BASE,['-m','gsv.api','-s','gsv/weights/xxx_sovits_e24_s456.pth',
 '-g','gsv/weights/xxx-gpt-e50.ckpt','-hb','gsv/pretrained_models/chinese-hubert-base',
 '-b','gsv/pretrained_models/chinese-roberta-wwm-ext-large','-d','cuda:0','--text_lang','ja',
 '-dr',WAV,'-dt',REF,'-dl','ja','--ref_wav',WAV,'--ref_text',REF,'--ref_lang','ja',
 '--out_dir',str(ROOT/'out_repl'),'--basename','luna','--host','127.0.0.1']),
 'llm':(8000,BASE/'luna_llm',['-m','uvicorn','api:app','--host','127.0.0.1','--port','8000','--no-access-log'])}
opener=urllib.request.build_opener(urllib.request.ProxyHandler({}))
def request(port,path,data=None,timeout=180,raw=False):
    req=urllib.request.Request(f'http://127.0.0.1:{port}'+path,
       data=json.dumps(data).encode() if data is not None else None,
       headers={'Content-Type':'application/json'})
    with opener.open(req,timeout=timeout) as r:
        return r.read() if raw else json.load(r)
def ready(name):
    port=SERVICES[name][0]
    try: return ('/speak' if name=='voice' else '/chat') in request(port,'/openapi.json',timeout=1)['paths']
    except Exception:return False
def start(name):
    if ready(name):
        print(name,'already listening',flush=True)
        return
    port,cwd,cmd=SERVICES[name]
    start=time.monotonic()
    log=ROOT/'logs'/f'{name}-server.log'
    with log.open('wb') as f:
        proc=subprocess.Popen([str(PY),'-u',*cmd],cwd=cwd,stdout=f,stderr=f,stdin=subprocess.DEVNULL,creationflags=subprocess.CREATE_NO_WINDOW)
    (ROOT/'logs'/f'{name}.pid').write_text(str(proc.pid))
    while time.monotonic()-start<420:
        if proc.poll() is not None:raise RuntimeError(f'{name} exit {proc.returncode}, see {log}')
        if ready(name):
            print(name,'ready',round(time.monotonic()-start,2),'s',flush=True)
            return
        time.sleep(.5)
    raise TimeoutError(log)
if __name__=='__main__':
    for name in sys.argv[1:] or ['llm','voice']:start(name)
