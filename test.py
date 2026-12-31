import os, subprocess, tempfile, pathlib, sys
exe=os.path.abspath(sys.argv[1])
def run(op,a,b,ok=True):
 assert (subprocess.run([exe,op,a,b]).returncode==0)==ok
with tempfile.TemporaryDirectory() as tmp:
 os.chdir(tmp)
 p,z,r=map(pathlib.Path,['原始.bin','a.ftz','out.bin'])
 cases=[os.urandom(i) for i in range(130)]+[os.urandom(2100000),bytes(range(256))*9000,b'a'*1048576,b'hello world'*200000,bytes(1048577)]
 for data in cases:
  p.write_bytes(data)
  run('a',p,z)
  run('x',z,r)
  assert r.read_bytes()==data
  run('x',z,p,False)
  assert p.read_bytes()==data
  r.unlink()
  blob=z.read_bytes()
  for bad in [blob[:-1],blob+b'!',b'XXXX'+blob[4:],blob[:8]+b'\xff'*4+blob[12:]]:
   z.write_bytes(bad)
   run('x',z,r,False)
   assert not r.exists()
  z.unlink()
 print(len(cases),'cases passed')
