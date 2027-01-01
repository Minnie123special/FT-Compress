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
# Count short-lived children as well as long-running ones in this test's job.
def counter():
    k=ct.WinDLL("kernel32",use_last_error=True)
    k.CreateJobObjectW.restype=w.HANDLE
    job=w.HANDLE(k.CreateJobObjectW(None,None))
    assert job and k.AssignProcessToJobObject(job,w.HANDLE(-1)),ct.get_last_error()
    def total():
        info=(ct.c_ulonglong*6)()
        assert k.QueryInformationJobObject(job,1,ct.byref(info),ct.sizeof(info),None)
        return int.from_bytes(bytes(info)[36:40],'little')
    return total
processes=counter()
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
def preview(hwnd):
    # Only the test process client area, with synthetic inputs on the Windows CI runner.
    import zlib,base64,struct
    if os.getenv("RUNNER_ENVIRONMENT")!="github-hosted":return
    g=ct.WinDLL("gdi32")
    getdc=proc("GetDC",w.HDC,w.HWND)
    release=proc("ReleaseDC",ct.c_int,w.HWND,w.HDC)
    paint=proc("PrintWindow",w.BOOL,w.HWND,w.HDC,w.UINT)
    getrect=proc("GetClientRect",w.BOOL,w.HWND,ct.POINTER(w.RECT))
    r=w.RECT()
    assert getrect(hwnd,ct.byref(r))
    width,height=r.right,r.bottom
    g.CreateCompatibleDC.restype=g.CreateDIBSection.restype=g.SelectObject.restype=ct.c_void_p
    dc=ct.c_void_p(getdc(hwnd))
    mem=ct.c_void_p(g.CreateCompatibleDC(dc))
    buf=ct.c_void_p()
    info=struct.pack("<IiiHH6I",40,width,-height,1,32,0,0,0,0,0,0)
    bmp=ct.c_void_p(g.CreateDIBSection(dc,info,0,ct.byref(buf),None,0))
    assert bmp and mem
    prev=ct.c_void_p(g.SelectObject(mem,bmp))
    try:
        assert paint(hwnd,mem,1)
        g.GdiFlush()
        raw=ct.string_at(buf,4*width*height)
        encoded=base64.b64encode(zlib.compress(raw,9)).decode()
        print("FRAME",width,height,len(encoded))
        for n in range(0,len(encoded),2400):print('PIXEL',encoded[n:n+2400])
    finally:
        g.SelectObject(mem,prev)
        g.DeleteObject(bmp)
        g.DeleteDC(mem)
        release(hwnd,dc)

