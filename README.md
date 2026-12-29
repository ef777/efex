# EFEX

**Türkçe** · [English](#english)

EFEX, kayıpsız bir sıkıştırıcıdır. Çekirdeği tamsayı bağlam karıştırmadır (context mixing). C++20 ile yazıldı ve CPU'da çalışır. Türkçe ve İngilizce metin, Markdown, log ve CSV gibi kayıt verileri için ayarlandı. İki ana kullanımı var: üretim için zstd hızında çalışan turbo kip ve arşiv için en küçük çıktıyı veren bağlam karıştırma.

> **Sürüm 3.7.** 3.7'de yeni: yapısal veri için hızlı kip `-synth` (kodek 15, aşağıda). CSV, log ve ikili kayıt dosyalarını şema bilmeden sütunlara ayırıp zstd'ye verir. Diğer kipler 3.6 ile aynı dosyaları üretir. Bağlam karıştırma kipi ölçülen bütün sıkıştırıcılardan daha küçük çıktı veriyor: küçük Markdown ve Türkçe belgelerde %9–16, büyük dosyalarda %3–4. Ama yavaş: açma yaklaşık 0,5 MB/sn. Şifreleme standart age v1 biçimindedir. Dosya biçimi değişebilir.

Ayrıntılı rapor: [`REPORT.md`](REPORT.md). Modeller ve lisansları: [`MODELS.md`](MODELS.md). Bütün deneyler ve olumsuz sonuçlar: [`EFEX31_EK.md`](EFEX31_EK.md).

## Üretimde kullanım (3.7)

Hız gerekiyorsa `-turbo` kullanın. Bu kip tek geçişte, bütün çekirdeklerle zstd çalıştırır ve yöntem araması yapmaz; hızı zstd'ninkiyle aynıdır. Çıktı yine bir EFEX dosyasıdır: aynı `efex d` ile açılır, şifreleme (`-r`, `-p`) ve sözlük (`-m`) çalışır. Çıktı, çekirdek sayısından ve işletim sisteminden bağımsız olarak bayt bayt aynıdır.

| İhtiyaç | Komut | Sonuç |
|---|---|---|
| Hız | `efex c -turbo` | zstd-3 hızı ve oranı |
| Hız, küçük Türkçe belgeler | `efex c -turbo -m tr_sozluk_256k.zdict` | sözlüksüz turbodan %11 küçük |
| Küçük çıktı, hızlı açma | `efex c -level 19 -m tr_sozluk_256k.zdict` | Brotli-11'den %13 küçük, 4 kat hızlı sıkıştırır |
| Hız, CSV / log / ikili kayıt (3.7) | `efex c -synth -level 19` | aynı düzeydeki turbodan %11 küçük, açma hızı aynı |
| En küçük çıktı (arşiv) | `efex c` | açma yaklaşık 0,5 MB/s |

`-level N` (1–19) düzeyi seçer; `-turbo` düzey 3'tür. `-j N` çekirdek sayısını belirler (varsayılan 4).

**11,5 MB karışık veri** (Silesia, CSV, Markdown; 8 çekirdek):

| Kip | Bayt | Sıkıştırma | Açma |
|---|---:|---:|---:|
| `-level 1` | 3.361.445 | 136 MB/s | 372 MB/s |
| `-turbo` | 3.045.000 | 157 MB/s | 300 MB/s |
| `-level 9` | 2.739.728 | 45 MB/s | 320 MB/s |
| `-level 19` | 2.495.551 | 2,9 MB/s | 353 MB/s |
| `-fast` | 2.484.092 | 0,9 MB/s | 576 MB/s |
| varsayılan (bağlam karıştırma) | 1.780.008 | 0,2 MB/s | 0,9 MB/s |

**168 Türkçe belge** (ortalama 9,4 KB, her biri ayrı dosya):

| Kip | Bayt | Sıkıştırma | Açma |
|---|---:|---:|---:|
| zstd-3 (python-zstandard, aynı makine) | 632.810 | 63 MB/s | 258 MB/s |
| `-turbo` | 638.186 | 58 MB/s | 214 MB/s |
| `-turbo -m tr_sozluk_256k.zdict` | 566.045 | 32 MB/s | 126 MB/s |
| Brotli-11 | 554.397 | 0,6 MB/s | 145 MB/s |
| `-level 19 -m tr_sozluk_256k.zdict` | **479.658** | 2,2 MB/s | 123 MB/s |

EFEX satırları `efex b` ile süreç içinde ölçüldü; dosya okuma ve yazma dahil değil. Yalnız 11,5 MB tablosundaki varsayılan kip satırı komut satırından ölçüldü (dosya işlemleri dahil). Makinede başka bir program da çalışıyordu; sayılar yaklaşıktır.

- **Yeni bir yöntem değil:** turbo kip zstd'nin kendisidir. Kazanç, tek araçta hız, şifreleme, sözlük ve arşiv kipinin birlikte bulunması.
- **Komut satırı ek yükü:** her `efex` çağrısı yaklaşık 10 ms başlangıç harcar ve kaydetmeden önce dosyayı geri açıp denetler. Çok sayıda küçük dosyada bu süre baskın olur.
- **Sözlük:** iki uçta aynı sözlük dosyası bulunmalı; yanlış ya da eksik sözlükle açma reddedilir.


### Yapısal veri: `-synth` (kodek 15, 3.7'de yeni)

`-synth`, her 1 MiB parçaya bakıp şema bilmeden bir dönüşüm seçer ve sonucu zstd'ye verir:
- **CSV ve TSV:** ayraç, ondalık biçimi ve eksik değer işareti otomatik bulunur; sayı sütunları önceki satırlardan, dönemden ve diğer sütunlardan tamsayı doğrusal tahminle kodlanır.
- **Log:** satırlar sabit şablona ve değişken alanlara (sayı, onaltılık değer, kimlik) ayrılır.
- **İkili kayıt:** kayıt uzunluğu ve alan genişlikleri bulunur; her alan için fark, XOR ya da yer değiştirme seçilir.

Dönüşüm küçültmezse parça düz zstd ile yazılır. Açarken bayrak gerekmez. Çıktı Windows ve Linux'ta bayt bayt aynıdır.

**Ayrılmış test kümesi, 12 dosya** (CSV, üç log, Silesia'dan yedi dosya, Türkçe Vikipedi, Markdown; 10,2 MB; komut satırından, her dosya geri açılıp karşılaştırıldı):

| Kip | Bayt | Sıkıştırma | Açma |
|---|---:|---:|---:|
| `-turbo` | 2.919.104 | 17,0 MB/s | 27,2 MB/s |
| `-synth` | 2.437.311 | 8,9 MB/s | 19,4 MB/s |
| `-turbo -level 19` | 2.451.669 | 1,4 MB/s | 18,7 MB/s |
| `-synth -level 19` | **2.175.899** | 0,9 MB/s | 19,5 MB/s |
| varsayılan (bağlam karıştırma) | 1.760.905 | — | ~0,6 MB/s |

- Hızlar 1 MiB'lik dosyalarla komut satırından ölçüldü; her çağrının başlangıç ve kayıt öncesi denetim süresi baskın, bu yüzden süreç içi hızdan çok düşük. Kipler arasındaki oran anlamlıdır, mutlak değer değil. Ölçüm sırasında makinede başka programlar da çalışıyordu.
- En büyük kazanç sayısal CSV'de: `num_power.csv` 113.841 → 75.629 bayt (−%34). Loglarda %5–25. Düz metinde ve Markdown'da kazanç yok; orada parça düz zstd olur.
- Bağlam karıştırma kipi (varsayılan) hâlâ daha küçük çıktı veriyor; `-synth` hızlı kip içindir.
- Yöntem yeni bir kuram değil: şablon ayırma (CLP, LogReducer), sütunlaştırma (BtrBlocks) ve çok kanallı doğrusal tahmin (FLAC, LFZip) bilinen teknikler. Katkı, bunların şema bilmeden tek bir hızlı kipte birleşmesi.

## Önce ve şimdi

Bütün sürümler aynı makinede, aynı dosyalarla yeniden ölçüldü. Her dosya sıkıştırıldı, geri açıldı ve özgünüyle bayt bayt karşılaştırıldı; 993 ölçümün hepsi doğru çıktı. Dosyalar ayarda hiç kullanılmamış test kümesinden geliyor. Sayılar bayt; küçük olan daha iyi.

| Küme | Ham | 3.0 | 3.1 | 3.2 | **3.4** | En iyi rakip | 3.4'ün rakibe göre farkı |
|---|---:|---:|---:|---:|---:|---:|---:|
| 139 Markdown dosyası | 3.067.214 | — | 836.429 | 773.620 | **759.393** | PPMd o6: 847.574 | −%10,4 |
| 170 Türkçe belge | 1.584.096 | — | 507.302 | 436.880 | **411.517** | PPMd o6: 487.108 | −%15,5 |
| 19 büyük dosya (log, CSV, Silesia, Vikipedi, Markdown derlemeleri) | 17.369.271 | — | 2.961.709 | 2.962.036 | **2.933.966** | zpaq -m5: 3.038.295 | −%3,4 |
| EFEX 2 mimari belgesi | 71.827 | 25.636 | 22.830 | 21.729 | **21.027** | PPMd o6: 23.123 | −%9,1 |
| Düz yazı (Faz 0) | 29.422 | 10.461 | 9.587 | 8.519 | **8.201** | PPMd o6: 9.711 | −%15,5 |
| Teknik rapor (Faz 0) | 20.000 | 8.415 | 8.095 | 7.279 | **7.069** | PPMd o6: 7.998 | −%11,6 |

Kısaca: 3.1'den bu yana küçük belgelerde %8–19, büyük dosyalarda %1 kazanıldı. 3.0'dan bu yana belgelerde %16–22. 3.0 bir Python prototipiydi ve büyük kümelerde ölçülemeyecek kadar yavaştı; o sütundaki sayılar 3.0'ın kendi ölçümleri. 3.4 sıkıştırmada 3.3 ile, 3.5 de sözlük verilmediğinde 3.4 ile aynı dosyaları üretiyor.

Diğer rakipler, aynı kümelerde: zstd-19 1.005.970 / 586.931 / 4.103.089; Brotli-11 906.887 / 556.563 / 3.828.804; xz-9e 997.336 / 599.128 / 3.814.548. Sıra: Markdown / belge / büyük dosyalar. zpaq ve kanzi Türkçe belgelerde ölçülmedi.

### Ek bilgiyle

İki uç aynı ek bilgiye sahipse kazanç büyüyor:

| Durum | Kıyas | EFEX |
|---|---:|---:|
| 170 Türkçe belge, kurulu Türkçe model (`-m`) | zstd-19 + aynı metin sözlük: 493.195 | **379.163** |
| 170 Türkçe belge, ortak depo (`-s`), boş depodan başlayarak | depo yok: 411.517 | **372.401** |
| 139 Markdown dosyası, ortak depo (`-s`) | depo yok: 759.393 | **575.338** ¹ |
| 3.000 kısa mesaj, 118.651 bayt (`mc -k 50`) | aynı şekilde uyarlanan zstd-19: 93.931 | **36.519** |

¹ Markdown ölçümü, referans seçme eşiğinin gevşetilmesinden önce yapıldı.

### Hızlı kip: sözlüklü zstd (kodek 14, 3.5'te yeni)

`-m` bir zstd sözlüğü de alır. Parçalar o zaman sözlüklü zstd-19 ile de kodlanabilir; `-fast` ile birlikte açma zstd hızındadır. Türkçe sözlük `corpus/make_zdict.py` ile yalnız eğitim kümesinden üretilir (256 KiB). Ayrılmış testte, eğitim metniyle %5'ten fazla örtüşen 12 belge çıkarılarak, 158 Türkçe belge (tek iş parçacığı, Python bağlayıcılarıyla):

| Yöntem | Bayt | Açma |
|---|---:|---:|
| **zstd-19 + Türkçe sözlük** | **461.624** | **309 MB/s** |
| PPMd6 | 474.860 | 4,7 MB/s |
| Brotli-11 | 543.393 | 174 MB/s |
| zstd-19 | 572.729 | 359 MB/s |
| xz-9e | 583.828 | 32 MB/s |

Bu kümede rakiplerin hepsini oranda geçiyor, düz zstd dışında hepsinden hızlı. Sınırlar: test kümesine iki kez bakıldı (ikinci bakıştan önce Markdown örnekleri eklendi; Türkçe sözlük bundan etkilenmedi). Markdown'da Brotli-11 önde. Yöntem bilinen bir teknik (eğitilmiş sözlük); yeni olan ölçüm. `efex` dosya başlığıyla 170 belge toplam 481.237 bayt.

## Nasıl çalışır?

1. **Planlayıcı:** dosyayı 64 KiB sınırlarında parçalar. Her parça için ham, zstd, sayı dönüşümlü zstd ve bağlam karıştırma (CMX) arasından en küçüğünü seçer. Çıktı hiçbir zaman zstd'den 32 bayttan fazla büyük olmaz.
2. **CMX:** veriyi bit bit tahmin eder.
   - 11 bağlam: son 1–6 bayt, kelime ve kelime çifti (Türkçe İ/ı katlamalı), üst satırdaki alan, sütun, eşleşme modeli, Markdown satır türü ve ikili kayıt uzunluğu.
   - Bağlamların tahminleri iki katmanlı bir karıştırıcıda birleşir, sonra üç SSE aşamasından geçer.
   - Sonuç 32 bitlik bir aralık kodlayıcıyla yazılır.
   - Her şey tamsayıyla hesaplanır, bu yüzden Windows ve Linux aynı dosyayı bayt bayt üretir.
3. **Gömülü başlangıç metni (B2):** programın içinde 256 KiB'lik sentetik, iki dilli bir metin var. 256 KiB'a kadar olan parçalar bu metinle ısıtılmış bir modelden başlar. Küçük dosyalardaki büyük farkın kaynağı bu.
4. **Büyük harf dönüşümü:** "Ev" ile "ev" aynı bağlamları paylaşsın diye büyük harfler, tersinir bir kaçış koduyla küçük harfe çevrilir.
5. **Uzun tekrar ayıklama:** birden çok parçaya bölünen metinlerde parçalar arası uzun tekrarlar referansa dönüşür; parçalar yine paralel açılır.
6. **Ortak depo (`-s`, deneysel):** iki uç, aralarında geçen belgeleri bir klasörde tutar. Her dosya, depodaki en benzer 5 belgeyle ısıtılmış bir modelle kodlanır; dosyaya yalnız o belgelerin 8 baytlık içerik adları yazılır.
7. **Mesaj kipi:** her satır ayrı bir mesajdır. Mesajlar gömülü metinle ya da kurulu bir modelle kodlanır. `-k K` ile iki uç her K mesajda bir, onaylanan mesajları öğrenir.

EFEX'te sinir ağı ağırlığı yok. Karıştırıcı ağırlıkları her dosyada sıfırdan öğreniliyor. Paylaşılabilen "model", yalnız başlangıç metni: gömülüler depoda, kurulu Türkçe modeller sürüm eki olarak duruyor ([`MODELS.md`](MODELS.md)).

## Şifreleme

Sıkıştırılmış dosya, standart bir age v1 dosyasının içine konur. Kendi kripto tasarımı yoktur; libsodium 1.0.23 kullanılır.

- **Anahtar türleri:** kuantum sonrası hibrit anahtar (ML-KEM-768 + X25519, age 1.4'ün varsayılanı), klasik X25519 ve scrypt parola.
- **Test vektörleri:** zırhsız 110 resmî C2SP vektörünün hepsi geçiyor.
- **Uyum:** resmî `age` 1.4 ile iki yönde de açılıyor.

## Hazır program

[v3.7 sürümünde](https://github.com/ef777/efex/releases/tag/v3.7) derlenmiş programlar var; derlemeden kullanılabilir. İkisi de şifreleme desteğiyle derlendi ve AVX2'li 64 bit x86 işlemci ister (2013 ve sonrası Intel, 2015 ve sonrası AMD).

| Dosya | Sistem |
|---|---|
| `efex-3.7-windows-x64.exe` | Windows 10/11, 64 bit |
| `efex-3.7-linux-x86_64` | Linux, 64 bit, statik bağlı (kütüphane gerekmez) |

`SHA256SUMS.txt` ile indirilen dosyayı doğrulayın. Windows ve Linux sürümleri aynı girdiden bayt bayt aynı dosyayı üretir.

## Derleme ve kullanım

```bash
bash build.sh               # Linux / WSL; zstd 1.5.7'yi indirir ve SHA-256 ile doğrular
bash tests/get_sodium.sh    # şifreleme için libsodium 1.0.23 (sonra build.sh'yi yeniden çalıştırın)
build_windows.bat           # Windows, MSVC 2019 Build Tools
```

```bash
efex c girdi.md cikti.efx                  # sıkıştır; kaydetmeden önce geri açıp denetler
efex d cikti.efx geri.md                   # aç
efex c -m tr_genel_256k.efx girdi.txt o.efx  # kurulu modelle; açarken de aynı -m gerekir
efex s depo eski/*.md                      # ortak depoyu doldur (iki uçta da)
efex c -s depo girdi.md o.efx              # ortak depoyla; açan uç: efex d -s depo o.efx geri.md
efex keygen anahtar.txt                    # kuantum sonrası anahtar; -classic ile X25519
efex c -r age1... girdi.md cikti.age       # sıkıştır ve şifrele; açmak için: efex d -i anahtar.txt ...
efex c -p girdi.md cikti.age               # parolayla
efex mc [-k 50] mesajlar.txt m.efm         # her satır bir mesaj; açmak için: efex mx m.efm geri.txt
efex c -mid ...                            # 6 bağlamlı model, yaklaşık 2 kat hızlı
efex c -fast ...                           # yalnız zstd ailesi, hızlı açılır
efex c -fast -m tr_sozluk_256k.zdict a.txt o.efx  # sözlüklü hızlı kip; açarken de aynı -m
efex c -turbo girdi.log o.efx              # üretim: zstd hızında, bütün çekirdeklerle
efex c -level 19 -m tr_sozluk_256k.zdict a.txt o.efx  # turbo, düzey 19, sözlüklü
efex c -synth -level 19 olcum.csv o.efx    # yapısal veri (CSV, log, ikili kayıt), hızlı kip
efex version
```

## Testler

```bash
bash tests/run.sh                                           # öz sınama, bozuk dosya denemeleri, ASan/UBSan
python tests/compat.py reference/efex3.0 build/efex BELGE   # EFEX 3.0 ile bayt bayt uyum
python tests/age_vectors.py <CCTV age/testdata> build/efex  # age test vektörleri
bash tests/age_interop.sh                                   # resmî age ile iki yönlü deneme
```

## Araştırma: SENDROM (EFEX 4)

[`research/sendrom/`](research/sendrom/) klasöründe EFEX 4 araştırma paketi ve onun üzerine geliştirilen alıcı duruyor. Soru şu: alıcının elinde eski kayıtlar varsa ve gönderici bunları bilmiyorsa, aktarım ne kadar küçülebilir?

- **Belgenin yöntemi:** alıcı bir örnek kayıt isteyip ortak değişimi ondan öğreniyor.
- **Yeni alıcı (`s3x/joint.py`):** ortak değişimi örnek istemeden, ilk paketin kendisinden çözüyor. Çözemediği kayıtlar için 96 baytlık ham kayıt yerine 2-3 ek etiket baytı istiyor.

Ayrılmış 50 sentetik saha dosyasında (her biri 13.824 bayt, 144 kayıt) ortalama bayt:

| Koşul | Belgenin yöntemi | Yeni alıcı |
|---|---:|---:|
| 29 eski kayıt, tek ortak kural | 614 | **510** (16 bitle 397) |
| 29 eski kayıt, iki ortak kural | 736 | **510** (16 bitle 408) |
| 29 eski kayıt, bağımsız değişimler | 3.328 | **592** |

Karşılaştırma için: aynı dosyayı EFEX 3.4 tek başına 3.092 bayta, gönderici de eski kayıtları bildiğinde ortak depoyla 876–982 bayta sıkıştırıyor. Bu kazanç, alıcının kayıt şemasını ve değişim türlerini bilmesinden geliyor; genel dosyalar için geçerli değil. Değişim tanınan türün dışındaysa yeni alıcı belgenin yönteminden daha pahalı. Veriler sentetik. Ayrıntılar `REPORT.md` §4'te.

## Araştırma: dil modeliyle sıkıştırma (durduruldu)

Bu yol üretim için çok yavaş olduğundan durduruldu ve ürüne girmeyecek. Sonuçlar kayıt için duruyor.

Küçük, açık lisanslı bir dil modeli (Qwen2.5-0.5B, Apache-2.0) işlemcide çalıştırılıp her baytın olasılığı ölçüldü. Ölçüm, modelin eğitiminden sonra yazılmış iki belgede yapıldı (`REPORT.md` ve `EFEX31_EK.md`'nin ilk 12.000'er karakteri, toplam 25.978 bayt).

| Yöntem | Bayt |
|---|---:|
| PPMd6 | 10.019 |
| EFEX 3.5 (kurulu Türkçe modelle) | 8.394 |
| Dil modeli tek başına | 5.997 |
| Dil modeli, 8 bit ağırlıklarla | 6.005 |
| Dil modeli, 4 bit ağırlıklarla | 6.517 |
| **CMX ile dil modelini birleştiren son karıştırıcı** | **5.893** |

- **Kazanç:** dil modeli EFEX'ten yaklaşık %29 küçük çıktı veriyor; CMX ile karıştırmak buna %1,7 ekliyor.
- **8 bit ağırlıklar** oranı neredeyse hiç bozmuyor (+%0,1); bu, her makinede aynı sonucu veren tamsayı bir çalıştırıcının önünü açıyor.
- **Ürüne girmedi:** hız saniyede 0,15–0,27 KB; kayan noktalı olasılıklar makineler arasında bit bit aynı değil; iki uçta yaklaşık 1 GB'lık model gerekiyor.
- **Yeni değil:** dil modeliyle sıkıştırma bilinen bir yöntem. Ölçüm yalnız iki belgede ve karıştırıcının ayarı aynı belgelerde seçildi.

Kod: `research/llm_bits.py`, `research/llm_mix.py`, `research/cmxcost.cpp`, `research/extlab.cpp`. Sonuçlar: `results/llm_*.txt`.

## Sınırlar

- **Hız:** zstd'nin çok gerisinde. Bağlam karıştırmada her bit sırayla tahmin ediliyor.
- **Bellek:** 5 MB'lık bir dosyayı açmak yaklaşık 550 MB kullanıyor.
- **Mesaj bütünlüğü:** mesaj kayıtlarında sağlama toplamı yok; bütünlüğü şifreleme sağlamalı.
- **Doğrulama:** ARM64'te (QEMU) en son 3.1 doğrulandı; 24 saatlik fuzz testi yapılmadı.
- **Test verisi:** açık veri kümelerinden geliyor (Vikipedi, Tatoeba, açık Markdown depoları, loghub, Silesia). Gerçek kullanımda kazanç farklı olabilir.
- **Lisans:** depoda henüz bir lisans dosyası yok.

---

<a name="english"></a>
# EFEX (English)

EFEX is a lossless compressor built on integer-only context mixing. It is written in C++20 and runs on the CPU. It is tuned for Turkish and English text, Markdown, and record-like data such as logs and CSV. It has two main uses: a turbo mode for production that runs at zstd speed, and context mixing for archives, which gives the smallest output.

> **Version 3.7.** New in 3.7: `-synth`, a fast mode for structured data (codec 15, below). It splits CSV, log and binary record files into columns without a schema and passes them to zstd. The other modes produce the same files as 3.6. The context-mixing mode gives smaller output than every compressor measured: 9–16% on small Markdown and Turkish documents, 3–4% on large files. But it is slow: about 0.5 MB/s to decompress. Encryption uses the standard age v1 format. The file format may change.

Detailed report: [`REPORT.md`](REPORT.md). Models and their licences: [`MODELS.md`](MODELS.md). Every experiment and negative result: [`EFEX31_EK.md`](EFEX31_EK.md) (Turkish).

## Production use (3.7)

When speed matters, use `-turbo`. It runs zstd in one pass on all cores with no method search, so it runs at zstd's speed. The output is still an EFEX file: the same `efex d` opens it, and encryption (`-r`, `-p`) and dictionaries (`-m`) work. The output is the same bytes whatever the core count or operating system.

| Need | Command | Result |
|---|---|---|
| Speed | `efex c -turbo` | zstd-3 speed and ratio |
| Speed, small Turkish documents | `efex c -turbo -m tr_sozluk_256k.zdict` | 11% smaller than turbo without a dictionary |
| Small output, fast decoding | `efex c -level 19 -m tr_sozluk_256k.zdict` | 13% smaller than Brotli-11, compresses 4 times faster |
| Speed, CSV / logs / binary records (3.7) | `efex c -synth -level 19` | 11% smaller than turbo at the same level, same decoding speed |
| Smallest output (archive) | `efex c` | decodes at about 0.5 MB/s |

`-level N` (1–19) picks the level; `-turbo` is level 3. `-j N` sets the core count (default 4).

**11.5 MB of mixed data** (Silesia, CSV, Markdown; 8 cores):

| Mode | Bytes | Compress | Decompress |
|---|---:|---:|---:|
| `-level 1` | 3,361,445 | 136 MB/s | 372 MB/s |
| `-turbo` | 3,045,000 | 157 MB/s | 300 MB/s |
| `-level 9` | 2,739,728 | 45 MB/s | 320 MB/s |
| `-level 19` | 2,495,551 | 2.9 MB/s | 353 MB/s |
| `-fast` | 2,484,092 | 0.9 MB/s | 576 MB/s |
| default (context mixing) | 1,780,008 | 0.2 MB/s | 0.9 MB/s |

**168 Turkish documents** (9.4 KB on average, each a separate file):

| Mode | Bytes | Compress | Decompress |
|---|---:|---:|---:|
| zstd-3 (python-zstandard, same machine) | 632,810 | 63 MB/s | 258 MB/s |
| `-turbo` | 638,186 | 58 MB/s | 214 MB/s |
| `-turbo -m tr_sozluk_256k.zdict` | 566,045 | 32 MB/s | 126 MB/s |
| Brotli-11 | 554,397 | 0.6 MB/s | 145 MB/s |
| `-level 19 -m tr_sozluk_256k.zdict` | **479,658** | 2.2 MB/s | 123 MB/s |

EFEX rows were measured in-process with `efex b`, without file reading and writing. Only the default-mode row in the 11.5 MB table was measured from the command line, file handling included. Another program was running on the machine, so the numbers are approximate.

- **Not a new method:** turbo mode is zstd itself. What it adds is speed, encryption, dictionaries and the archive mode in one tool.
- **Command-line overhead:** each `efex` call spends about 10 ms starting up, and it decodes the file again to check it before saving. With many small files this time dominates.
- **Dictionary:** both ends need the same dictionary file; a wrong or missing dictionary is refused.


### Structured data: `-synth` (codec 15, new in 3.7)

`-synth` looks at each 1 MiB part, picks a transform without a schema, and passes the result to zstd:
- **CSV and TSV:** the separator, decimal format and missing-value marker are found automatically; numeric columns are coded with integer linear prediction from earlier rows, the period and other columns.
- **Logs:** lines are split into a fixed template and variable fields (numbers, hex values, identifiers).
- **Binary records:** the record length and field widths are found; each field gets a delta, XOR or transpose.

If a transform does not make a part smaller, the part is written with plain zstd. Decoding needs no flag. The output is the same bytes on Windows and Linux.

**Held-out test set, 12 files** (CSV, three logs, seven Silesia files, Turkish Wikipedia, Markdown; 10.2 MB; from the command line, every file decoded and compared):

| Mode | Bytes | Compress | Decompress |
|---|---:|---:|---:|
| `-turbo` | 2,919,104 | 17.0 MB/s | 27.2 MB/s |
| `-synth` | 2,437,311 | 8.9 MB/s | 19.4 MB/s |
| `-turbo -level 19` | 2,451,669 | 1.4 MB/s | 18.7 MB/s |
| `-synth -level 19` | **2,175,899** | 0.9 MB/s | 19.5 MB/s |
| default (context mixing) | 1,760,905 | — | ~0.6 MB/s |

- Speeds were measured from the command line on 1 MiB files; start-up and the check before saving dominate each call, so they are far below in-process speeds. The ratios between modes are meaningful, the absolute values are not. Other programs were running on the machine.
- The largest gain is on numeric CSV: `num_power.csv` 113,841 → 75,629 bytes (−34%). Logs gain 5–25%. Plain text and Markdown gain nothing; those parts fall back to plain zstd.
- The context-mixing mode (default) still gives smaller output; `-synth` is for the fast tier.
- The method is not a new theory: template extraction (CLP, LogReducer), columnar layout (BtrBlocks) and multichannel linear prediction (FLAC, LFZip) are known techniques. The contribution is combining them without a schema in one fast mode.

## Then and now

All versions were measured again on the same machine with the same files. Every file was compressed, decompressed and compared byte for byte; all 993 measurements were correct. The files come from a test set that was never used for tuning. Numbers are bytes, so smaller is better.

| Set | Raw | 3.0 | 3.1 | 3.2 | **3.4** | Best rival | 3.4 vs rival |
|---|---:|---:|---:|---:|---:|---:|---:|
| 139 Markdown files | 3,067,214 | — | 836,429 | 773,620 | **759,393** | PPMd o6: 847,574 | −10.4% |
| 170 Turkish documents | 1,584,096 | — | 507,302 | 436,880 | **411,517** | PPMd o6: 487,108 | −15.5% |
| 19 large files (logs, CSV, Silesia, Wikipedia, Markdown collections) | 17,369,271 | — | 2,961,709 | 2,962,036 | **2,933,966** | zpaq -m5: 3,038,295 | −3.4% |
| EFEX 2 design document | 71,827 | 25,636 | 22,830 | 21,729 | **21,027** | PPMd o6: 23,123 | −9.1% |
| Prose (phase 0) | 29,422 | 10,461 | 9,587 | 8,519 | **8,201** | PPMd o6: 9,711 | −15.5% |
| Technical report (phase 0) | 20,000 | 8,415 | 8,095 | 7,279 | **7,069** | PPMd o6: 7,998 | −11.6% |

In short: since 3.1, small documents shrank by 8–19% and large files by 1%. Since 3.0, documents shrank by 16–22%. 3.0 was a Python prototype, too slow for the large sets; its column holds 3.0's own measurements. 3.4 produces the same compressed files as 3.3, and 3.5 the same as 3.4 when no dictionary is given.

Other rivals on the same sets: zstd-19 1,005,970 / 586,931 / 4,103,089; Brotli-11 906,887 / 556,563 / 3,828,804; xz-9e 997,336 / 599,128 / 3,814,548. Order: Markdown / documents / large files. zpaq and kanzi were not measured on the Turkish documents.

### With side information

When both ends share extra information, the gain grows:

| Case | Baseline | EFEX |
|---|---:|---:|
| 170 Turkish documents, installed Turkish model (`-m`) | zstd-19 with the same text as dictionary: 493,195 | **379,163** |
| 170 Turkish documents, shared store (`-s`), starting empty | no store: 411,517 | **372,401** |
| 139 Markdown files, shared store (`-s`) | no store: 759,393 | **575,338** ¹ |
| 3,000 short messages, 118,651 bytes (`mc -k 50`) | zstd-19 adapted the same way: 93,931 | **36,519** |

¹ The Markdown figure was measured before the reference-selection threshold was relaxed.

### Fast mode: zstd with a dictionary (codec 14, new in 3.5)

`-m` also takes a zstd dictionary. Parts may then also be coded by zstd-19 with it; with `-fast`, decoding runs at zstd speed. The Turkish dictionary is built by `corpus/make_zdict.py` from the training set only (256 KiB). On the held-out set, leaving out the 12 documents that overlap the training text by more than 5%, 158 Turkish documents (one thread, Python bindings):

| Method | Bytes | Decode |
|---|---:|---:|
| **zstd-19 + Turkish dictionary** | **461,624** | **309 MB/s** |
| PPMd6 | 474,860 | 4.7 MB/s |
| Brotli-11 | 543,393 | 174 MB/s |
| zstd-19 | 572,729 | 359 MB/s |
| xz-9e | 583,828 | 32 MB/s |

On this set it beats every rival in ratio and is faster than all of them but plain zstd. Limits: the held-out set was looked at twice (Markdown samples were added before the second look; the Turkish dictionary was not affected). On Markdown, Brotli-11 stays ahead. The technique is known (a trained dictionary); what is new is the measurement. With the `efex` file header, the 170 documents take 481,237 bytes.

## How it works

1. **Planner:** splits a file on 64 KiB boundaries. For each part it keeps the smallest of raw, zstd, zstd after a numeric transform, and context mixing (CMX). The output is never more than 32 bytes larger than zstd.
2. **CMX:** predicts the data bit by bit.
   - 11 contexts: the last 1–6 bytes, word and word pair (with Turkish İ/ı folding), the field in the line above, the column, a match model, the Markdown line type and a binary record length.
   - A two-layer mixer combines their predictions, followed by three SSE stages.
   - A 32-bit range coder writes the result.
   - Everything is integer arithmetic, so Windows and Linux produce byte-identical files.
3. **Built-in starting text (B2):** the program carries a 256 KiB synthetic bilingual text. Parts up to 256 KiB start from a model warmed up on it. This is where the large lead on small files comes from.
4. **Capital transform:** capitals become lower case with a reversible escape code, so that "Ev" and "ev" share contexts.
5. **Long-repeat removal:** in text split into several parts, long repeats across parts become references; the parts still decode in parallel.
6. **Shared store (`-s`, experimental):** both ends keep the documents they have exchanged in a folder. Each file is coded with a model warmed up on the 5 most similar stored documents; only their 8-byte content ids go into the file.
7. **Message mode:** every line is a separate message, coded with the built-in text or an installed model. With `-k K` both ends learn the acknowledged messages every K messages.

EFEX has no neural-network weights. Mixer weights are learned from scratch in every file. The only shareable "model" is a starting text: the built-in ones are in the repository, and the installed Turkish models are attached to the release ([`MODELS.md`](MODELS.md)).

## Encryption

The compressed file goes inside a standard age v1 file. There is no home-made cryptography; it uses libsodium 1.0.23.

- **Key types:** the post-quantum hybrid key (ML-KEM-768 + X25519, the age 1.4 default), classic X25519 and scrypt passphrases.
- **Test vectors:** all 110 official unarmored C2SP vectors pass.
- **Interoperability:** files open both ways with the reference `age` 1.4.

## Prebuilt program

The [v3.7 release](https://github.com/ef777/efex/releases/tag/v3.7) has compiled programs that run without building. Both include encryption and need a 64-bit x86 CPU with AVX2 (Intel from 2013, AMD from 2015).

| File | System |
|---|---|
| `efex-3.7-windows-x64.exe` | Windows 10/11, 64-bit |
| `efex-3.7-linux-x86_64` | Linux, 64-bit, statically linked (no libraries needed) |

Check the download against `SHA256SUMS.txt`. The Windows and Linux builds produce the same bytes from the same input.

## Build and use

```bash
bash build.sh               # Linux / WSL; fetches zstd 1.5.7 and checks its SHA-256
bash tests/get_sodium.sh    # libsodium 1.0.23 for encryption (then run build.sh again)
build_windows.bat           # Windows, MSVC 2019 Build Tools
```

```bash
efex c in.md out.efx                       # compress; decodes and checks before saving
efex d out.efx back.md                     # decompress
efex c -m tr_genel_256k.efx in.txt o.efx   # with an installed model; decoding needs the same -m
efex s store old/*.md                      # fill the shared store (on both ends)
efex c -s store in.md o.efx                # with the shared store; the other end: efex d -s store o.efx back.md
efex keygen key.txt                        # post-quantum key; -classic for X25519
efex c -r age1... in.md out.age            # compress and encrypt; to open: efex d -i key.txt ...
efex c -p in.md out.age                    # with a passphrase
efex mc [-k 50] messages.txt m.efm         # one message per line; to open: efex mx m.efm back.txt
efex c -mid ...                            # six-context model, about twice as fast
efex c -fast ...                           # zstd family only, fast to decode
efex c -fast -m tr_sozluk_256k.zdict a.txt o.efx  # fast mode with a dictionary; decoding needs the same -m
efex c -turbo in.log o.efx                 # production: zstd speed, all cores
efex c -level 19 -m tr_sozluk_256k.zdict a.txt o.efx  # turbo at level 19 with a dictionary
efex c -synth -level 19 data.csv o.efx     # structured data (CSV, logs, binary records), fast mode
efex version
```

## Tests

```bash
bash tests/run.sh                                           # self test, damaged-file trials, ASan/UBSan
python tests/compat.py reference/efex3.0 build/efex DOC     # byte-exact compatibility with EFEX 3.0
python tests/age_vectors.py <CCTV age/testdata> build/efex  # age test vectors
bash tests/age_interop.sh                                   # both-way trial with the reference age
```

## Research: SENDROM (EFEX 4)

[`research/sendrom/`](research/sendrom/) holds the EFEX 4 research package and the work built on it. The question: when the receiver keeps old records and the sender does not know them, how small can a transfer be?

- **The package's method:** the receiver asks for one example record and learns the shared change from it.
- **New receiver (`s3x/joint.py`):** solves the shared change from the first packet itself, without asking for an example. For records it cannot solve, it asks for 2–3 more label bytes instead of the 96-byte raw record.

Mean bytes over 50 held-out synthetic field files (13,824 bytes, 144 records each):

| Condition | Package method | New receiver |
|---|---:|---:|
| 29 stale records, one shared rule | 614 | **510** (397 with 16 bits) |
| 29 stale records, two shared rules | 736 | **510** (408 with 16 bits) |
| 29 stale records, independent changes | 3,328 | **592** |

For comparison: EFEX 3.4 alone compresses the same file to 3,092 bytes, and to 876–982 bytes with a shared store when the sender also knows the old records. The gain comes from the receiver knowing the record schema and the kinds of change; it does not carry over to general files. When a change is outside the recognised kinds, the new receiver costs more than the package's method. The data is synthetic. Details in `REPORT.md` §4.

## Research: compression with a language model (stopped)

This line of work is stopped because it is far too slow for production; it will not go into the product. The results stay for the record.

A small open language model (Qwen2.5-0.5B, Apache-2.0) was run on the CPU to measure the probability of every byte. The test used two documents written after the model was trained (the first 12,000 characters of `REPORT.md` and `EFEX31_EK.md`, 25,978 bytes in all).

| Method | Bytes |
|---|---:|
| PPMd6 | 10,019 |
| EFEX 3.5 (installed Turkish model) | 8,394 |
| Language model alone | 5,997 |
| Language model, 8-bit weights | 6,005 |
| Language model, 4-bit weights | 6,517 |
| **Final mixer combining CMX and the language model** | **5,893** |

- **Gain:** the language model is about 29% smaller than EFEX; mixing in CMX adds 1.7%.
- **8-bit weights** barely change the ratio (+0.1%), which makes an integer runtime with the same result on every machine possible.
- **Not in the product:** speed is 0.15–0.27 KB/s; floating-point probabilities are not bit-identical across machines; both ends need a model of about 1 GB.
- **Not new:** compression with language models is a known method. The test covers only two documents, and the mixer was tuned on them.

Code: `research/llm_bits.py`, `research/llm_mix.py`, `research/cmxcost.cpp`, `research/extlab.cpp`. Results: `results/llm_*.txt`.

## Limits

- **Speed:** far behind zstd, because context mixing predicts every bit in sequence.
- **Memory:** decoding a 5 MB file uses about 550 MB.
- **Message integrity:** message records carry no checksum; integrity must come from encryption.
- **Verification:** ARM64 (QEMU) was last verified with 3.1, and no 24-hour fuzzing run was done.
- **Test data:** comes from public datasets (Wikipedia, Tatoeba, public Markdown repositories, loghub, Silesia). Gains on real use may differ.
- **Licence:** the repository has no licence file yet.

## Third-party

zstd 1.5.7 (BSD, fetched at build time) and libsodium 1.0.23 (ISC, fetched by a script). Rivals used only for measurement: Brotli, xz, PPMd (pyppmd), zpaq, kanzi. No test data is stored in the repository.
