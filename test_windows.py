"""Test only a freshly launched FT Compress window on a disposable Windows runner.
By default leaves Explorer registrations alone. CI can test install and removal. Run with the path to the desktop executable.
"""
import ctypes as ct, os, subprocess, sys, tempfile, time
from pathlib import Path
from ctypes import wintypes as w
u=ct.WinDLL("user32",use_last_error=True)
def proc(name,result,*args):
    f=getattr(u,name)
    f.argtypes=args
    f.restype=result
    return f
send=proc("SendMessageW",ct.c_ssize_t,w.HWND,w.UINT,w.WPARAM,w.LPARAM)
post=proc("PostMessageW",w.BOOL,w.HWND,w.UINT,w.WPARAM,w.LPARAM)
owner=proc("GetWindowThreadProcessId",w.DWORD,w.HWND,ct.POINTER(w.DWORD))
find=proc("FindWindowExW",w.HWND,w.HWND,w.HWND,w.LPCWSTR,w.LPCWSTR)
child=proc("GetDlgItem",w.HWND,w.HWND,ct.c_int)
visible=proc("IsWindowVisible",w.BOOL,w.HWND)
enabled=proc("IsWindowEnabled",w.BOOL,w.HWND)
move=proc("MoveWindow",w.BOOL,w.HWND,ct.c_int,ct.c_int,ct.c_int,ct.c_int,w.BOOL)
def wait(check,desc,timeout=30):
    deadline=time.monotonic()+timeout
    while time.monotonic()<deadline:
        if app.poll() is not None:raise RuntimeError(f"{desc} process exited {app.returncode}")
        v=check()
        if v:return v
        time.sleep(.1)
    raise TimeoutError(desc)
def window():
    x=None
    while True:
        x=find(None,x,"FTLab",None)
        if not x:return None
        pid=w.DWORD()
        owner(x,ct.byref(pid))
        if pid.value==app.pid and visible(x) and child(x,39):return x
def text(id):
    a=ct.create_unicode_buffer(600)
    send(child(hwnd,id),13,len(a),ct.addressof(a))
    return a.value
def setedit(id,s):
    a=ct.create_unicode_buffer(s)
    assert send(child(hwnd,id),12,0,ct.addressof(a))
def click(id):
    assert enabled(child(hwnd,id)),id
    send(hwnd,273,id,child(hwnd,id))
def launch(*args):
    global app,hwnd
    app=subprocess.Popen([exe,*args])
    hwnd=wait(window,'opening the explorer window')
def close():
    post(hwnd,16,0,0)
    assert app.wait(timeout=10)==0
def count():return send(child(hwnd,39),0x1004,0,0)
exe=Path(sys.argv[1]).resolve()
engine=exe.parent/'engine'/'ftz.exe'
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    sub=root/'folder'
    sub.mkdir()
    a=root/'a one.txt'
    b=root/'b.txt'
    data=b"test"*3000
    a.write_bytes(data)
    b.write_bytes(data)
    arc=root/'demo.ftz'
    subprocess.run([engine,'a',a,arc,'B'],check=True)
    try:
        launch(a,b)
        wait(lambda:count()==4,'four rows')
        assert visible(child(hwnd,38)) and visible(child(hwnd,39))
        assert send(child(hwnd,39),0x1032,0,0)==2
        assert enabled(child(hwnd,12)) and not enabled(child(hwnd,13))
        print('PASS: multiselect, file count, enabled commands',flush=True)
        move(hwnd,20,20,960,700,True)
        click(31)
        assert not visible(child(hwnd,39))
        click(30)
        assert visible(child(hwnd,39))
        setedit(37,'.txt')
        assert count()==2 and not enabled(child(hwnd,12))
        setedit(37,'')
        assert count()==4
        setedit(36,str(sub))
        post(child(hwnd,36),256,13,0)
        wait(lambda:count()==0,'enter folder')
        click(32)
        assert count()==4
        click(33)
        assert count()==0
        click(34)
        assert count()==4
        print('PASS: tabs, live filter, resize, address, back, forward and parent',flush=True)
        close()
        launch('--ft-extract',arc)
        restored=root/'demo.ftz.unpacked'/'demo'
        wait(lambda:restored.exists() and enabled(child(hwnd,10)),'extract')
        assert restored.read_bytes()==data
        print('PASS: extract to new folder',flush=True)
        close()
        launch('--ft-pack',a)
        wait(lambda:any(root.glob('a one.txt.*')) and enabled(child(hwnd,10)),'pack',60)
        assert enabled(child(hwnd,16))
        packed=next(root.glob('a one.txt.*'))
        if packed.suffix=='.ftz':
            subprocess.run([engine,'t',packed],check=True)
        else:
            subprocess.run([engine.parent/'7z.exe','t','--',packed],check=True)
        print('PASS: F+G, nine settings and output integrity',flush=True)
        close()
    finally:
        if 'app' in globals() and app.poll() is None:
            app.terminate()
            app.wait(10)