def choose(index=0,cancel=False,capture=False):
    def dialog():
        x=None
        while True:
            x=find(None,x,"#32770",None)
            if not x:return None
            pid=w.DWORD()
            owner(x,ct.byref(pid))
            if pid.value==app.pid and visible(x) and child(x,201) and child(x,1):return x
    box=wait(dialog,'compression format dialog',8)
    options=child(box,201)
    assert send(options,0x146,0,0)==6
    assert send(options,0x147,0,0)==0
    assert not enabled(hwnd)
    if capture:preview(box)
    if index:
        assert send(options,0x14e,index,0)==index
        send(box,273,201+(1<<16),options)
    if cancel:post(child(box,2),0xf5,0,0)
    elif index:post(child(box,1),0xf5,0,0)
    else:post(child(box,1),256,13,0)
    wait(lambda:not visible(box),'dialog close',8)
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
        move(hwnd,20,20,1100,526,True)
        assert visible(child(hwnd,43)) and visible(child(hwnd,40))
        click(40)
        assert send(child(hwnd,39),0x1032,0,0)==4
        click(40)
        assert send(child(hwnd,39),0x1032,0,0)==0
        def tick(i):
            send(child(hwnd,39),513,1,27+((21+i*42)<<16))
            send(child(hwnd,39),514,0,27+((21+i*42)<<16))
        tick(1)
        tick(2)
        assert send(child(hwnd,39),0x1032,0,0)==2
        click(47)
        assert send(child(hwnd,39),0x1032,0,0)==2
        print("PASS: select all, clear, individual checkboxes and sort")
        move(hwnd,20,20,890,490,True)
        assert not any(child(hwnd,n) for n in (11,15,16,20,30,31))
        assert text(12)=="壓縮" and text(13)=="解壓縮"
        print('PASS: no benchmark controls')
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
        print('PASS: live filter, resize, address, back, forward and parent',flush=True)
        close()
        # A dedicated directory of synthetic inputs for the UI capture.
        import zipfile
        samples=root/'Downloads'
        samples.mkdir()
        (samples/'專案備份').mkdir()
        first=samples/'材質包清單.txt'
        second=samples/'遊戲紀錄.log'
        first.write_bytes(b'Pack\n'*4000)
        second.write_bytes(b'Game log\n'*345000)
        with zipfile.ZipFile(samples/'模組備份.zip','w') as z:
            z.write(first,first.name)
            z.write(second,second.name)
        (samples/'demo.ftz').write_bytes(arc.read_bytes())
        (samples/'FT Compress 使用說明.md').write_text('FT Compress\n'*820)
        # Job counters also include any OS console helper created for a
        # CREATE_NO_WINDOW console app. Calibrate with a single matching launch.
        before=processes()
        subprocess.run([engine.parent/'7z.exe','i'],check=True,creationflags=subprocess.CREATE_NO_WINDOW,stdout=subprocess.DEVNULL)
        cli=processes()-before
        assert cli in (1,2),cli
        print('PASS: single 7z.exe reference process count',cli)
        launch(first,second)
        wait(lambda:count()==6,'preview items')
        move(hwnd,20,20,1100,538,True)
        setedit(36,r"C:\Users\FT\Downloads")
        time.sleep(.2)
        before=processes()
        post(child(hwnd,12),0xf5,0,0)
        choose(cancel=True)
        assert processes()==before and not (samples/'FT-Pack.zip').exists()
        print("PASS: Cancel starts no engine and writes no file")
        post(child(hwnd,12),0xf5,0,0)
        choose(capture=True)
        bundle=samples/'FT-Pack.zip'
        wait(lambda:bundle.exists() and enabled(child(hwnd,10)),'multi ZIP',15)
        assert processes()==before+cli,processes()-before
        with zipfile.ZipFile(bundle) as z:
            assert set(z.namelist())=={first.name,second.name},z.namelist()
            assert z.read(first.name)==first.read_bytes() and z.read(second.name)==second.read_bytes()
        print('PASS: two Chinese names, ZIP default, Enter, exactly one engine')
        close()
        launch('--ft-extract',arc)
        restored=root/'demo.ftz.unpacked'/'demo'
        wait(lambda:restored.exists() and enabled(child(hwnd,10)),'extract')
        assert restored.read_bytes()==data
        print('PASS: extract to new folder',flush=True)
        close()
        packed=root/'a one.txt.zip'
        before=processes()
        launch('--ft-pack',a)
        assert processes()==before+1
        choose()
        wait(lambda:packed.exists() and enabled(child(hwnd,10)),'pack')
        assert processes()==before+1+cli,processes()-before
        with zipfile.ZipFile(packed) as z:
            assert z.read(a.name)==data
        print('PASS: shell compression used only GUI + one engine')
        close()
        original=packed.read_bytes()
        launch('--ft-pack',a)
        choose()
        wait(lambda:(root/'a one.txt (2).zip').exists() and enabled(child(hwnd,10)),'name collision')
        assert packed.read_bytes()==original
        close()
        print('PASS: existing ZIP preserved')
        before=processes()
        launch('--ft-extract',packed)
        restored=root/'a one.txt.zip.unpacked'/a.name
        wait(lambda:restored.exists() and enabled(child(hwnd,10)),'unzip',20)
        assert restored.read_bytes()==data
        assert processes()==before+2,processes()-before
        print('PASS: ZIP extraction, byte-for-byte match with one engine')
        close()
        (sub/'inside.txt').write_bytes(data)
        launch('--ft-pack',sub)
        choose()
        wait(lambda:(root/'folder.zip').exists() and enabled(child(hwnd,10)),'folder')
        with zipfile.ZipFile(root/'folder.zip') as z:
            assert z.read('folder/inside.txt')==data
        close()
        print('PASS: directory compression')
        launch(b)
        post(child(hwnd,12),0xf5,0,0)
        choose(3)
        out=root/'b.txt.ftz'
        wait(lambda:out.exists() and enabled(child(hwnd,10)),'FTZ B')
        assert out.read_bytes()[:5]==b'FTZ2B'
        post(child(hwnd,12),0xf5,0,0)
        choose(1)
        out=root/'b.txt.7z'
        wait(lambda:out.exists() and enabled(child(hwnd,10)),'7z')
        subprocess.run([engine.parent/'7z.exe','t','--',out],check=True,stdout=subprocess.DEVNULL)
        print('PASS: manual FTZ B, 7z and default ZIP on every open')
        close()
    finally:
        if 'app' in globals() and app.poll() is None:
            app.terminate()
            app.wait(10)

# Explicit opt-in on a disposable GitHub-hosted Windows runner only.
if sys.argv[2:]==['--check-shell'] and os.environ.get("RUNNER_ENVIRONMENT")=="github-hosted" and os.environ.get("GITHUB_ACTIONS")=="true":
    import winreg
    keys={r"*\shell\FTCompressLab.Pack":"--ft-pack",r"Directory\shell\FTCompressLab.Pack":"--ft-pack"}
    for ext in "ftz zip 7z rar tar gz bz2 xz zst".split():
        keys["SystemFileAssociations\\."+ext+r"\shell\FTCompressLab.Extract"]="--ft-extract"
    def state():
        values={}
        for k in keys:
            try:
                with winreg.OpenKey(winreg.HKEY_CURRENT_USER,"Software\\Classes\\"+k) as h:
                    title=winreg.QueryValueEx(h,"MUIVerb")[0]
                    assert title==("FT Compress 壓縮…" if keys[k]=="--ft-pack" else "FT Compress 解壓縮到新資料夾")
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
            x=find(None,x,"#32770",None)
            if not x:return None
            pid=w.DWORD()
            owner(x,ct.byref(pid))
            if pid.value==app.pid and x!=hwnd and visible(x) and enabled(x) and (not button or child(x,button)):
                return x
    def toggle():
        post(child(hwnd,21),0xF5,0,0)
        confirm=wait(lambda:dialog_button(6),'install/remove prompt',10)
        post(child(confirm,6),0xF5,0,0)
        wait(lambda:not visible(confirm) or not child(confirm,6),'closing confirmation',10)
        info=wait(lambda:dialog_button(None),'result message',10)
        post(info,16,0,0)  # WM_CLOSE for the single-button status box
        wait(lambda:enabled(hwnd),'return to app',5)
    assert not state()
    try:
        launch()
        toggle()
        assert state()=={k:f'"{exe}" {arg} "%1"' for k,arg in keys.items()},state()
        print("PASS: installed 11 per-user shell commands with quoted paths")
        toggle()
        assert not state()
        print("PASS: removed all 11 shell commands")
        close()
    finally:
        if app.poll() is None:
            app.terminate()
            app.wait(10)
