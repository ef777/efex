# EFEX

**Türkçe** · [English](#english)

EFEX, kayıpsız bir sıkıştırıcıdır. Çekirdeği bağlam karıştırmaya (context mixing) dayanır. Yalnız tamsayı kullanır, C++20 ile yazıldı ve CPU'da çalışır. Türkçe metinler, Markdown belgeleri, log ve CSV gibi kayıt verileri için tasarlandı. Hedefi en küçük çıktıdır; hız ikinci plandadır.

> **Durum: araştırma prototipi (sürüm 3.3).** Sıkıştırma oranında ölçtüğümüz bütün rakiplerin önünde. Küçük Markdown ve Türkçe belgelerde fark büyük (%9–10), büyük dosyalarda güçlü bağlam karıştırıcılara karşı küçük (%2–3). Hızda çok geride: açma yaklaşık 0,5 MB/sn (`-mid` ile yaklaşık 1 MB/sn), zstd'de yüzlerce MB/sn. Şifreleme standart **age v1** biçimindedir ve resmî age 1.4 ile iki yönde uyumludur. Dosya biçimi değişebilir.

## Sonuçlar

Bütün dosyalar ayar sırasında hiç kullanılmamış, ayrılmış test kümesinden geldi. Depolar ve belge aileleri eğitim ve test arasında bölünmedi. Tablodaki sayılar bayttır; küçük olan daha iyidir. Ölçümler i7-8650U üzerinde, tek iş parçacığıyla yapıldı.

| Küme | zstd‑19 | Brotli‑11 | xz‑9e | PPMd o6 | zpaq ‑m5 | kanzi ‑l9 | **EFEX** | En iyi rakibe göre |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 139 ayrı Markdown dosyası, 3,07 MB | 1.005.970 | 906.887 | 997.336 | 847.574 | 964.710 | 881.108 | **759.393** | −%10,4 |
| 170 Türkçe belge, 1,58 MB | 586.931 | 556.563 | 599.128 | 487.108 | — | — | **411.517** | −%15,5 |
| 5 birleşik Markdown deposu, 5,05 MB | 1.122.188 | 1.069.691 | 1.091.692 | 1.025.989 | 870.683 | 900.237 | **838.441** | −%3,7 |
| 14 dosya: log, CSV, Silesia, Türkçe Vikipedi; 12,3 MB | 2.980.901 | 2.759.113 | 2.722.856 | 2.516.183 | 2.167.612 | 2.181.879 | **2.104.236** | −%2,9 |

İlk iki satırdaki büyük farkın kaynağı **gömülü önbilgi** (kodek 12; 3.2'de kodek 10). EFEX'in içinde 256 KiB'lik sentetik, iki dilli bir başlangıç metni var; 256 KiB'a kadar olan parçalar, bu metinle eğitilmiş modelin bir kopyasından başlar. Bu, Brotli'nin gömülü sözlüğüne benzer bir yöntem. Adil kıyas için zstd‑19'a aynı 256 KiB metni sözlük olarak verdik: EFEX Markdown'da yine %20,7 (958.054'e karşı), Türkçe belgelerde %21,7 (525.614'e karşı) daha küçük. Dosya bazında EFEX, 139 Markdown dosyasının 138'inde ve 170 Türkçe belgenin 169'unda en iyi; 3.1'de bu sayı Markdown'da 62/139'du. zpaq ve kanzi Türkçe belgelerde ölçülmedi.

Kurulu bir Türkçe modelle (`-m`), kısa belge ve mesajlarda kazanç büyüyor. Modelin boyutu aşağıdaki sayılara dahil değil, çünkü bir kez kurulur.

| Küme | Kıyas | EFEX + model | Fark |
|---|---:|---:|---:|
| 170 Türkçe belge | zstd‑19 + aynı 256 KB metin sözlük: 493.195 | 379.163 | −%23,1 |
| 600 kısa mesaj | zstd‑19 + eğitilmiş 256 KB sözlük: 16.809 | 7.833 | −%53,4 |

**Dürüst notlar**

- Gömülü metin gerçek bir belge değil. Eğitim kümesindeki kelime ve kelime çifti sıklıklarından üretilmiş rastgele cümleler ve elle yazılmış Markdown iskeletlerinden oluşuyor; kaynak metinlerden cümle kopyalanmadı. Lisansı temiz olsun diye seçildi; gerçek metin ayar kümesinde 1 puan daha iyiydi.
- Gömülü model ilk kullanımda 256 KiB üzerinde eğitilir; ilk açılış yaklaşık 0,8 saniye sürer. Eğitilmiş hâl önbelleğe yazılır (düz ve büyük harf dönüşümlü iki dosya, her biri yaklaşık 40 MiB, `~/.cache/efex`); sonraki açılışlar Linux'ta yaklaşık 0,08 saniye, Windows'ta yaklaşık 0,24 saniye sürer. 3.3'te iki hızlandırma var: büyük karma tablosu Linux'ta 2 MiB'lik büyük sayfalara (transparent huge pages) yerleşir, ve önbellek dosyası CRC-32 yerine 4 şeritli hızlı bir 64 bit özetle denetlenir. Küçük dosya açma 150 ms'den 80 ms'ye, 1 MB'lık metin yaklaşık %10 hızlandı. `EFEX_CACHE=off` önbelleği kapatır. Önbellek dosyası bozuksa yok sayılır ve model yeniden eğitilir.
- Büyük dosyalarda öncülük hâlâ dar (%3 civarı). Karma tablosu artık bayt başına 3 slot ayırır (3.2'de 1,5) ve 2^22 slota kadar büyür (3.2'de 2^20); gömülü önbilgili parçalarda tablo 2^19 slottur (3.2'de 2^17). Yükte bir bayrak biti bunu belirtir, eski dosyalar aynen açılır. Kazanç küçük dosyalarda %0,7–1,3, büyük dosyalarda %0,8–1; bedeli bellek: 5 MB'lık bir dosyanın varsayılan 4 iş parçacığıyla açılması yaklaşık 550 MB kullanır.
- Rakiplerin hızı ölçülmedi. Burada yalnız boyut karşılaştırılıyor.
- Mesaj testi Tatoeba çeviri cümleleriyle yapıldı, gerçek sohbetlerle değil.
- Ayrıntılar, olumsuz bulgular ve sınırlar: [`EFEX31_EK.md`](EFEX31_EK.md).

## Neler var?

- **CMX:** 11 bağlamlı karıştırıcı. Bağlamlar: kelime (Türkçe `İ/ı` katlamalı), üst satırdaki alan, sütun, eşleşme modeli ve ikili kayıt uzunluğu. Ardından iki katmanlı karıştırma ve üç SSE aşaması; üçüncüsü eşleşme uzunluğu ve beklenen bitle anahtarlanır.
- **Büyük harf dönüşümü (3.3):** metin parçalarında kelime başındaki büyük harf `0x01` + küçük harf, büyük harf dizisi `0x02` + küçük harfler olur (ASCII, Latin-1, Ğ, Ş; İ/ı dile bağlı olduğu için dokunulmaz). Böylece "Ev" ile "ev" aynı bağlamları paylaşır. Dönüşüm tam tersinirdir; çözücü uzunluğu ayrıca okumadan, çıktı özgün boya ulaşınca durur. Kodlayıcı her metin parçasını iki yolla dener (64 KiB üstünde üç örnekle) ve küçük olanı seçer; ayrılmış veride −%0,3.
- **Planlayıcı:** dosyayı 64 KiB sınırlarında parçalar. Her parça için ham, zstd, D1/D2 sayı dönüşümü ve CMX arasından en küçüğünü seçer. Sonuç asla `zstd + 32 bayt`tan büyük olmaz.
- **Kurulu model (kodek 11; eski dosyalarda 8):** Türkçe metinle önceden eğitilmiş CMX. Dosya, modelin CRC'sini taşır. Model eksikse açmayı reddeder. Kodek 11 yoğun tabloyu ve metinde Markdown satır bağlamını kullanır; ayrılmış belgelerde kodek 8'e göre −%0,8.
- **Ortak depo (`-s klasör`, kodek 13, 3.3, deneysel): getirmeyle güçlendirilmiş sıkıştırma.** İki taraf, aralarında geçen belgeleri bir klasörde tutar; her belge 64 bitlik içerik adıyla saklanır (`<16 hex>.doc`). Kodlayıcı depoda kelime çiftleri en çok örtüşen en fazla 5 belgeyi (toplam 1 MiB) bulur, B2 modelini onlarla ısıtır (en benzeri en son) ve dosyayı öyle kodlar; dosyaya yalnız belge adları yazılır (belge başına 8 bayt). `c` ve `d`, işlenen dosyayı depoya ekler; böylece iki depo aynı büyür ve EFEX kullanıldıkça iyileşir. Belgeler adla çağrıldığı için iki deponun aynı sırayla dolması gerekmez. Eksik belge varsa açma, eksik belgenin adını söyleyerek reddedilir. Yardımı olmayan referansta planlayıcı kodek 12'de kalır. Şimdilik yalnız 256 KiB'a kadar olan dosyalarda çalışır.

  Ayrılmış veride, karışık sırayla ve boş depodan başlayarak, her dosya ayrı bir depoyla açılıp doğrulandı:

  | Küme | Depo yok | Ortak depo |
  |---|---:|---:|
  | 170 Türkçe belge | 411.517 | **372.401** (−%9,5) |
  | 139 Markdown dosyası | 759.393 | **575.338** (−%24,2)¹ |

  ¹ Bu ölçüm, referans seçiminde en az %2 kelime çifti örtüşmesi isteyen önceki eşikle yapıldı. Şimdiki eşik bunu "en az bir ortak çift"e indirdi; Markdown'da yeni eşikle tam ölçüm yapılmadı. Araştırma aracında (`research/ragc.cpp`) aynı hafızayı kullanan zstd‑19, belgede 465.305, Markdown'da 730.612 bayt verdi; EFEX ondan yaklaşık %20–25 küçük kalıyor. Bu fikrin parçaları (belgeler arası ortak sözlük, belgeye göre sözlük seçimi) daha önce de var; burada yeni olan, bağlam karıştırmalı bir kodlayıcının otomatik getirilen belgelerle ısıtılması.
- **Mesaj kipi (`efex mc` / `efex mx`):** her satır bir mesajdır. Model dosyası verilmezse gömülü metin kullanılır.
  - *Sabit kip* (varsayılan): her mesaj aynı değişmez modelden başlar. Bir mesajın kaybolması ya da sıranın değişmesi diğerlerini bozmaz.
  - *Uyarlamalı kip* (`-k K`): iki uç her K mesajda bir, ikisinin de elindeki mesajları aynı sırayla öğrenir. Kütüphanede bu `Channel::learn` çağrısıdır ve alıcının onayladığı mesajlarla yapılır; kaybolan mesaj hiç öğrenilmez, bu yüzden iki model aynı kalır. Her kayıt dönemini, öğrenilen mesajların CRC zincirinden türeyen bir etiketle taşır; başka döneme ait kayıt reddedilir. Öğrenme 1 MiB'de durur.
  - Kompakt kayıt: 1 baytlık tür/dönem baytı ve yük. Mesajın sonuna kodlanan `\n` uzunluk alanının yerini tutar.

  Ayrılmış 3000 test mesajında (118.651 bayt, her mesaj ayrı bir kayıt):

  | Yöntem | Bayt |
  |---|---:|
  | Brotli‑11 | 129.028 |
  | zstd‑19, başlıksız çerçeve, gömülü metin (B2) sözlük olarak | 106.162 |
  | **EFEX, sabit, gömülü metin** | **50.427** |
  | zstd‑19, sözlük her 50 mesajda öğrenilen mesajlarla yenilenir | 93.931 |
  | **EFEX, `-k 50`, gömülü metin** | **36.519** |
  | zstd‑19, 64 KB mesaj metni sözlük olarak | 96.666 |
  | **EFEX, sabit, aynı 64 KB metin model olarak (`-m`)** | **36.778** |
  | **EFEX, `-k 50`, aynı model** | **34.672** |

  Alan dışı 679 mesajda: sabit 24.391, `-k 50` 20.633; aynı şekilde uyarlanan zstd 41.596. Model dosyası verilmezse `mc` 3.3'ten beri 256 KiB'lik gömülü B2'yi kullanır (B1'e göre sabit kipte −%6,8); B1 ile yapılmış eski dosyaları `mx` başlıktaki model kimliğinden tanır.

  Mesaj başına kodlama ya da çözme 1 ms'nin altındadır. Bunun sebebi şu: her mesajdan sonra model, yalnız o mesajın dokunduğu girdiler geri kopyalanarak başlangıç hâline döner. Selftest geri dönen durumu temel modelle bayt bayt karşılaştırır. Bellek yaklaşık 50 MB'tır. Gömülü modelin eğitilmiş hâli önbelleğe yazılır.

  **Bütünlük:** mesaj kayıtlarında sağlama toplamı yoktur. Ölçümde, kesilen kompakt kayıtların %11'i ve tek bit hatalarının %9'u hata vermeden yanlış metne açıldı. Bütünlük taşıma katmanından gelmelidir: dosyayı `-r`/`-p` ile şifreleyin ya da mesajları doğrulamalı şifrelemeyle taşıyın. Kompakt kaydın 7 bitlik dönem etiketi, eski dönem kayıtlarını 128'de 127 olasılıkla yakalar. İki ucun aynı mesajları öğrendiğini kesin doğrulamak için `learn` sonrasında 32 bitlik `chain` değeri onay mesajında karşılaştırılmalıdır.
  - 3.2'nin ilk sürümüyle yazılan `.efm` dosyaları (sürüm 1) açılmaya devam eder.
- **Güvenli okuyucu:** CRC, ofset, pencere ve kanonik sonlandırma denetlenir. Testlerde bozuk dosyalar ya reddedildi ya da yine doğru çıktı verdi.
- **EFEX 3.0 uyumu:** `-rev1` ile üretilen dosyalar, 3.0 Python referansıyla bayt bayt aynıdır.
- **Şifreleme:** sıkıştırılmış dosya, standart bir age v1 dosyasının içine konur. Kendi kripto tasarımı yoktur: libsodium 1.0.23 üzerinde kuantum sonrası hibrit anahtar (ML-KEM-768 + X25519, yani X-Wing, HPKE ile; age 1.4'ün varsayılanı), klasik X25519 anahtar ve scrypt parola desteklenir. Zırhsız 110 resmî C2SP test vektörünün hepsi geçti, 18 hibrit vektör dahil. Resmî `age` 1.4 ile her iki yönde ve her iki anahtar türüyle açılıyor; yanlış anahtar, yanlış parola ve bozuk dosya reddediliyor. Hibrit ve klasik alıcıları aynı dosyada karıştırmak reddedilir, çünkü kuantum sonrası korumayı boşa çıkarır.
- **Profiller:** `-mid` 6 bağlamlı modeldir (kodek 9); yaklaşık 2 kat hızlıdır, çıktısı %2–11 büyüktür. 1 MiB'den büyük dosyalar varsayılan olarak 1 MiB'lik bağımsız parçalara bölünür ve paralel açılır; `-solid` bunu kapatır. Markdown satır türü bağlamı (başlık, liste, tablo sütunu, kod bloğu) metin parçalarında açılır ve küçük Markdown dosyalarında %0,5 kazandırır.
- **Gömülü önbilgi (kodek 12; eski dosyalarda 10):** 256 KiB'lik sentetik iki dilli metin (B2), binary'nin içinde zstd ile sıkıştırılmış olarak durur (94 KB). Kelime ve kelime çifti sıklıklarından üretilir, hiçbir kaynak cümle kopyalanmaz; üretici ayarları dev kümesinde seçildi. 256 KiB'a kadar olan parçalar onunla ısıtılmış bir modelden başlar. Model dosyası gerekmez. 3.2'nin 64 KiB'lik B1'i, eski dosyalar açılsın diye programda duruyor.
- **Uzun tekrar ayıklama (kind 3):** birden çok parçaya bölünen dosyalarda, kaynağı daha önceki bir parçada olan 64 bayttan uzun tekrarlar referansa çevrilir. Parçalar yine bağımsız ve paralel açılır; referanslar en sonda bellek kopyasıyla çözülür. Yalnız metin parçalarında çalışır, çünkü ikili kayıt verisinde hizayı bozup oranı düşürüyordu. 8 MB'lık bir Markdown derlemesinde 1.389.238 bayttan 1.261.076 bayta indi (−%9,2). Bu dosya eğitim kümesinden geliyor; ayrılmış 5 MB'lık Markdown derlemesinde tekrar azdı ve ayıklama hiç devreye girmedi. `-nodedup` kapatır.

## Derleme ve kullanım

```bash
bash build.sh               # Linux / WSL; zstd 1.5.7'yi indirip SHA-256 ile doğrular
bash tests/get_sodium.sh    # şifreleme için libsodium 1.0.23, SHA-256 ile doğrulanır (sonra build.sh'yi yeniden çalıştırın)
powershell -File tests\get_sodium_windows.ps1   # Windows'ta şifreleme için libsodium 1.0.23 (SHA-256 ile doğrulanır)
build_windows.bat           # Windows, MSVC 2019 Build Tools; önce bash build.sh ile zstd'yi indirin
```

```bash
efex c girdi.md cikti.efx                    # sıkıştır; kaydetmeden önce geri açıp denetler
efex d cikti.efx geri.md                     # aç
efex c -m model.efx girdi.txt cikti.efx      # kurulu modelle; açarken de aynı -m gerekir
efex c -s depo girdi.md cikti.efx            # ortak depoyla; açan taraf: efex d -s depo cikti.efx geri.md
efex s depo eski/*.md                        # depoyu iki tarafta aynı belgelerle doldur
efex c -fast ...                             # yalnız zstd ve D1/D2; hızlı açılır
efex c -mid ...                              # 6 bağlamlı model, yaklaşık 2 kat hızlı
efex c -solid ...                            # tek parça: en küçük çıktı, paralel açma yok
efex keygen anahtar.txt                      # kuantum sonrası hibrit anahtar (age1pq...); -classic ile X25519
efex c -r age1... girdi.md cikti.age         # sıkıştır ve şifrele; açarken: efex d -i anahtar.txt cikti.age geri.md
efex c -p girdi.md cikti.age                 # parolayla (EFEX_PASSPHRASE ya da terminalden sorar)
efex mc [-k 50] mesajlar.txt mesajlar.efm    # her satır bir mesaj; -k 50: her 50 mesajda öğren. Açmak için: efex mx mesajlar.efm geri.txt
efex b dosya...                              # ölçüm; dosya yazmaz
```

Türkçe model, açık veriden yeniden üretilir. Sırayla `python corpus/fetch_tr.py`, ardından `corpus/split.py`, ardından `corpus/priors.py` çalıştırılır ve sonra `efex c -fast models/mix_256k.txt models/tr_genel_256k.efx` ile paketlenir. `-fast` paketli model 16 ms'de açılır; CMX ile paketlenmiş bir model 1,3 s sürer, ama açılmış metni ilk kullanımdan sonra önbelleğe yazılır. Eğitilmiş model durumu da önbelleğe yazılır (2^20 slota kadar, yaklaşık 70 MB); anahtarı modelin uzunluğu, CRC-32'si ve FNV-64 özetidir. Kurulu modelle küçük bir belgeyi açmak bu sayede 2,0 s'den 0,37 s'ye iner. Veriler Vikipedi, Vikikaynak ve Tatoeba'dan gelir (CC BY-SA / CC BY); model dağıtılırken atıf gerekir.

## Testler

```bash
bash tests/run.sh                                                   # öz sınama, kesme ve bit bozma, ASan/UBSan
python tests/compat.py reference/efex3.0 build/efex EFEX2_MIMARI.md  # 3.0 uyumu (EFEX2_MIMARI.md bu depoda yok, ayrıca gerekir)
python tests/stats.py                                               # %95 güven aralıkları
python tests/age_vectors.py <CCTV age/testdata> build/efex          # age test vektörleri
bash tests/age_interop.sh                                           # resmî age ile iki yönlü deneme
```

3.2'nin tablo özetleri ve altın vektörleri GCC x86‑64 ve MSVC x86‑64'te birebir aynı çıktı. 3.1 vektörleri ayrıca Clang ARM64'te (QEMU) doğrulanmıştı; 3.2 için ARM64 denemesi bu makinede QEMU kurulamadığı için yapılamadı.

## Yapılmayanlar

- age ASCII armor ve donanım anahtarları için etiketli alıcılar (`p256tag`, `mlkem768p256tag`).
- zstd düzeyinde hız. Bağlam karıştırmada her bit sırayla tahmin edildiği için ince ayarla buraya yaklaşılamıyor; denenen yollar `EFEX31_EK.md` §9'da.
- Flutter/Rust bağlantısı, gerçek telefon ve ESP32 ölçümleri.
- 24 saatlik fuzz testi.

---

<a name="english"></a>
# EFEX (English)

EFEX is a lossless compressor built on integer-only context mixing. It is written in C++20 and runs on the CPU. It is tuned for Turkish text, Markdown documents and record-like data such as logs and CSV. It aims for the smallest output and accepts low speed to get there.

> **Status: research prototype (version 3.3).** On compression ratio it is ahead of every compressor we measured. The lead is large on small Markdown and Turkish documents (9–10%) and small on large files against strong context-mixing tools (2–3%). It is much slower: about 0.5 MB/s to decompress (about 1 MB/s with `-mid`), against hundreds of MB/s for zstd. Encryption uses the standard **age v1** format and works both ways with the reference age 1.4. The file format may change.

## Results

Every file comes from a held-out test set that was never used for tuning. Repositories and document families were not split between training and test. Numbers are bytes, so smaller is better. Measured on an i7-8650U with a single thread.

| Set | zstd‑19 | Brotli‑11 | xz‑9e | PPMd o6 | zpaq ‑m5 | kanzi ‑l9 | **EFEX** | vs. best rival |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 139 separate Markdown files, 3.07 MB | 1,005,970 | 906,887 | 997,336 | 847,574 | 964,710 | 881,108 | **759,393** | −10.4% |
| 170 Turkish documents, 1.58 MB | 586,931 | 556,563 | 599,128 | 487,108 | — | — | **411,517** | −15.5% |
| 5 concatenated Markdown repositories, 5.05 MB | 1,122,188 | 1,069,691 | 1,091,692 | 1,025,989 | 870,683 | 900,237 | **838,441** | −3.7% |
| 14 files: logs, CSV, Silesia, Turkish Wikipedia; 12.3 MB | 2,980,901 | 2,759,113 | 2,722,856 | 2,516,183 | 2,167,612 | 2,181,879 | **2,104,236** | −2.9% |

The large lead in the first two rows comes from the **built-in prior** (codec 12; codec 10 in 3.2). EFEX carries 256 KiB of synthetic bilingual starting text, and every part up to 256 KiB starts from a copy of a model trained on it. This is similar in spirit to Brotli's built-in dictionary. For a fair comparison we gave zstd‑19 the same 256 KiB text as a dictionary: EFEX is still 20.7% smaller on Markdown (against 958,054) and 21.7% smaller on Turkish documents (against 525,614). File by file, EFEX is best on 138 of 139 Markdown files and 169 of 170 Turkish documents; in 3.1 it was best on 62 of the 139. zpaq and kanzi were not run on the Turkish documents.

With an installed Turkish model (`-m`), the gain grows on short documents and messages. The model's own size is not counted below, because it is installed once.

| Set | Baseline | EFEX + model | Difference |
|---|---:|---:|---:|
| 170 Turkish documents | zstd‑19 + the same 256 KB text as dictionary: 493,195 | 379,163 | −23.1% |
| 600 short messages | zstd‑19 + a trained 256 KB dictionary: 16,809 | 7,833 | −53.4% |

**Honest notes**

- The built-in text is not a real document. It is random sentences generated from word and word-pair frequencies of the training set, plus hand-written Markdown skeletons; no sentence of any source was copied. It was chosen so that its licence is clean; real text did one point better on the tuning set.
- The built-in model is trained on 256 KiB on first use, so the first open takes about 0.8 s. The trained state is then cached (a plain and a capital-transformed file, about 40 MiB each, `~/.cache/efex`), and later opens take about 0.08 s on Linux and about 0.24 s on Windows. 3.3 adds two speed-ups: on Linux the big hash table sits in 2 MiB transparent huge pages, and the cache file is checked by a fast 4-lane 64-bit hash instead of CRC-32. Opening a small file went from 150 ms to 80 ms, and 1 MB of text runs about 10% faster. `EFEX_CACHE=off` disables the cache. A damaged cache file is ignored and the model is trained again.
- On large files the lead is still narrow (about 3%). The hash table now has 3 slots per input byte (1.5 in 3.2) and grows to 2^22 slots (2^20 in 3.2); parts with the built-in prior use 2^19 slots (2^17 in 3.2). A payload flag bit marks this, and old files decode unchanged. It gains 0.7–1.3% on small files and 0.8–1% on large ones; the cost is memory: decoding a 5 MB file with the default 4 threads uses about 550 MB.
- Rival speeds were not measured. These tables compare size only.
- The message test uses Tatoeba translation sentences, not real chat.
- Details, negative findings and limits are in [`EFEX31_EK.md`](EFEX31_EK.md) (Turkish).

## What is inside

- **CMX:** a mixer with 11 contexts. They cover words (with Turkish `İ/ı` folding), the field one line above, the column, a match model and binary record length. Two mixing layers and three SSE stages follow; the third is keyed by match length and the expected bit.
- **Capital transform (3.3):** in text parts a capital at the start of a word becomes `0x01` + its lower case, and a run of capitals becomes `0x02` + the lower-case run (ASCII, Latin-1, Ğ, Ş; İ/ı are left alone since their pairs depend on the language). "Ev" and "ev" then share contexts. The transform is exactly reversible; the decoder needs no length field and stops when the output reaches the original size. The encoder tries each text part both ways (above 64 KiB on three samples) and keeps the smaller: −0.3% on held-out data.
- **Planner:** cuts the file at 64 KiB boundaries and picks the smallest of raw, zstd, D1/D2 numeric delta and CMX for each part. The output is never larger than `zstd + 32 bytes`.
- **Installed model (codec 11; 8 in older files):** CMX pre-trained on Turkish text. The file carries the model's CRC and is refused if the model is missing. Codec 11 uses the dense table and, on text, the Markdown line context: −0.8% against codec 8 on the held-out documents.
- **Shared store (`-s folder`, codec 13, 3.3, experimental): retrieval-augmented compression.** Both ends keep the documents they exchanged in a folder, each under a 64-bit content id (`<16 hex>.doc`). The encoder retrieves up to 5 stored documents (1 MiB in all) whose word pairs cover the file best, warms the B2 model on them (most similar last) and codes the file; only the document ids go into the file (8 bytes each). `c` and `d` add the processed file to the store, so both stores grow alike and EFEX improves with use. Documents are named by content, so the two stores need not grow in the same order. If a document is missing, decoding is refused with its id. When references do not help, the planner keeps codec 12. For now it applies to files up to 256 KiB.

  On held-out data, in shuffled order and starting from an empty store, with every file decoded and checked against a separate store:

  | Set | No store | Shared store |
  |---|---:|---:|
  | 170 Turkish documents | 411,517 | **372,401** (−9.5%) |
  | 139 Markdown files | 759,393 | **575,338** (−24.2%)¹ |

  ¹ Measured with the earlier rule that a reference must share at least 2% of the word pairs. The current rule asks for one shared pair; Markdown was not measured again in full with it. In the research tool (`research/ragc.cpp`), zstd‑19 with the same memory gave 465,305 bytes on documents and 730,612 on Markdown; EFEX stays about 20–25% smaller. Parts of this idea (shared dictionaries across documents, choosing a dictionary per document) existed before; what is new here is warming a context-mixing coder on automatically retrieved documents.
- **Message mode (`efex mc` / `efex mx`):** every line is one message. Without a model file the built-in text is used.
  - *Fixed* (default): every message starts from the same immutable model, so losing or reordering a message never breaks the others.
  - *Adaptive* (`-k K`): every K messages both ends learn the messages they both hold, in the same order. In the library this is `Channel::learn`, called with the messages the receiver acknowledged; a lost message is never learnt, so the two models stay identical. Each record names its epoch by a tag of the CRC chain over the learnt messages, and records of another epoch are refused. Learning stops at 1 MiB.
  - Compact records: one mode/epoch byte and the payload. A `\n` coded at the end of the message takes the place of a length field.

  On 3,000 held-out test messages (118,651 bytes, one record per message):

  | Method | Bytes |
  |---|---:|
  | Brotli‑11 | 129,028 |
  | zstd‑19, magicless frames, built-in text (B2) as dictionary | 106,162 |
  | **EFEX, fixed, built-in text** | **50,427** |
  | zstd‑19, dictionary refreshed with the learnt messages every 50 | 93,931 |
  | **EFEX, `-k 50`, built-in text** | **36,519** |
  | zstd‑19, 64 KB message text as dictionary | 96,666 |
  | **EFEX, fixed, the same 64 KB text as model (`-m`)** | **36,778** |
  | **EFEX, `-k 50`, the same model** | **34,672** |

  On 679 out-of-domain messages: fixed 24,391, `-k 50` 20,633; zstd adapted the same way 41,596. Without a model file, `mc` uses the 256 KiB built-in B2 since 3.3 (−6.8% in fixed mode against B1); `mx` recognises older files made with B1 by the model id in the header.

  Encoding or decoding takes under 1 ms per message, because after each message the model returns to its start by copying back only the entries that message touched. The self-test compares the restored state with the base byte for byte. Memory is about 50 MB. The trained built-in model is cached.

  **Integrity:** message records carry no checksum. In testing, 11% of truncated compact records and 9% of single-bit errors decoded without an error to the wrong text. Integrity has to come from the transport: encrypt the file with `-r`/`-p`, or carry messages under authenticated encryption. The 7-bit epoch tag of a compact record catches records of an earlier epoch 127 times in 128. To be certain that both ends learnt the same messages, compare the 32-bit `chain` after `learn` in the acknowledgements.
  - `.efm` files written by the first 3.2 release (version 1) still decode.
- **Bounded reader:** checks CRCs, offsets, the window size and canonical termination. In testing, corrupted files were either rejected or still decoded correctly.
- **EFEX 3.0 compatibility:** files written with `-rev1` are byte-identical to the 3.0 Python reference.
- **Encryption:** the compressed file is placed inside a standard age v1 file. There is no home-made cryptography. On libsodium 1.0.23 it supports post-quantum hybrid keys (ML-KEM-768 + X25519, that is X-Wing through HPKE; the age 1.4 default), classic X25519 keys and scrypt passphrases. All 110 non-armored C2SP test vectors pass, including 18 hybrid ones. Files open both ways with the reference `age` 1.4 with either key type, and wrong keys, wrong passphrases and damaged files are rejected. Mixing hybrid and classic recipients in one file is refused, because it would undo the post-quantum protection.
- **Profiles:** `-mid` is a six-context model (codec 9), about twice as fast with 2–11% larger output. Files over 1 MiB are split by default into independent 1 MiB parts that decode in parallel; `-solid` turns this off. A Markdown line-kind context (heading, list, table column, code block) is used on text parts and gains 0.5% on small Markdown files.
- **Built-in prior (codec 12; codec 10 in older files):** 256 KiB of synthetic bilingual text (B2), stored zstd-compressed inside the binary (94 KB). It is generated from word and word-pair frequencies; no source sentence is copied, and the generator settings were chosen on the dev set. Parts up to 256 KiB start from a model warmed on it. No model file is needed. The 64 KiB B1 of 3.2 stays in the program so older files still open.
- **Long-range dedup (kind 3):** in files split into several parts, repeats longer than 64 bytes whose source lies in an earlier part become references. Parts still decode independently and in parallel; references are resolved at the end with memory copies. It runs on text parts only, because on binary record data it broke the alignment and cost ratio. On an 8 MB Markdown collection it went from 1,389,238 to 1,261,076 bytes (9.2% smaller). That file comes from the training set; the held-out 5 MB Markdown collection had few repeats and dedup did not trigger. `-nodedup` turns it off.

## Build and use

```bash
bash build.sh               # Linux / WSL; downloads zstd 1.5.7 and checks its SHA-256
bash tests/get_sodium.sh    # libsodium 1.0.23 for encryption, checked by SHA-256 (then run build.sh again)
powershell -File tests\get_sodium_windows.ps1   # libsodium 1.0.23 for encryption on Windows (checked by SHA-256)
build_windows.bat           # Windows, MSVC 2019 Build Tools; run bash build.sh first to fetch zstd
```

```bash
efex c in.md out.efx                    # compress; decodes again and checks before saving
efex d out.efx back.md                  # decompress
efex c -m model.efx in.txt out.efx      # with an installed model; decoding needs the same -m
efex c -s store in.md out.efx           # with a shared store; the other end: efex d -s store out.efx back.md
efex s store old/*.md                   # fill the store with the same documents on both ends
efex c -fast ...                        # zstd and D1/D2 only; fast to decode
efex c -mid ...                         # six-context model, about twice as fast
efex c -solid ...                       # one part: smallest output, no parallel decoding
efex keygen key.txt                     # post-quantum hybrid key (age1pq...); X25519 with -classic
efex c -r age1... in.md out.age         # compress and encrypt; decrypt with: efex d -i key.txt out.age back.md
efex c -p in.md out.age                 # passphrase (EFEX_PASSPHRASE, or asked on the terminal)
efex mc [-k 50] messages.txt messages.efm   # every line is a message; -k 50: learn every 50. Decode: efex mx messages.efm back.txt
efex b files...                         # benchmark; writes no files
```

The Turkish model is rebuilt from open data. Run `python corpus/fetch_tr.py`, then `corpus/split.py`, then `corpus/priors.py`, and package it with `efex c -fast models/mix_256k.txt models/tr_genel_256k.efx`. A `-fast` packed model opens in 16 ms; a CMX-packed one takes 1.3 s, but its unpacked text is cached after first use. The trained model state is cached too (tables up to 2^20 slots, about 70 MB), keyed by the model's length, CRC-32 and FNV-64. Opening a small document with the installed model thus drops from 2.0 s to 0.37 s. The text comes from Wikipedia, Wikisource and Tatoeba (CC BY-SA / CC BY), so attribution is required when you distribute a model.

## Tests

```bash
bash tests/run.sh                                                    # self test, truncation and bit flips, ASan/UBSan
python tests/compat.py reference/efex3.0 build/efex EFEX2_MIMARI.md   # 3.0 compatibility (EFEX2_MIMARI.md is not in this repo; supply it separately)
python tests/stats.py                                                # 95% confidence intervals
python tests/age_vectors.py <CCTV age/testdata> build/efex           # age test vectors
bash tests/age_interop.sh                                            # two-way test against the reference age
```

The 3.2 table fingerprints and golden vectors are identical under GCC x86‑64 and MSVC x86‑64. The 3.1 vectors were also verified on Clang ARM64 (QEMU); for 3.2 the ARM64 run could not be repeated because QEMU could not be installed on this machine.

## Not done yet

- age ASCII armor and the tagged recipients for hardware keys (`p256tag`, `mlkem768p256tag`).
- zstd-level speed. Context mixing predicts every bit in sequence, so tuning cannot get close; the approaches tried are in `EFEX31_EK.md` §9.
- Flutter/Rust bindings and measurements on real phones and ESP32.
- A 24-hour fuzzing run.

## Third-party

zstd 1.5.7 (BSD, fetched at build time). Rivals used only for measurement: Brotli, xz, PPMd (pyppmd), zpaq, kanzi. Test data: Silesia corpus, loghub, UCI datasets, Wikipedia/Wikisource, Tatoeba and public Markdown repositories. None of this data is stored in the repository.
