"""C2SP/CCTV age test vectors against `efex ad`. Usage: age_vectors.py <testdata dir> <efex command...>
Armored vectors are skipped (efex writes and reads binary age only). Hybrid mlkem768x25519 vectors are checked like the others."""
import sys,zlib,hashlib,subprocess,tempfile,os,shutil
from pathlib import Path
D=Path(sys.argv[1]); exe=sys.argv[2:]; tmp=Path(tempfile.mkdtemp(dir='build')); ok=bad=skip=0; fails=[]
rel=lambda p:p.resolve().relative_to(Path.cwd()).as_posix()
for f in sorted(D.iterdir()):
    raw=f.read_bytes(); head,_,body=raw.partition(b'\n\n'); h={}; ids=[]
    for l in head.decode().split('\n'):
        k,_,v=l.partition(': ')
        if k=='identity': ids.append(v)
        else: h[k]=v
    if h.get('armored')=='yes': skip+=1; continue
    if h.get('compressed')=='zlib': body=zlib.decompress(body)
    (tmp/'in').write_bytes(body); (tmp/'id').write_text('\n'.join(ids)+'\n'); env=dict(os.environ)
    args=exe+['ad','-f']; 
    if ids: args+=['-i',rel(tmp/'id')]
    if 'passphrase' in h: args+=['-p']; env['EFEX_PASSPHRASE']=h['passphrase']; env['WSLENV']='EFEX_PASSPHRASE/u'
    if (tmp/'out').exists(): (tmp/'out').unlink()
    r=subprocess.run(args+[rel(tmp/'in'),rel(tmp/'out')],capture_output=True,env=env,timeout=120)
    exp=h['expect']
    if exp=='success': good=r.returncode==0 and hashlib.sha256((tmp/'out').read_bytes()).hexdigest()==h['payload']
    else: good=r.returncode!=0 and not (tmp/'out').exists()
    if b'AddressSanitizer' in r.stderr or b'runtime error' in r.stderr: good=False
    if exp=='no match' and good: good=b'no identity matched' in r.stderr or b'incorrect passphrase' in r.stderr
    ok+=good; bad+=not good
    if not good: fails.append(f'{f.name} expect={exp} rc={r.returncode} {r.stderr.decode(errors="replace").strip()}')
shutil.rmtree(tmp,ignore_errors=True)
for x in fails: print('FAIL',x)
print(f'age vectors: {ok} passed, {bad} failed, {skip} skipped (armored, not supported)')
sys.exit(bad>0)
