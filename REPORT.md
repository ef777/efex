# EFEX 3.4 raporu / EFEX 3.4 report

**Türkçe** · [English](#english)

27 Aralık 2026.

## 1. Özet

- **Sıkıştırma oranı:** EFEX 3.4, ölçtüğümüz bütün sıkıştırıcılardan daha küçük çıktı veriyor.
  - Küçük Markdown ve Türkçe belgelerde en iyi rakipten %9–16 küçük.
  - Büyük dosyalarda zpaq'tan %3,4 küçük.
  - 3.1'e göre küçük belgelerde %8–19, büyük dosyalarda %1 daha iyi; 3.0'a göre belgelerde %16–22.
- **Hız:** zstd'nin çok gerisinde, yaklaşık 0,5 MB/sn.
- **Şifreleme:** standart age v1. Resmî test vektörlerinin hepsini geçiyor ve resmî age ile iki yönde açılıyor.
- **EFEX 4 / SENDROM incelemesi:** paket yeniden üretildi. Üstüne yazılan yeni alıcı, sentetik saha kayıtlarında belgenin yönteminden %17–82 daha az trafik harcıyor. Bu, genel bir sıkıştırma kazancı değil; yalnız alıcının kayıt şemasını bildiği durumda geçerli.
- **Çığır:** hiçbiri yeni bir paradigma değil. Ayrıntısı §5'te.

## 2. Sürüm sürüm

### Ne değişti?

| Sürüm | Commit | Başlıca değişiklik |
|---|---|---|
| 3.0 | (Python prototipi) | CM7: 7 bağlamlı çevrimiçi karıştırıcı, EFX3 kabı |
| 3.1 | `670bb8c`, `85aa68a` | CMX: C++20 tamsayı bağlam karıştırıcı; planlayıcı; age şifreleme; 6 bağlamlı hızlı model; Markdown bağlamı |
| 3.2 | `2eccffa` | 64 KiB gömülü sentetik başlangıç metni (B1, kodek 10); durum önbelleği; parçalar arası uzun tekrar ayıklama |
| 3.2 sonrası | `50e8e57` … `2bc8384` | Kuantum sonrası age anahtarı; mesaj kipi ve uyarlamalı kanal; büyük dosyalar için geniş tablo |
| 3.3 | `26cc275` … `6f33271` | Yoğun karma tabloları; kurulu model kodeği 11; üçüncü SSE aşaması; büyük harf dönüşümü; 256 KiB iki dilli gömülü metin (B2, kodek 12); büyük bellek sayfaları; ortak depo (kodek 13) |
| 3.4 | bu sürüm | Sıkıştırmada 3.3 ile aynı. Yeni: `efex version`, sürüm karşılaştırması, kurulu modeller ve lisans notu, SENDROM araştırması, yeniden yazılan README ve bu rapor |

### Ne kazandırdı?

Ölçüm düzeni şöyle:
- 3.1, 3.2 ve 3.4 `git worktree` ile ayrı ayrı derlendi.
- Hepsi aynı dosyalarla, aynı makinede (i7-8650U, WSL) ölçüldü.
- Her dosya sıkıştırılıp geri açıldı ve özgünüyle karşılaştırıldı; 993 ölçümün hepsi doğru çıktı.
- Ham sonuçlar `results/surumler_ham.txt` içinde.
- 3.0 sütunundaki sayılar 3.0'ın kendi ölçümleri; iki Faz 0 metninde 56 baytlık başlık dahil.

| Küme | Ham | 3.0 | 3.1 | 3.2 | **3.4** | 3.4 bit/bayt |
|---|---:|---:|---:|---:|---:|---:|
| 139 Markdown dosyası | 3.067.214 | — | 836.429 | 773.620 | **759.393** | 1,981 |
| 170 Türkçe belge | 1.584.096 | — | 507.302 | 436.880 | **411.517** | 2,078 |
| 5 birleşik Markdown deposu | 5.050.752 | — | 846.766 | 846.466 | **834.866** | 1,322 |
| 14 büyük dosya: log, CSV, Silesia, Vikipedi | 12.318.519 | — | 2.114.943 | 2.115.570 | **2.099.100** | 1,363 |
| EFEX 2 mimari belgesi | 71.827 | 25.636 | 22.830 | 21.729 | **21.027** | 2,342 |
| Düz yazı (Faz 0) | 29.422 | 10.461 | 9.587 | 8.519 | **8.201** | 2,230 |
| Teknik rapor (Faz 0) | 20.000 | 8.415 | 8.095 | 7.279 | **7.069** | 2,828 |

Değişimin kaynağı:
- **3.1 → 3.2:** küçük dosyalarda büyük kazanç (Markdown −%7,5, belge −%13,9). Kaynağı gömülü başlangıç metni. Büyük dosyalarda değişim yok.
- **3.2 → 3.4:** Markdown −%1,8, belge −%5,8, büyük dosyalar −%0,9. Kaynakları:
  - daha büyük ve iki dilli gömülü metin (B2);
  - yoğun tablolar;
  - üçüncü SSE aşaması;
  - büyük harf dönüşümü.
- **Büyük dosyalarda tavan:** bağlam ya da karıştırıcı eklemek artık %0,1–0,2 getiriyor (`EFEX31_EK.md` §9).

## 3. Rakiplerle

| Küme | zstd-19 | Brotli-11 | xz-9e | PPMd o6 | zpaq -m5 | kanzi -l9 | **EFEX 3.4** | En iyiye göre |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 139 Markdown | 1.005.970 | 906.887 | 997.336 | 847.574 | 964.710 | 881.108 | **759.393** | −%10,4 |
| 170 Türkçe belge | 586.931 | 556.563 | 599.128 | 487.108 | — | — | **411.517** | −%15,5 |
| 5 birleşik Markdown | 1.122.188 | 1.069.691 | 1.091.692 | 1.025.989 | 870.683 | 900.237 | **834.866** | −%4,1 |
| 14 büyük dosya | 2.980.901 | 2.759.113 | 2.722.856 | 2.516.183 | 2.167.612 | 2.181.879 | **2.099.100** | −%3,2 |
| EFEX 2 belgesi | 27.889 | 26.588 | 27.124 | 23.123 | — | — | **21.027** | −%9,1 |
| Düz yazı | 11.363 | 10.549 | 11.168 | 9.711 | — | — | **8.201** | −%15,5 |
| Teknik rapor | 9.015 | 8.151 | 8.884 | 7.998 | — | — | **7.069** | −%11,6 |

**Hız ve bellek:**
- Açma hızı yaklaşık 0,5 MB/sn; `-mid` ile yaklaşık 1 MB/sn.
- Küçük bir dosyanın açılması ilk seferde yaklaşık 0,8 sn sürüyor, sonra önbellek sayesinde Linux'ta 0,08 sn, Windows'ta 0,24 sn.
- 5 MB'lık bir dosyayı açmak yaklaşık 550 MB bellek kullanıyor.
- Rakiplerin hızı ölçülmedi.

**Adil kıyas notu:** küçük dosyalardaki büyük farkın kaynağı gömülü 256 KiB metin. zstd-19'a aynı metin sözlük olarak verildiğinde de EFEX Markdown'da %20,7, belgelerde %21,7 daha küçük.

## 4. EFEX 4 / SENDROM incelemesi

Girdiler: `research/sendrom/EFEX4_SENDROM_MIMARI.md` ve `research/sendrom/paket/`.

### 4.1 Yeniden üretim

| Kontrol | Sonuç |
|---|---|
| `demo.py` | 3.302 → 614 / 736 / 3.328 bayt, belgeyle aynı |
| `teach`, `independent`, `audit`, `replay`, `states` tabloları | satır sonu dışında bayt bayt aynı |
| `check.py` | 17/17. Bu araç kayıtlı tabloların iç tutarlılığını denetler, metin taramasını yeniden koşmaz |
| `s2.cpp` | WSL'de OpenSSL ve zlib başlığı yoktu; `research/sendrom/shim/` içinde SHA-256 (libsodium) ve CRC-32 uyum başlıkları yazıldı ve test vektörleriyle doğrulandı |

### 4.2 Bulgu: örnek istemeye gerek yok

Belgenin ana fikri: alıcı bir örnek kayıt ister ve ortak değişimi ondan öğrenir. Bilgi hesabı ise şunu gösteriyor:
- Kayıt başına etiket 24 bit; alıcının bilmediği kısım (sayaç, sıcaklık, durum) yalnız log₂1530 ≈ 10,6 bit. Kayıt başına yaklaşık 13 bit boşta kalıyor.
- Ortak bir 5 haneli değişim, bir kez ödenen yaklaşık 17 bit.
- Yani birkaç kaydın boştaki bitleri ortak değişimi zaten belirliyor.

Yeni alıcı `research/sendrom/s3x/joint.py` üç adımda çalışıyor:

1. **Ortak çözüm, trafik yok.** Açık kayıtların hepsinde aynı değişim aranır: bir rakam dizisinde en fazla 5 hanelik pencerede ortak kayma ya da ortak yeni değer. Rastlantı olasılığını 10⁻³'ün altında tutan eşiği geçen değişimler kabul edilir.
2. **Ek etiket baytı.** Açıklanamayan kayıtlar için ham kayıt yerine 2–3 ek etiket baytı istenir.
3. **Son çare:** ham kayıt ve belgedeki örnekten öğrenme.

Teslimden önce SHA-256 denetlenir. Tutmazsa önce bir baytlık ucuz denetim, o da yetmezse CRC onarımı, en sonda tam yeniden gönderim uygulanır.

Kod, ayrılmış küme koşulmadan önce donduruldu ve özetleri `frozen.sha256` dosyasında. 1.100 aktarımın hepsi bayt bayt doğrulandı. Belgenin koşulları, tohum 151–200, 50 aktarımın ortalama baytı:

| Koşul | Toplu istek | Belgenin yöntemi | **Yeni, 24 bit** | **Yeni, 16 bit** |
|---|---:|---:|---:|---:|
| Temiz geçmiş | 510 | 510 | 510 | **385,8** |
| Tek ortak kural | 3.302 | 614 | **510,2** | **396,7** |
| İki ortak kural | 3.302 | 736 | **510,2** | **408,2** |
| Bağımsız değişimler | 3.302 | 3.328 | **591,5** | **579,0** |

Yeni koşullar, tohum 201–250. Alıcı bunlar üzerinde hiç denenmedi:

| Koşul | Belgenin yöntemi | **Yeni, 24 bit** | Not |
|---|---:|---:|---|
| Başka alanlarda ortak kayma (P, D) | 614 | **510** | |
| Alıcıda aynı yanlış yer tutucu değer | 3.328 | **589,8** | |
| Karışık gruplar (12 + 8 + 5 ortak, 4 bağımsız) | 2.136,6 | **527,3** | |
| Eldeli aritmetik fark | 2.367,7 | **532,3** | |
| İki alana yayılan tek kural | **614** | 711,8 | ailenin dışında: belgenin yöntemi daha iyi |
| Onaltılık harf değişimi | **3.328** | 3.424 | ailenin dışında: belgenin yöntemi daha iyi |

### 4.3 Bu, EFEX'ten daha mı etkili?

Aynı sentetik saha dosyası (13.824 bayt), 10 tohum ortalaması:

| Yöntem | Bayt | Gönderici eski kayıtları biliyor mu? |
|---|---:|---|
| zstd-19 | 3.933 | — |
| EFEX 3.4, tek başına | 3.092 | — |
| EFEX 3.4, eski kayıtlar ortak depoda | 876–982 | evet |
| SENDROM, yeni alıcı | **386–592** | hayır |

Bu tür veride evet. Ama kazancın kaynağı, alıcının kayıt şemasını, değişken alanları ve değişim türlerini önceden bilmesi. Genel dosyalarda böyle bir bilgi yok; orada EFEX 3.4 kullanılmalı. İki uç da şemayı ve eski kayıtları biliyorsa, belgenin hesapladığı 276 baytlık tasarım daha da ucuz olur (çalıştırılmadı).

### 4.4 Metin kolu (S2)

| Yöntem | Düz yazı, bit/bayt | Rapor, bit/bayt |
|---|---:|---:|
| S2 ince profil, onarımlı (hazırlık metni yalnız alıcıda) | 4,466 | 5,767 |
| EFEX 3.4, yan bilgi yok | **2,230** | **2,828** |
| EFEX 3.4, hazırlık metni ortak depoda | 1,971 | 2,668 |

S2, yan bilgi kullandığı hâlde EFEX'in yaklaşık iki katı bit harcıyor. Metin kolunu durdurup araştırmayı saha kayıtlarında yoğunlaştırmayı öneriyorum.

## 5. Çığır açtık mı?

Hayır.
- **Sıkıştırma çekirdeği:** bilinen tekniklerin (bağlam karıştırma, SSE, gömülü sözlük, getirme) iyi ayarlanmış bir birleşimi.
- **Ortak depo:** belgeler arası ortak sözlük fikrinin, bağlam karıştırmalı bir kodlayıcıyla birleşimi.
- **SENDROM alıcısı:** Slepian–Wolf çözümünde ilişki parametresini veriden kestirmenin yapılandırılmış bir hâli.

Ölçülmüş ve tekrarlanabilir ilerleme var, yeni bir kuram yok.

## 6. Olumsuz sonuçlar (seçme)

| Deney | Sonuç |
|---|---|
| EKİN-LM 150M dil modeli | daha büyük çıktı ve saniyede 32 bayt |
| EKİN tokenizer | büyük dosyalarda %11–24 daha kötü |
| BWT ile hızlı yol | 3–6 kat hızlı, Markdown'da %14 daha kötü |
| 12. bağlam, 4. ağırlık kümesi, satıra göre öğrenme hızı | her biri en fazla −%0,15 |
| SENDROM alıcısı, aile dışı değişim | belgenin yönteminden 96–114 bayt daha pahalı |

Tam liste: `EFEX31_EK.md` §9.

## 7. Sınırlar ve sonraki adımlar

**Sınırlar:**
- Veriler açık kümelerden geliyor; SENDROM verisi sentetik.
- Ortak deponun Markdown sonucu, referans seçme eşiği gevşetilmeden önce ölçüldü.
- ARM64'te en son 3.1 doğrulandı.
- Depoda henüz bir lisans dosyası yok.

**En değerli sonraki adım:** gerçek veriyle ölçmek, yani gerçek saha kayıtları, gerçek mesajlar ve gerçek bir belge arşivi.

---

<a name="english"></a>
# EFEX 3.4 report (English)

27 December 2026.

## 1. Summary

- **Compression ratio:** EFEX 3.4 gives smaller output than every compressor we measured.
  - On small Markdown and Turkish documents it is 9–16% smaller than the best rival.
  - On large files it is 3.4% smaller than zpaq.
  - Against 3.1 it is 8–19% better on small documents and 1% better on large files; against 3.0, 16–22% better on documents.
- **Speed:** far behind zstd, about 0.5 MB/s.
- **Encryption:** standard age v1. It passes every official test vector and opens both ways with the reference age.
- **EFEX 4 / SENDROM review:** the package was reproduced. The new receiver built on it uses 17–82% less traffic than the package's method on synthetic field records. This is not a general compression gain; it holds only when the receiver knows the record schema.
- **Breakthrough:** none of this is a new paradigm. Details in §5.

## 2. Version by version

### What changed?

| Version | Commit | Main change |
|---|---|---|
| 3.0 | (Python prototype) | CM7: seven-context online mixer, EFX3 container |
| 3.1 | `670bb8c`, `85aa68a` | CMX: C++20 integer context mixer; planner; age encryption; six-context fast model; Markdown context |
| 3.2 | `2eccffa` | 64 KiB built-in synthetic starting text (B1, codec 10); state cache; long-repeat removal across parts |
| after 3.2 | `50e8e57` … `2bc8384` | Post-quantum age key; message mode and adaptive channel; wide table for large files |
| 3.3 | `26cc275` … `6f33271` | Dense hash tables; installed-model codec 11; third SSE stage; capital transform; 256 KiB bilingual built-in text (B2, codec 12); huge pages; shared store (codec 13) |
| 3.4 | this release | Same compression as 3.3. New: `efex version`, the version comparison, installed models with a licence note, the SENDROM research, the rewritten README and this report |

### What did it gain?

The measurement setup:
- 3.1, 3.2 and 3.4 were each built separately with `git worktree`.
- All of them were measured on the same files and the same machine (i7-8650U, WSL).
- Every file was compressed, decompressed and compared with the original; all 993 measurements were correct.
- Raw results are in `results/surumler_ham.txt`.
- The 3.0 column holds 3.0's own measurements; for the two phase-0 texts they include a 56-byte header.

| Set | Raw | 3.0 | 3.1 | 3.2 | **3.4** | 3.4 bits/byte |
|---|---:|---:|---:|---:|---:|---:|
| 139 Markdown files | 3,067,214 | — | 836,429 | 773,620 | **759,393** | 1.981 |
| 170 Turkish documents | 1,584,096 | — | 507,302 | 436,880 | **411,517** | 2.078 |
| 5 merged Markdown repositories | 5,050,752 | — | 846,766 | 846,466 | **834,866** | 1.322 |
| 14 large files: logs, CSV, Silesia, Wikipedia | 12,318,519 | — | 2,114,943 | 2,115,570 | **2,099,100** | 1.363 |
| EFEX 2 design document | 71,827 | 25,636 | 22,830 | 21,729 | **21,027** | 2.342 |
| Prose (phase 0) | 29,422 | 10,461 | 9,587 | 8,519 | **8,201** | 2.230 |
| Technical report (phase 0) | 20,000 | 8,415 | 8,095 | 7,279 | **7,069** | 2.828 |

Where the change came from:
- **3.1 → 3.2:** a large gain on small files (Markdown −7.5%, documents −13.9%), from the built-in starting text. No change on large files.
- **3.2 → 3.4:** Markdown −1.8%, documents −5.8%, large files −0.9%. The sources:
  - the larger, bilingual built-in text (B2);
  - dense tables;
  - the third SSE stage;
  - the capital transform.
- **A ceiling on large files:** adding contexts or mixers now gives only 0.1–0.2% (`EFEX31_EK.md` §9).

## 3. Against rivals

| Set | zstd-19 | Brotli-11 | xz-9e | PPMd o6 | zpaq -m5 | kanzi -l9 | **EFEX 3.4** | vs best |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 139 Markdown | 1,005,970 | 906,887 | 997,336 | 847,574 | 964,710 | 881,108 | **759,393** | −10.4% |
| 170 Turkish documents | 586,931 | 556,563 | 599,128 | 487,108 | — | — | **411,517** | −15.5% |
| 5 merged Markdown | 1,122,188 | 1,069,691 | 1,091,692 | 1,025,989 | 870,683 | 900,237 | **834,866** | −4.1% |
| 14 large files | 2,980,901 | 2,759,113 | 2,722,856 | 2,516,183 | 2,167,612 | 2,181,879 | **2,099,100** | −3.2% |
| EFEX 2 document | 27,889 | 26,588 | 27,124 | 23,123 | — | — | **21,027** | −9.1% |
| Prose | 11,363 | 10,549 | 11,168 | 9,711 | — | — | **8,201** | −15.5% |
| Technical report | 9,015 | 8,151 | 8,884 | 7,998 | — | — | **7,069** | −11.6% |

**Speed and memory:**
- Decoding runs at about 0.5 MB/s, or about 1 MB/s with `-mid`.
- Opening a small file takes about 0.8 s the first time, then 0.08 s on Linux and 0.24 s on Windows thanks to the cache.
- Decoding a 5 MB file uses about 550 MB of memory.
- The rivals' speed was not measured.

**Fair-comparison note:** the large lead on small files comes from the built-in 256 KiB text. When zstd-19 gets the same text as a dictionary, EFEX is still 20.7% smaller on Markdown and 21.7% smaller on documents.

## 4. EFEX 4 / SENDROM review

Inputs: `research/sendrom/EFEX4_SENDROM_MIMARI.md` and `research/sendrom/paket/`.

### 4.1 Reproduction

| Check | Result |
|---|---|
| `demo.py` | 3,302 → 614 / 736 / 3,328 bytes, as in the document |
| `teach`, `independent`, `audit`, `replay`, `states` tables | byte-identical apart from line endings |
| `check.py` | 17/17. This tool checks the stored tables for internal consistency; it does not rerun the text sweeps |
| `s2.cpp` | WSL had no OpenSSL or zlib headers; SHA-256 (libsodium) and CRC-32 shims in `research/sendrom/shim/` were written and checked against test vectors |

### 4.2 Finding: no example request is needed

The document's main idea: the receiver asks for one example record and learns the shared change from it. The information count shows more:
- A record's label is 24 bits, while the receiver's unknown part (meter, temperature, state) is only log₂1530 ≈ 10.6 bits. About 13 bits per record are spare.
- A shared five-digit change costs about 17 bits, paid once.
- So the spare bits of a few records already determine the shared change.

The new receiver, `research/sendrom/s3x/joint.py`, works in three steps:

1. **Joint solve, no traffic.** It searches all open records for the same change: a common shift or a common new value in a window of at most 5 digits of a digit run. A change is accepted only if it passes a threshold that keeps the chance of a false match below 10⁻³.
2. **More label bytes.** For records it cannot explain, it asks for 2–3 more label bytes instead of the raw record.
3. **Last resort:** the raw record and the document's example learning.

Before delivery the receiver checks SHA-256. If that fails, it tries a cheap one-byte check, then the CRC repair, and finally a full resend.

The code was frozen before the held-out runs, and its hashes are in `frozen.sha256`. All 1,100 transfers were verified byte for byte. The document's conditions, seeds 151–200, mean bytes over 50 transfers:

| Condition | Bulk request | Document's method | **New, 24 bits** | **New, 16 bits** |
|---|---:|---:|---:|---:|
| Clean history | 510 | 510 | 510 | **385.8** |
| One shared rule | 3,302 | 614 | **510.2** | **396.7** |
| Two shared rules | 3,302 | 736 | **510.2** | **408.2** |
| Independent changes | 3,302 | 3,328 | **591.5** | **579.0** |

New conditions, seeds 201–250. The receiver was never tried on them before:

| Condition | Document's method | **New, 24 bits** | Note |
|---|---:|---:|---|
| Shared shift in other fields (P, D) | 614 | **510** | |
| The same wrong placeholder at the receiver | 3,328 | **589.8** | |
| Mixed groups (12 + 8 + 5 shared, 4 independent) | 2,136.6 | **527.3** | |
| Arithmetic offset with carries | 2,367.7 | **532.3** | |
| One rule spanning two fields | **614** | 711.8 | outside the family: the document's method is better |
| A hex letter change | **3,328** | 3,424 | outside the family: the document's method is better |

### 4.3 Is this more effective than EFEX?

The same synthetic field file (13,824 bytes), mean over 10 seeds:

| Method | Bytes | Does the sender know the old records? |
|---|---:|---|
| zstd-19 | 3,933 | — |
| EFEX 3.4, alone | 3,092 | — |
| EFEX 3.4, old records in a shared store | 876–982 | yes |
| SENDROM, new receiver | **386–592** | no |

On this kind of data, yes. But the gain comes from the receiver knowing the record schema, the volatile fields and the kinds of change in advance. General files carry no such knowledge; use EFEX 3.4 for them. If both ends know the schema and the old records, the 276-byte design computed in the document would be cheaper still (not run).

### 4.4 Text arm (S2)

| Method | Prose, bits/byte | Report, bits/byte |
|---|---:|---:|
| S2 fine profile with repair (preparation text at the receiver only) | 4.466 | 5.767 |
| EFEX 3.4, no side information | **2.230** | **2.828** |
| EFEX 3.4, preparation text in a shared store | 1.971 | 2.668 |

S2 spends about twice the bits of EFEX even though it uses side information. I recommend stopping the text arm and focusing the research on field records.

## 5. Did we break new ground?

No.
- **Compression core:** a well-tuned combination of known techniques (context mixing, SSE, a built-in dictionary, retrieval).
- **Shared store:** the idea of a dictionary shared across documents, combined with a context-mixing coder.
- **SENDROM receiver:** a structured form of estimating the correlation parameter from the data in Slepian–Wolf decoding.

The progress is measured and reproducible; there is no new theory.

## 6. Negative results (selection)

| Experiment | Result |
|---|---|
| EKİN-LM 150M language model | larger output, at 32 bytes per second |
| EKİN tokenizer | 11–24% worse on large files |
| Fast path with BWT | 3–6 times faster, 14% worse on Markdown |
| 12th context, 4th weight set, per-row learning rate | at most −0.15% each |
| SENDROM receiver, change outside its family | 96–114 bytes more than the document's method |

Full list: `EFEX31_EK.md` §9 (Turkish).

## 7. Limits and next steps

**Limits:**
- The data comes from public sets; the SENDROM data is synthetic.
- The shared-store Markdown figure was measured before the reference-selection threshold was relaxed.
- ARM64 was last verified with 3.1.
- The repository has no licence file yet.

**The most valuable next step:** measuring on real data, meaning real field records, real messages and a real document archive.
