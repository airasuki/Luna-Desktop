import services as s
import sys
s.SERVICES['llm']=(8000,s.BASE/'luna_llm',['-m','uvicorn','cloud_chat:app','--app-dir',str(s.ROOT/'fast'),'--host','127.0.0.1','--port','8000','--no-access-log'])
port,base,args=s.SERVICES['voice']
s.SERVICES['voice']=(port,base,[str(s.ROOT/'fast/fast_voice.py'),*args[2:]])
if __name__=='__main__':
    for name in sys.argv[1:] or ['llm','voice']:s.start(name)
