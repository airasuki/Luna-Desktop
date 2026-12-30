@echo off
setlocal
cd /d "%~dp0"
if not exist "Luna.cmd" goto missing
if exist "app\Scripts\python.exe" goto ready
:missing
 echo Luna Desktop - update only. No installation found here.
 echo Already installed? Put this file next to your existing Luna.cmd.
 echo First install? Download Luna-Windows.zip, extract it, then run Luna.cmd:
 echo https://github.com/airasuki/Luna-Desktop/releases/latest/download/Luna-Windows.zip
 pause
 exit /b 1
:ready
"app\Scripts\python.exe" -I -B -X utf8 -c "import sys,pathlib;exec(pathlib.Path(sys.argv[1]).read_text('utf-8-sig').split('#PY'+'THON#',1)[1])" "%~f0"
set "rc=%errorlevel%"
pause
exit /b %rc%
#PYTHON#
import socket, hashlib, io, json, os, shutil, tempfile, urllib.request, zipfile, msvcrt
from pathlib import Path
root=Path.cwd()
home=root/'.luna-updates'
exe='client/build/luna_diary.exe'
media='client/build/LunaMedia.exe'
voice={'fast/fast_voice.py','origin/gsv/service.py'}
extra=['fast/life.py', 'fast/familiar_v13.txt', 'fast/recency.py', 'fast/diary14.py', '使用说明.txt']
files={exe,media,*extra,*voice,*('fast/'+n+'.py' for n in 'cloud_chat luna_memory recall_index journal episodes affection semantic'.split()),
       *('fast/personas_v11/'+n+'.txt' for n in '普通 疏远 熟悉 亲近 爱慕 已交往-主仆 已交往-恋人'.split())}
def target(n):
    if n==exe and (root/'.installed-350').exists() and not any((root/n).exists() for n in ['.installed-360','.installed-370','.installed-380','.installed-390','.installed-400','.installed-410','.installed-420','.installed-430']):
        return root/'client/build/luna_memory35.exe'
    return root/n

repo='airasuki/Luna-Desktop'
limit=64*1024*1024

def fetch(url):
    req=urllib.request.Request(url,headers={'User-Agent':'Luna-Desktop-Updater'})
    with urllib.request.urlopen(req,timeout=60) as response:
        data=response.read(limit+1)
        if len(data)>limit: raise ValueError('更新文件超出限制')
        return data

def download():
    url='https://github.com/'+repo+'/releases/latest/download/'
    checks=fetch(url+'SHA256SUMS.txt').decode('utf-8-sig').splitlines()
    expected=next((row.split()[0] for row in checks if row.split()[1:]==['Luna-Patch.zip']),None)
    if not expected:raise ValueError('最新正式版没有兼容的补丁')
    print('正在下载最新补丁…')
    data=fetch(url+'Luna-Patch.zip')
    if hashlib.sha256(data).hexdigest()!=expected.lower():raise ValueError('更新包校验未通过')
    return data

def unpack(data):
    with zipfile.ZipFile(io.BytesIO(data)) as archive:
        if set(archive.namelist())!=files or len(archive.namelist())!=len(files) or sum(i.file_size for i in archive.infolist())>limit:
            raise ValueError('更新包不兼容，请重新下载最新版 Luna-Update.cmd')
        return {n:archive.read(n) for n in files}

def write(path,data):
    path.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent,delete=False) as f:
        f.write(data)
    tmp=Path(f.name)
    try:
        import time
        for i in range(6):
            try:
                os.replace(tmp,path)
                break
            except PermissionError:
                if i==5:raise
                time.sleep(0.6)
    finally: tmp.unlink(missing_ok=True)

def restore(folder):
    for n in sorted(files):
        if n in voice and not (folder/'includes-voice').is_file():continue
        if n==media and not (folder/'includes-media').is_file():continue
        if n in extra and not (folder/'includes-42').exists():continue
        old=folder/n
        if old.exists(): write(target(n),old.read_bytes())
        else: target(n).unlink(missing_ok=True)

def apply(data):
    payload=unpack(data)
    if all(target(n).is_file() and target(n).read_bytes()==v for n,v in payload.items()):
        print('已经是最新版本。')
        return
    backup=Path(tempfile.mkdtemp(dir=home,prefix='backup-'))
    for n in files:
        if target(n).exists():
            (backup/n).parent.mkdir(parents=True,exist_ok=True)
            shutil.copy2(target(n),backup/n)
    (backup/'includes-voice').touch()
    (backup/'includes-media').touch()
    (backup/'includes-42').touch()
    (backup/'ready').touch()
    pending=home/'pending'
    write(pending,backup.name.encode())
    try:
        for n in sorted(files): write(target(n),payload[n])
        if any(target(n).read_bytes()!=v for n,v in payload.items()):
            raise ValueError('写入校验未通过')
        os.replace(pending,home/'previous')
    except Exception:
        restore(backup)
        pending.unlink()
        raise
    print('更新完成。请双击 Luna.cmd 启动。')

def rollback(pointer):
    name=pointer.read_text()
    folder=home/name
    if not name.startswith('backup-') or folder.resolve().parent!=home or not (folder/'ready').is_file():
        raise ValueError('找不到完整备份')
    restore(folder)
    pointer.unlink()
    print('已恢复更新前的程序文件。')

def main():
    if not (root/'Luna.cmd').is_file() or not target(exe).is_file() or not any(target(n).exists() for n in ['.installed-350','.installed-360','.installed-370','.installed-380','.installed-390','.installed-400','.installed-410','.installed-420','.installed-430']):
        raise ValueError('请放到已安装的 3.5、3.6、3.7、3.8、3.9、4.0、4.1、4.2 或 4.3 版 Luna.cmd 旁边。')
    for path in [home,*[target(n) for n in files]]:
        if path.resolve()!=path: raise ValueError('安装路径包含链接，停止更新')
    home.mkdir(exist_ok=True)
    with (home/'lock').open('a+b') as lock:
        lock.seek(0)
        msvcrt.locking(lock.fileno(),msvcrt.LK_NBLCK,1)
        print('露娜 4.3 更新工具 · 请先退出露娜及启动器。')
        for port in (8000,9880):
            with socket.socket() as sock:
                sock.settimeout(0.5)
                if sock.connect_ex(('127.0.0.1',port))==0:
                    raise ValueError('后台服务仍在运行。请退出露娜，双击 Stop-Services.cmd 后重试。')
        pending=home/'pending'
        if pending.exists():
            if input('上次更新中断，按回车恢复，输入其他内容取消。')=='': rollback(pending)
            return
        choice=input('按回车更新到最新正式版，输入 2 回退，输入其他内容退出。').strip()
        if choice not in ('','2'):return
        with target(exe).open('r+b'):pass
        if choice=='2':
            if (home/'previous').exists(): rollback(home/'previous')
            else: print('没有可回退的版本。')
        else:apply(download())

if __name__=='__main__':
    try:main()
    except Exception as e:
        print('操作未完成，请确认露娜已退出并检查网络和文件权限。',e)
        sys.exit(1)
