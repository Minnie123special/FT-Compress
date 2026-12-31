"""Run nine methods on a sample, verify, select, package and verify full sources."""
from pathlib import Path
import sys, subprocess as sp, tempfile, random, struct, time, shlex, re
ftz, seven = (Path(x).resolve() for x in sys.argv[1:3])
picker=Path(sys.argv[3]).resolve() if len(sys.argv)>3 else None
here=Path(__file__).resolve().parent
modes=re.findall('L"([^"]*)"',(here/'lab.c').read_text(encoding='utf-8').split('opts[]={')[1].split('};')[0])
assert len(modes)==9

def go(wd,*args):
    sp.run(args,cwd=wd,check=True,stdout=sp.DEVNULL)

def tree(path):
    return {x.relative_to(path):None if x.is_dir() else x.read_bytes() for x in path.rglob('*')}

def test(src,idx,outdir):
    i=idx
    mode=modes[i]
    ext='zip' if i<2 else '7z' if i<5 else 'ftz'
    arc=outdir/f'archive{i}.{ext}'
    dst=outdir/f'restore{i}'
    t=time.perf_counter()
    if i<5:go(src.parent,seven,'a','-y','-mmt=2',*shlex.split(mode),'--',arc,src.name)
    elif src.is_dir():go(src.parent,ftz,'m',arc,mode,src.name)
    else:go(src.parent,ftz,'a',src.name,arc,mode)
    ms=(time.perf_counter()-t)*1000
    if i<5:
        go(src.parent,seven,'t','--',arc)
        go(src.parent,seven,'x','-y','-o'+str(dst),'--',arc)
    else:
        go(src.parent,ftz,'t',arc)
        if not src.is_dir():dst.mkdir()
        go(src.parent,ftz,'x',arc,dst if src.is_dir() else dst/src.name)
    back=dst/src.name
    if src.is_dir():assert back.is_dir() and tree(src)==tree(back)
    else:assert src.read_bytes()==back.read_bytes()
    return arc.stat().st_size,ms

def verify(root,source):
    tmp=root/(source.name+'-tests')
    tmp.mkdir()
    if source.is_dir():
        sample=tmp/'sample'
        meta=tmp/'info.bin'
        go(tmp,ftz,'s',sample,meta,source)
        size,count=struct.unpack('<QI',meta.read_bytes())
        assert size==sum(x.stat().st_size for x in source.rglob('*') if x.is_file())
        assert len(tree(sample))==count<=64
        assert sum(len(b) for b in tree(sample).values())<=16*1024**2
    else:
        sample=tmp/'sample.bin'
        sample.write_bytes(source.read_bytes())
    results=[test(sample,i,tmp) for i in range(9)]
    winner=min(range(9), key=lambda i:(results[i][0],i<5,results[i][1]))
    if picker:
        inp=''.join(f'{size} {ms} 1\n' for size,ms in results)
        assert winner==int(sp.check_output([picker,'read'],input=inp,text=True))
    final=tmp/'final'
    final.mkdir()
    result=test(source,winner,final)
    print(source.name,'sample winner',modes[winner],'final bytes',result[0],flush=True)

with tempfile.TemporaryDirectory() as t:
    root=Path(t)
    plain=root/'log.txt'
    plain.write_bytes((here/'demo.log').read_bytes())
    verify(root,plain)
    empty=root/'空目錄'
    empty.mkdir()
    verify(root,empty)
    repeated=root/'三份副本'
    repeated.mkdir()
    data=random.Random(123).randbytes(150000)
    for i in range(3):(repeated/f'file {i}.bin').write_bytes(data)
    verify(root,repeated)
    large=root/'large'
    large.mkdir()
    for i in range(75):(large/f'{i}.bin').write_bytes(bytes([i])*400000)
    verify(root,large)
    sample=root/'large-tests'/'sample'
    assert len(tree(sample))==64 and sum(map(len,tree(sample).values()))==16*1024**2
    print('36 verified trials, 4 verified complete archives')
