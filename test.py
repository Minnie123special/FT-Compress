"""Run with python test.py engine/ftz.exe. Optional second path for the 0.1 engine."""
import os, subprocess, tempfile, pathlib, sys, struct, zlib, random
exe=os.path.abspath(sys.argv[1])
old=os.path.abspath(sys.argv[2]) if len(sys.argv)>2 else None
def run(*args,ok=True,tool=exe):
    rc=subprocess.run([tool,*args]).returncode
    assert (rc==0)==ok,(args,rc)
def updated_crc(b):
    return b[:16]+struct.pack('<I',zlib.crc32(b[:16]))+b[20:]
def tags(blob):
    i=20
    while True:
        n,sz=struct.unpack_from('<II',blob,i)
        if n==0:
            assert i+8==len(blob)
            return
        yield blob[i+12]
        i+=13+sz
with tempfile.TemporaryDirectory() as tmp:
    os.chdir(tmp)
    p,z,r=map(pathlib.Path,['原始 檔案.bin','a.ftz','out.bin'])
    rng=random.Random(42)
    cases=[bytes(rng.getrandbits(8) for _ in range(i)) for i in range(130)]
    cases+=[os.urandom(2100000),bytes(range(256))*9000,b'a'*1048576,b'hello world'*200000,bytes(1048577)]
    cases+=[bytes(1<<20)+os.urandom(1<<20)+b'abcxyz'*9200]
    for stride in [1,2,4,8]:
        x=bytearray(range(stride))
        for j in range(100000):
            x.append((x[-stride]+rng.randrange(3))%256)
        cases.append(bytes(x))
    failures=0
    for mode in 'ABCD':
        seen=set()
        for i,data in enumerate(cases):
            p.write_bytes(data)
            run('a',p,z,mode)
            blob=z.read_bytes()
            assert blob[:8]==b'FTZ2'+mode.encode()+bytes([1,20,0])
            assert struct.unpack_from('<Q',blob,8)[0]==len(data) and updated_crc(blob)==blob
            seen.update(tags(blob))
            run('x',z,r)
            assert r.read_bytes()==data
            run('x',z,p,ok=False)
            assert p.read_bytes()==data
            r.unlink()
            if i in (0,32,130,132,135):
                broken=[blob[:-1],blob+b'!',b'XXXX'+blob[4:]]
                for j in range(20):
                    broken.append(blob[:j]+bytes([blob[j]^1])+blob[j+1:])
                for j in (4,5,6,7,8):
                    broken.append(updated_crc(blob[:j]+b'\xff'+blob[j+1:]))
                if data:
                    broken+=[blob[:32]+b'\xff'+blob[33:],blob[:33]+bytes([blob[33]^1])+blob[34:]]
                for bad in broken:
                    z.write_bytes(bad)
                    run('x',z,r,ok=False)
                    assert not r.exists()
                    failures+=1
            z.unlink()
        print(mode,len(cases),'passed, tags',sorted(seen))
    print('Rejected',failures,'damaged streams')
    run('a',p,z,'Z',ok=False)
    assert not z.exists()
    if old:
        for data in cases:
            p.write_bytes(data)
            run('a',p,z,tool=old)
            assert z.read_bytes()[:4]==b'FTZ1'
            run('x',z,r)
            assert r.read_bytes()==data
            z.unlink()
            r.unlink()
        print('FTZ1',len(cases),'passed')
    else:
        # Known FTZ1 raw block
        data=b'legacy'
        n=len(data)
        crc=zlib.crc32(data)
        z.write_bytes(b'FTZ1'+struct.pack('<IIIB',n,n,crc,0)+data+struct.pack('<II',0,crc))
        run('x',z,r)
        assert r.read_bytes()==data
        print('FTZ1 fixture passed')
