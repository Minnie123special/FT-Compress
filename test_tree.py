"""Exercise FTZ3 using only temporary local files. Usage: python test_tree.py path/to/ftz"""
from pathlib import Path
import os,random,struct,subprocess,sys,tempfile
exe=Path(sys.argv[1]).resolve()
def run(*args,ok=True):
    proc=subprocess.run([exe,*args],capture_output=True)
    assert (proc.returncode==0)==ok,(args,proc.returncode,proc.stderr)
    if not ok:assert proc.returncode in (2,3,4,5,6,7)
    return proc.stdout
def snapshot(root):
    return {p.relative_to(root):None if p.is_dir() else p.read_bytes() for p in root.rglob('*')}
with tempfile.TemporaryDirectory() as tmp:
    os.chdir(tmp)
    base=Path('in')
    folder=base/'模組包 📦'
    (folder/'資料夾'/'空目錄').mkdir(parents=True)
    (folder/'零.txt').touch()
    (folder/'資料夾'/'說明.txt').write_bytes(b'abcd'*1000)
    (folder/'固定.dat').write_bytes(b'X'*(1<<20)+b'X'*67)
    rng=random.Random(1024)
    unit=1<<20
    a,b,c=(rng.randbytes(unit) for _ in range(3))
    (folder/'一.jar').write_bytes(a+b+c)
    (folder/'二.jar').write_bytes(a+c+b)
    (base/'副本.jar').write_bytes(a+b+c)
    roots=[folder,base/'副本.jar']
    for mode in 'ABCD':
        arc=Path(mode+'.ftz')
        result=run('m',arc,mode,*roots)
        assert b'reused_bytes=6291456' in result
        assert arc.read_bytes()[:5]==b'FTZ3'+mode.encode()
        run('m',arc,mode,*roots,ok=False)
        assert run('t',arc)==result
        dest=Path('out '+mode)
        assert run('x',arc,dest)==result
        assert snapshot(base)==snapshot(dest)
        run('x',arc,dest,ok=False)
        assert snapshot(base)==snapshot(dest)
        print(mode,arc.stat().st_size,result.decode().strip())
    run('m','same.ftz','B',folder,folder,ok=False)
    assert not Path('same.ftz').exists()
    if os.name!='nt':
        Path('link').symlink_to(folder)
        run('m','link.ftz','A','link',ok=False)
    z=Path('simple.ftz')
    Path('data').write_bytes(b'1234567890')
    run('m',z,'B','data')
    raw=z.read_bytes()
    bad=Path('bad.ftz')
    out=Path('bad-output')
    def reject(blob):
        bad.write_bytes(blob)
        run('t',bad,ok=False)
        run('x',bad,out,ok=False)
        assert not out.exists()
    for i in range(len(raw)):
        reject(raw[:i]+bytes([raw[i]^1])+raw[i+1:])
    for name in [b'../x',b'..\\x',b't:st',b'AUX.',b'COM1',b'NUL ',b'/abs',b'a\x00bc',b'a\xffbc']:
        reject(raw[:41]+name+raw[45:])
    reject(raw+b'!')
    reject(raw[:-1])
    reject(raw[:49]+bytes([7])+raw[50:])
    reject(Path('A.ftz').read_bytes()[:-1])
    print('Invalid cases rejected and partial output removed:',len(raw)+13)
    for m in 'ABCD':
        run('a','data',m+'2.ftz',m)
        run('t',m+'2.ftz')
    print('Standalone FTZ2 validation passed')
    # Controlled comparison. Same-size distinct data versus a shared 3 MiB file.
    distinct=[Path('sample'+str(i)) for i in range(3)]
    for p in distinct:p.write_bytes(rng.randbytes(3*unit))
    run('m','distinct.ftz','B',*distinct)
    run('x','distinct.ftz','unique')
    for p in distinct:assert p.read_bytes()==(Path('unique')/p).read_bytes()
    for p in distinct:p.write_bytes(a+b+c)
    run('m','copies.ftz','B',*distinct)
    run('x','copies.ftz','copies')
    for p in distinct:assert p.read_bytes()==(Path('copies')/p).read_bytes()
    print('9 MiB sources: distinct',Path('distinct.ftz').stat().st_size,'copies',Path('copies.ftz').stat().st_size)
