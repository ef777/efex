from pathlib import Path
import bz2, lzma, csv, hashlib, zstandard as z, subprocess, sys
data=Path(sys.argv[1]); exe=sys.argv[2] if len(sys.argv)>2 else None
w=csv.writer(sys.stdout,lineterminator='\n')
w.writerow('name,n,sha256,zstd19,bzip2,xz9e,cm7_payload,efx3_cm7'.split(','))
for name in ['test_prose.md','chunk20k.md']:
    x=(data/name).read_bytes()
    cc=z.ZstdCompressor(level=19).compress(x)
    bb=bz2.compress(x,9); ll=lzma.compress(x,preset=9|lzma.PRESET_EXTREME)
    assert z.ZstdDecompressor().decompress(cc)==bz2.decompress(bb)==lzma.decompress(ll)==x
    sz=len(subprocess.run([exe],input=x,capture_output=True,check=True).stdout) if exe else 0
    w.writerow([name,len(x),hashlib.sha256(x).hexdigest(),len(cc),len(bb),len(ll),sz if sz else '-',sz+56 if sz else '-'])
