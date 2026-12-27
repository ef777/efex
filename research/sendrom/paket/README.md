# EFEX 4 · SENDROM 2 deney paketi

Bu klasör araştırma kodu, sonuç tabloları ve denetim araçları içerir. Ağ istemcisi, şifreli röle veya arşiv açıcı içermez. Tüm örnekler yerel benzetim içindir. Saha kayıtları sentetiktir. Analiz için eşlik eden `EFEX4_SENDROM_MIMARI.md` dosyasının 6.5 bölümüne bak.

## Bir dakikada ana fikir

Klasörü açıp içinden aşağıdaki komutu çalıştır. Python 3.12 standart kütüphanesi yeterlidir. Windows'ta `python3` yerine `py -3` kullanılabilir.

```bash
python3 demo.py
```

Örnek, 13.824 bayt için aynı 488 baytlık ilk paketi üç geçmiş koşulunda okur. Tohum 1 ile ortak dönüşümde 3.302 → 614, iki dönüşümde 3.302 → 736, bağımsız değişimlerde 3.302 → 3.328 bayt beklenir. Bunlar tüm dosyanın doğrulandığı, iki yönü de içeren uygulama trafiğidir.

## Tekrar üretme

Linux x86-64 ve Python 3.12 ile denendi. Komutlar Bash kullanır. Derleme için C++20, GCC, zlib, OpenSSL geliştirme başlıkları ve CM7 için GMP gerekir. Debian paket adları `build-essential`, `zlib1g-dev`, `libssl-dev` ve `libgmp-dev`. zstandard yalnız karşılaştırmalı deneyler için gerekir.

```bash
mkdir -p yeni
python3 -m venv .venv
source .venv/bin/activate
python3 -m pip install -r requirements.txt
unset S2_CHECK S2_REPAIR S2_TRACE S2_ALT S2_ANCHOR
g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror s2.cpp -lz -lcrypto -o s2
g++ -std=c++20 -O3 cm7.cpp -lgmp -o cm7
python3 check.py
```

`check.py` yerel `s2` programıyla 32 sınır deneyi oluşturur. Yüklenen CSV dosyalarının satır sayısını, maliyet hesabını, beklenen olumsuz sonuçlarını ve ilk paket kimliklerini denetler. Tüm metin taramasını yeniden çalıştırmaz. Varsayılan sonuç tablolarını ayrı tut.

### Kullanıcı verisi olmadan

```bash
python3 teach.py > yeni/teach.csv
python3 independent.py > yeni/independent.csv
python3 independent.py --repair > yeni/audit.csv
python3 replay.py > yeni/replay.csv
python3 states.py > yeni/states.csv
python3 field.py 2 > yeni/field.csv
cmp teach.csv yeni/teach.csv
cmp independent.csv yeni/independent.csv
cmp audit.csv yeni/audit.csv
cmp replay.csv yeni/replay.csv
cmp states.csv yeni/states.csv
cmp field.csv yeni/field.csv
```

İlk dört komut yalnız Python standart kütüphanesini kullanır. `states.py` zstandard, `field.py` ayrıca derlenmiş S2 gerektirir. Farklı platformlarda C++ kayan nokta yuvarlaması ve farklı sıkıştırıcı sürümleri ölçümleri etkileyebilir.

### İki gerçek metin ve özgün referans

Klasörün bir üstünde özgün `sendrom_faz0.zip` ve `SENDROM_MIMARI.md` bulunsun. Bu iki dosya yeni pakete kopyalanmadı. Özgün betiği ayrı bir çalışma klasöründe çalıştır. Normal Python kullan, doğrulama ifadelerini kapatan optimizasyon kipini açma.

