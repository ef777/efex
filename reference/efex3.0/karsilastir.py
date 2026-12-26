"""İsteğe bağlı tek dosya karşılaştırması. Girdiyi kodlayıp geri açar."""
import ctypes as ct
from ctypes.util import find_library
import lzma
from pathlib import Path
import sys
import zlib
import zstandard as z

def brotli(x):
    try:
        import brotli as br
    except ImportError:
        br = None
    if br is not None:
        data = br.compress(x, mode=0, quality=11, lgwin=22)
        assert br.decompress(data) == x
        return len(data), br.__version__
    if not (find_library("brotlienc") and find_library("brotlidec")):
        raise SystemExit("Brotli için python -m pip install Brotli")
    e = ct.CDLL(find_library("brotlienc"))
    d = ct.CDLL(find_library("brotlidec"))
    size, ptr = ct.c_size_t, ct.c_void_p
    e.BrotliEncoderMaxCompressedSize.argtypes = [size]
    e.BrotliEncoderMaxCompressedSize.restype = size
    e.BrotliEncoderCompress.argtypes = [ct.c_int]*3+[size,ptr,ct.POINTER(size),ptr]
    d.BrotliDecoderDecompress.argtypes = [size,ptr,ct.POINTER(size),ptr]
    n = size(e.BrotliEncoderMaxCompressedSize(len(x)))
    buf = ct.create_string_buffer(n.value)
    ok = e.BrotliEncoderCompress(11,22,0,len(x),x,ct.byref(n),buf)
    assert ok == 1
    k = size(len(x))
    out = ct.create_string_buffer(k.value)
    ok = d.BrotliDecoderDecompress(n,buf,ct.byref(k),out)
    assert ok == 1 and k.value == len(x) and out.raw == x
    return n.value, hex(e.BrotliEncoderVersion())

if __name__ == "__main__":
    if not __debug__:
        raise SystemExit("Test için -O seçeneğini kaldırın.")
    with Path(sys.argv[1]).open("rb") as f:
        x = f.read((1<<20)+1)
    if not 1 <= len(x) <= 1<<20:
        raise SystemExit("1 B ile 1 MiB arası bir girdi seçin.")
    print("N", len(x))
    for name, pack, unpack in [
        ("zlib-9", lambda b:zlib.compress(b,9), zlib.decompress),
        ("zstd-19", z.ZstdCompressor(level=19).compress, z.ZstdDecompressor().decompress),
        ("xz-9e", lambda b:lzma.compress(b, preset=9|lzma.PRESET_EXTREME), lzma.decompress)
    ]:
        s = pack(x)
        assert unpack(s) == x
        print(name,len(s))
    print("Brotli-11", *brotli(x))
