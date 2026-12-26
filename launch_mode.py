"""Single launcher for either installation, without mixing service versions."""
import sys,msvcrt,socket
import services as s
fast=sys.argv[1]=='fast'
if fast:import fast_services
with (s.ROOT/'logs/start.lock').open('a+b') as f:
    f.seek(0)
    try:msvcrt.locking(f.fileno(),msvcrt.LK_NBLCK,1)
    except OSError:sys.exit('Another Luna startup is in progress.')
    for name,(port,_,_) in s.SERVICES.items():
        with socket.socket() as sock:
            sock.settimeout(.5)
            if sock.connect_ex(('127.0.0.1',port))!=0:continue
        if not s.ready(name):sys.exit(f'Port {port} is busy. Check the local service.')
        title=s.request(port,'/openapi.json',timeout=2)['info']['title']
        if (fast and name=='llm' and title!='Luna Fast Cloud 3.5') or fast!=title.startswith('Luna Fast'):
            sys.exit('Close Luna and run Stop-Services.cmd before changing versions.')
    for name in ('llm','voice'):s.start(name)