# Explicit opt-in on a disposable GitHub-hosted Windows runner only.
if sys.argv[2:]==['--check-shell'] and os.environ.get("RUNNER_ENVIRONMENT")=="github-hosted" and os.environ.get("GITHUB_ACTIONS")=="true":
    import winreg
    keys={r"*\shell\FTCompressLab.Pack":"--ft-pack",r"Directory\shell\FTCompressLab.Pack":"--ft-pack",
          r"SystemFileAssociations\.ftz\shell\FTCompressLab.Test":"--ft-test"}
    for ext in "ftz zip 7z rar tar gz bz2 xz zst".split():
        keys["SystemFileAssociations\\."+ext+r"\shell\FTCompressLab.Extract"]="--ft-extract"
    def state():
        values={}
        for k in keys:
            try:
                with winreg.OpenKey(winreg.HKEY_CURRENT_USER,"Software\\Classes\\"+k) as h:
                    values[k]=winreg.QueryValue(h,"command")
            except FileNotFoundError:
                if winreg_key_exists(k):
                    raise
        return values
    def winreg_key_exists(k):
        try:
            with winreg.OpenKey(winreg.HKEY_CURRENT_USER,"Software\\Classes\\"+k):return True
        except FileNotFoundError:return False
    def dialog_button(button):
        x=None
        while True:
            x=find(None,x,None,None)
            if not x:return None
            pid=w.DWORD()
            owner(x,ct.byref(pid))
            if pid.value==app.pid and x!=hwnd and visible(x) and enabled(x) and child(x,button):
                return x
    def toggle():
        post(child(hwnd,21),0xF5,0,0)
        for button in (6,1):
            try:
                x=wait(lambda:dialog_button(button),f'confirmation {button}',8)
            except TimeoutError:
                x=None
                while True:
                    x=find(None,x,None,None)
                    if not x:break
                    pid=w.DWORD()
                    owner(x,ct.byref(pid))
                    if pid.value!=app.pid:continue
                    a=ct.create_unicode_buffer(600)
                    send(x,13,len(a),ct.addressof(a))
                    print('FT dialog:',a.value.encode('unicode_escape'),visible(x),enabled(x),child(x,6),child(x,1))
                    for i in (65535, -1, 1, 6, 7):
                        if child(x,i):
                            send(child(x,i),13,len(a),ct.addressof(a))
                            print(i,a.value.encode('unicode_escape'))
                print('state',state())
                raise
            print("Click",button)
            post(child(x,button),0xF5,0,0)
            wait(lambda:not visible(x) or not child(x,button),'closing dialog',10)
        wait(lambda:enabled(hwnd),'return to app',5)
    assert not state()
    try:
        launch()
        toggle()
        assert state()=={k:f'"{exe}" {arg} "%1"' for k,arg in keys.items()},state()
        print("PASS: installed 12 per-user shell commands with quoted paths")
        toggle()
        assert not state()
        print("PASS: removed all 12 shell commands")
        close()
    finally:
        if app.poll() is None:
            app.terminate()
            app.wait(10)