```bash
python3 -m zipfile -e ../sendrom_faz0.zip ../base
python3 faz0_verify.py ../base ../SENDROM_MIMARI.md > yeni/faz0_tv.txt
cmp faz0_tv.txt yeni/faz0_tv.txt
(cd ../base && bash faz0.sh) > yeni/faz0_rerun.txt
python3 bases.py ../base ./cm7 > yeni/bases.csv
python3 cold.py ../base 2 > yeni/cold.csv
python3 versions.py ../base 2 > yeni/versions.csv
for series in main variants control stress deep fine repair
do
    python3 run.py ../base "$series" --jobs 2 > "yeni/$series.csv"
done
```

`--jobs` aynı anda çalışacak ayrı süreç sayısı. RAM sınırlıysa 1 kullan. Özellikle son üç profil uzun sürebilir. Özgün metinlerdeki üç beklenen reddetme `fine` koşusunda stderr üzerine bildirilir. Aynı tohumlarla `repair` sonuçlarının son doğrulamalarına bak. Referans `fine.csv` bu hatalar saklanarak teslim edildi. Zaman alanlarının birebir eşleşmesi beklenmez. Başka bir çalıştırma farklı sonuç verirse eski tabloları koruyup farkı raporla.

## Dosyalar ve sütunlar

| Ad | İşlev |
|---|---|
| `s2.cpp`, `run.py` | İki yönlü arama, kademeli iletim, parça onarımı ve metin taraması |
| `cm7.cpp`, `bases.py` | EFEX 3 CM7 kodlama ve geri açma kontrolü, klasik sıkıştırma ölçümleri |
| `faz0_verify.py`, `faz0_tv.txt`, `faz0_rerun.txt` | Özgün sürüm uyumluluğu, hazırlık metni örtüşmesi ve Faz 0 çıktısı |
| `cold.py`, `versions.py`, `field.py` | Başlangıç sözlüğü, kaymış Y ve alternatif yerel geçmişler |
| `states.py`, `replay.py` | S3 adayları ve aynı paketle iki farklı alıcı |
| `teach.py`, `independent.py` | Örnekten öğrenme, ardından tek ortak paket tohumu ve yeni veri tohumlarıyla tekrar |

- `forward` ve `back` bayt cinsinden. `bpb` her iki yönü kapsar. `extraF` ve `extraB` zaten bu iki toplama eklendi.
- S2'de `exact` tam ölçümle açılan parça sayısı. Son kontrol `sha256_ok`, çevrimdışı bayt eşitliği `equal`. S3'ün `states.csv` tablosunda son eşitlik `exact` sütununda.
- S2'de `start8` ve `step8` oranların sekiz katı. `per_round` her ölçüm turunda geçici kabul edilen parça sayısı. `retry` yeni bit gelmeden ikinci geçişte açılan parçalar.
- `fine` tam dosya reddedilirse başarısız durumda kalır. `repair` içindeki `initial` onarımdan önceki doğrulama, `patches` istenen parça sayısı, `redo` tam tekrar.
- S3'te `holes` belirsiz satırlar, `raw` geri istenen satırlar, `learned` örnek sayesinde ayrıca çözülen satırlar. `rounds` burada yalnız onarım istekleri. `full_retry` tam tekrar. `adaptive=0` toplu isteme, `adaptive=1` örnek seçme.
- Tohumlar değiştikçe farklı paketler oluşur. Yöntemler aynı veri tohumu içinde karşılaştırılır. `independent.csv` için ölçüm tohumu tüm kaynaklarda sabittir. Aynı durum `audit.csv` için de geçerli. Bu tabloda `audit_fw` ve `audit_bw` ek yerel kontrolün ileri ve geri bayt sayısıdır. Bu sayılar toplama dahildir. `patched` o adımda alınan ek satır sayısıdır. `raw` yalnız önceki turlarda alınan satırları kapsar.

`s2` dışarıdan gelen güvenilmeyen paketleri işlemek için tasarlanmadı. Girdi 1…262.144 bayt, hazırlık metni en çok 150.000 bayt, blok 16…512 bayt. S3 yalnızca üretecin oluşturduğu 144 × 96 bayt şema ile sınandı. Çalıştırma sırasında ham veri ile çıktı karşılaştırması yalnız test düzeneğinde yer alır.
