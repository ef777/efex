# EFEX

**Türkçe** · [English](#english)

EFEX, kayıpsız bir sıkıştırıcıdır. Çekirdeği bağlam karıştırmaya (context mixing) dayanır. Yalnız tamsayı kullanır, C++20 ile yazıldı ve CPU'da çalışır. Türkçe metinler, Markdown belgeleri, log ve CSV gibi kayıt verileri için tasarlandı. Hedefi en küçük çıktıdır; hız ikinci plandadır.

> **Durum: araştırma prototipi (sürüm 3.1).** Sıkıştırma oranında ölçtüğümüz bütün rakiplerin önünde, ama güçlü bağlam karıştırıcılara karşı fark küçük. Hızda çok geride: açma yaklaşık 0,5 MB/sn (`-mid` ile yaklaşık 1 MB/sn), zstd'de yüzlerce MB/sn. Şifreleme standart **age v1** biçimindedir ve resmî age 1.4 ile iki yönde uyumludur. Dosya biçimi değişebilir.

## Sonuçlar

Bütün dosyalar ayar sırasında hiç kullanılmamış, ayrılmış test kümesinden geldi. Depolar ve belge aileleri eğitim ve test arasında bölünmedi. Tablodaki sayılar bayttır; küçük olan daha iyidir. Ölçümler i7-8650U üzerinde, tek iş parçacığıyla yapıldı.

| Küme | zstd‑19 | Brotli‑11 | xz‑9e | PPMd o6 | zpaq ‑m5 | kanzi ‑l9 | **EFEX** | En iyi rakibe göre |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 139 ayrı Markdown dosyası, 3,07 MB | 1.005.970 | 906.887 | 997.336 | 847.574 | 964.710 | 881.108 | **836.429** | −%1,3 |
| 5 birleşik Markdown deposu, 5,05 MB | 1.122.188 | 1.069.691 | 1.091.692 | 1.025.989 | 870.683 | 900.237 | **846.766** | −%2,7 |
| 14 dosya: log, CSV, Silesia, Türkçe Vikipedi; 12,3 MB | 2.980.901 | 2.759.113 | 2.722.856 | 2.516.183 | 2.167.612 | 2.181.879 | **2.114.943** | −%2,4 |

Kurulu bir Türkçe modelle (`-m`), kısa belge ve mesajlarda kazanç büyüyor. Modelin boyutu aşağıdaki sayılara dahil değil, çünkü bir kez kurulur.

| Küme | Kıyas | EFEX + model | Fark |
|---|---:|---:|---:|
| 170 Türkçe belge | zstd‑19 + aynı 256 KB metin sözlük: 493.195 | 382.331 | −%22,5 |
| 600 kısa mesaj | zstd‑19 + eğitilmiş 256 KB sözlük: 16.809 | 7.833 | −%53,4 |

**Dürüst notlar**

- 139 ayrı Markdown dosyasının yalnız 62'sinde EFEX tek başına en iyiydi. Toplamdaki öncülük %1,3 ile dar.
- Rakiplerin hızı ölçülmedi. Burada yalnız boyut karşılaştırılıyor.
- Mesaj testi Tatoeba çeviri cümleleriyle yapıldı, gerçek sohbetlerle değil.
- Ayrıntılar, olumsuz bulgular ve sınırlar: [`EFEX31_EK.md`](EFEX31_EK.md).

## Neler var?

- **CMX:** 11 bağlamlı karıştırıcı. Bağlamlar: kelime (Türkçe `İ/ı` katlamalı), üst satırdaki alan, sütun, eşleşme modeli ve ikili kayıt uzunluğu. Ardından iki katmanlı karıştırma ve SSE.
- **Planlayıcı:** dosyayı 64 KiB sınırlarında parçalar. Her parça için ham, zstd, D1/D2 sayı dönüşümü ve CMX arasından en küçüğünü seçer. Sonuç asla `zstd + 32 bayt`tan büyük olmaz.
- **Kurulu model (kodek 8):** Türkçe metinle önceden eğitilmiş CMX. Dosya, modelin CRC'sini taşır. Model eksikse açmayı reddeder.
- **Bağımsız mesaj kipi:** her mesaj aynı değişmez modelden başlar. Bir mesajın kaybolması veya sıranın değişmesi diğerlerini bozmaz.
- **Güvenli okuyucu:** CRC, ofset, pencere ve kanonik sonlandırma denetlenir. Testlerde bozuk dosyalar ya reddedildi ya da yine doğru çıktı verdi.
- **EFEX 3.0 uyumu:** `-rev1` ile üretilen dosyalar, 3.0 Python referansıyla bayt bayt aynıdır.
- **Şifreleme:** sıkıştırılmış dosya, standart bir age v1 dosyasının içine konur. Kendi kripto tasarımı yoktur: libsodium üzerinde X25519 anahtar ve scrypt parola kullanılır. 92 resmî C2SP test vektörü geçti. Resmî `age` ile her iki yönde açılıyor; yanlış anahtar, yanlış parola ve bozuk dosya reddediliyor.
- **Profiller:** `-mid` 6 bağlamlı modeldir (kodek 9); yaklaşık 2 kat hızlıdır, çıktısı %2–11 büyüktür. 1 MiB'den büyük dosyalar varsayılan olarak 1 MiB'lik bağımsız parçalara bölünür ve paralel açılır; `-solid` bunu kapatır. Markdown satır türü bağlamı (başlık, liste, tablo sütunu, kod bloğu) küçük Markdown dosyalarında %0,5 kazandırır.

## Derleme ve kullanım

```bash
bash build.sh               # Linux / WSL; zstd 1.5.7'yi indirip SHA-256 ile doğrular
bash tests/get_sodium.sh    # şifreleme için libsodium (sonra build.sh'yi yeniden çalıştırın)
build_windows.bat           # Windows, MSVC 2019 Build Tools; önce bash build.sh ile zstd'yi indirin
```

```bash
efex c girdi.md cikti.efx                    # sıkıştır; kaydetmeden önce geri açıp denetler
efex d cikti.efx geri.md                     # aç
efex c -m model.efx girdi.txt cikti.efx      # kurulu modelle; açarken de aynı -m gerekir
efex c -fast ...                             # yalnız zstd ve D1/D2; hızlı açılır
efex c -mid ...                              # 6 bağlamlı model, yaklaşık 2 kat hızlı
efex keygen anahtar.txt                      # X25519 anahtarı; ekrana açık anahtarı yazar
efex c -r age1... girdi.md cikti.age         # sıkıştır ve şifrele; açarken: efex d -i anahtar.txt cikti.age geri.md
efex c -p girdi.md cikti.age                 # parolayla (EFEX_PASSPHRASE ya da terminalden sorar)
efex b dosya...                              # ölçüm; dosya yazmaz
```

Türkçe model, açık veriden yeniden üretilir. Sırayla `python corpus/fetch_tr.py`, ardından `corpus/split.py`, ardından `corpus/priors.py` çalıştırılır ve sonra `efex c models/mix_256k.txt models/tr_genel_256k.efx` ile paketlenir. Veriler Vikipedi, Vikikaynak ve Tatoeba'dan gelir (CC BY-SA / CC BY); model dağıtılırken atıf gerekir.

## Testler

```bash
bash tests/run.sh                                                   # öz sınama, kesme ve bit bozma, ASan/UBSan
python tests/compat.py reference/efex3.0 build/efex EFEX2_MIMARI.md  # 3.0 uyumu (EFEX2_MIMARI.md bu depoda yok, ayrıca gerekir)
python tests/stats.py                                               # %95 güven aralıkları
python tests/age_vectors.py <CCTV age/testdata> build/efex          # age test vektörleri
bash tests/age_interop.sh                                           # resmî age ile iki yönlü deneme
```

Aynı tablo özetleri ve altın vektörler üç ortamda doğrulandı: GCC x86‑64, MSVC x86‑64 ve Clang ARM64 (QEMU).

## Yapılmayanlar

- Kuantum sonrası hibrit age anahtarları (ML-KEM-768 + X25519; age 1.4'ün varsayılanı) ve ASCII armor. Şimdilik klasik anahtar için `age-keygen -pq=false` kullanılmalı.
- Windows derlemesinde şifreleme (libsodium henüz yalnız Linux/WSL derlemesinde bağlı).
- Hızlı çözme profili ve parçaları paralel çözme.
- Flutter/Rust bağlantısı, gerçek telefon ve ESP32 ölçümleri.
- 24 saatlik fuzz testi.

---

<a name="english"></a>
# EFEX (English)

EFEX is a lossless compressor built on integer-only context mixing. It is written in C++20 and runs on the CPU. It is tuned for Turkish text, Markdown documents and record-like data such as logs and CSV. It aims for the smallest output and accepts low speed to get there.

> **Status: research prototype (version 3.1).** On compression ratio it is ahead of every compressor we measured, but only narrowly against strong context-mixing tools. It is much slower: about 0.5 MB/s to decompress (about 1 MB/s with `-mid`), against hundreds of MB/s for zstd. Encryption uses the standard **age v1** format and works both ways with the reference age 1.4. The file format may change.

## Results

Every file comes from a held-out test set that was never used for tuning. Repositories and document families were not split between training and test. Numbers are bytes, so smaller is better. Measured on an i7-8650U with a single thread.

| Set | zstd‑19 | Brotli‑11 | xz‑9e | PPMd o6 | zpaq ‑m5 | kanzi ‑l9 | **EFEX** | vs. best rival |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 139 separate Markdown files, 3.07 MB | 1,005,970 | 906,887 | 997,336 | 847,574 | 964,710 | 881,108 | **836,429** | −1.3% |
| 5 concatenated Markdown repositories, 5.05 MB | 1,122,188 | 1,069,691 | 1,091,692 | 1,025,989 | 870,683 | 900,237 | **846,766** | −2.7% |
| 14 files: logs, CSV, Silesia, Turkish Wikipedia; 12.3 MB | 2,980,901 | 2,759,113 | 2,722,856 | 2,516,183 | 2,167,612 | 2,181,879 | **2,114,943** | −2.4% |

With an installed Turkish model (`-m`), the gain grows on short documents and messages. The model's own size is not counted below, because it is installed once.

| Set | Baseline | EFEX + model | Difference |
|---|---:|---:|---:|
| 170 Turkish documents | zstd‑19 + the same 256 KB text as dictionary: 493,195 | 382,331 | −22.5% |
| 600 short messages | zstd‑19 + a trained 256 KB dictionary: 16,809 | 7,833 | −53.4% |

**Honest notes**

- EFEX was the single best compressor on only 62 of the 139 separate Markdown files. Its overall lead there is a narrow 1.3%.
- Rival speeds were not measured. These tables compare size only.
- The message test uses Tatoeba translation sentences, not real chat.
- Details, negative findings and limits are in [`EFEX31_EK.md`](EFEX31_EK.md) (Turkish).

## What is inside

- **CMX:** a mixer with 11 contexts. They cover words (with Turkish `İ/ı` folding), the field one line above, the column, a match model and binary record length. Two mixing layers and SSE follow.
- **Planner:** cuts the file at 64 KiB boundaries and picks the smallest of raw, zstd, D1/D2 numeric delta and CMX for each part. The output is never larger than `zstd + 32 bytes`.
- **Installed model (codec 8):** CMX pre-trained on Turkish text. The file carries the model's CRC and is refused if the model is missing.
- **Independent message mode:** every message starts from the same immutable model, so losing or reordering one message never breaks the others.
- **Bounded reader:** checks CRCs, offsets, the window size and canonical termination. In testing, corrupted files were either rejected or still decoded correctly.
- **EFEX 3.0 compatibility:** files written with `-rev1` are byte-identical to the 3.0 Python reference.
- **Encryption:** the compressed file is placed inside a standard age v1 file. There is no home-made cryptography: X25519 keys and scrypt passphrases are built on libsodium. All 92 C2SP test vectors pass. Files open both ways with the reference `age`, and wrong keys, wrong passphrases and damaged files are rejected.
- **Profiles:** `-mid` is a six-context model (codec 9), about twice as fast with 2–11% larger output. Files over 1 MiB are split by default into independent 1 MiB parts that decode in parallel; `-solid` turns this off. A Markdown line-kind context (heading, list, table column, code block) gains 0.5% on small Markdown files.

## Build and use

```bash
bash build.sh               # Linux / WSL; downloads zstd 1.5.7 and checks its SHA-256
bash tests/get_sodium.sh    # libsodium for encryption (then run build.sh again)
build_windows.bat           # Windows, MSVC 2019 Build Tools; run bash build.sh first to fetch zstd
```

```bash
efex c in.md out.efx                    # compress; decodes again and checks before saving
efex d out.efx back.md                  # decompress
efex c -m model.efx in.txt out.efx      # with an installed model; decoding needs the same -m
efex c -fast ...                        # zstd and D1/D2 only; fast to decode
efex c -mid ...                         # six-context model, about twice as fast
efex keygen key.txt                     # X25519 key; prints the public key
efex c -r age1... in.md out.age         # compress and encrypt; decrypt with: efex d -i key.txt out.age back.md
efex c -p in.md out.age                 # passphrase (EFEX_PASSPHRASE, or asked on the terminal)
efex b files...                         # benchmark; writes no files
```

The Turkish model is rebuilt from open data. Run `python corpus/fetch_tr.py`, then `corpus/split.py`, then `corpus/priors.py`, and package it with `efex c models/mix_256k.txt models/tr_genel_256k.efx`. The text comes from Wikipedia, Wikisource and Tatoeba (CC BY-SA / CC BY), so attribution is required when you distribute a model.

## Tests

```bash
bash tests/run.sh                                                    # self test, truncation and bit flips, ASan/UBSan
python tests/compat.py reference/efex3.0 build/efex EFEX2_MIMARI.md   # 3.0 compatibility (EFEX2_MIMARI.md is not in this repo; supply it separately)
python tests/stats.py                                                # 95% confidence intervals
python tests/age_vectors.py <CCTV age/testdata> build/efex           # age test vectors
bash tests/age_interop.sh                                            # two-way test against the reference age
```

The same table fingerprints and golden vectors were verified in three environments: GCC x86‑64, MSVC x86‑64 and Clang ARM64 (QEMU).

## Not done yet

- Post-quantum hybrid age keys (ML-KEM-768 + X25519, the age 1.4 default) and ASCII armor. For now, use `age-keygen -pq=false` for a classic key.
- Encryption in the Windows build (libsodium is linked only in the Linux/WSL build so far).
- A fast decoding profile and parallel decoding of parts.
- Flutter/Rust bindings and measurements on real phones and ESP32.
- A 24-hour fuzzing run.

## Third-party

zstd 1.5.7 (BSD, fetched at build time). Rivals used only for measurement: Brotli, xz, PPMd (pyppmd), zpaq, kanzi. Test data: Silesia corpus, loghub, UCI datasets, Wikipedia/Wikisource, Tatoeba and public Markdown repositories. None of this data is stored in the repository.
