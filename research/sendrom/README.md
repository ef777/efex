# SENDROM (EFEX 4) research / SENDROM (EFEX 4) araştırması

**Türkçe.** Bu klasör iki parçadan oluşuyor:

| Yol | İçerik |
|---|---|
| `EFEX4_SENDROM_MIMARI.md` | EFEX 4 / SENDROM 2 araştırma belgesi (Türkçe) |
| `paket/` | Belgenin deney paketi, olduğu gibi: S2 metin kolu (`s2.cpp`), S3 saha kayıtları (`states.py`, `teach.py`, `independent.py` …), sonuç tabloları ve `check.py` |
| `s3x/` | Paketin üzerine yazılan ortak çözüm alıcısı (`joint.py`), eski görünüm üreticileri (`views.py`), karşılaştırma yürütücüsü (`run.py`), özet (`summary.py`) ve sonuçlar |
| `shim/` | WSL'de OpenSSL ve zlib başlığı olmadan `s2.cpp`'yi derlemek için SHA-256 (libsodium) ve CRC-32 uyum başlıkları |

Bulgular: üst klasördeki `REPORT.md` §4.

Yeniden üretmek için (Python 3.12 ve numpy gerekir), bu klasörde:

```bash
python s3x/run.py paket 151-200 clean,one,two,independent 3,2 3 > s3x/test_doc.csv
python s3x/run.py paket 201-250 one_P,one_D,set_S,mix,arith,two_fields,hex 3,2 3 > s3x/test_new.csv
python s3x/summary.py s3x/test_doc.csv s3x/test_new.csv
(cd s3x && sha256sum -c frozen.sha256)   # ayrılmış koşudan önce dondurulan kodun özetleri
```

Geliştirme için yalnız 101–150 tohumları kullanıldı (`s3x/dev.csv`). 151–200 ve 201–250, kod dondurulduktan sonra bir kez koşuldu. `paket/` içindeki Faz 0 metinleri (`test_prose.md`, `chunk20k.md`) bu depoda yok; paketin kendi README'si de onları kopyalamıyor.

**English.** This folder holds the EFEX 4 / SENDROM 2 research document (Turkish), its experiment package unchanged (`paket/`), the joint-solving receiver written on top of it (`s3x/`), and SHA-256 and CRC-32 shims for building `s2.cpp` without OpenSSL and zlib headers (`shim/`). The findings are in `REPORT.md` §4 one folder up.

To reproduce (Python 3.12 and numpy), run the commands above from this folder. Only seeds 101–150 were used during development (`s3x/dev.csv`). Seeds 151–200 and 201–250 were run once, after the code was frozen; `s3x/frozen.sha256` holds the hashes of the frozen files. The phase-0 texts (`test_prose.md`, `chunk20k.md`) are not in this repository; the package's own README does not copy them either.
