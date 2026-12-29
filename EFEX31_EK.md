# EFEX 3.1 / 3.2 — Çalışan sistem ve ölçüm eki

27 Aralık 2026 · 3.0-rc0 belgesinin devamı. Aksi yazılmadıkça sayılar i7-8650U dizüstünde, WSL/GCC 13 ile **ölçüldü**.

## 1. Sonuç

| Ayrılmış test kümesi | En iyi klasik | EFEX 3.1 | Fark |
|---|---:|---:|---:|
| 14 dosya (log, CSV, Silesia, Türkçe), dosya başına en iyi zstd-19 / Brotli-11 / xz-9e | 2.708.821 | 2.114.943 | **−%21,9** |
| 170 küçük Türkçe belge, modelsiz | belge başına en iyi | 507.302 | −%8,9 (%95 GA 6,7…10,5) |
| 170 küçük Türkçe belge, 72,6 KB'lık kurulu modelle | belge başına en iyi | 382.331 | **−%31,3** (GA 30,6…32,0) |
| Aynı belgeler, zstd-19 + **aynı** 256 KB metin sözlük | 493.195 | 382.331 | −%22,5 (GA 21,9…23,0) |
| 600 kısa mesaj, 256 KB model / eğitilmiş 256 KB zstd sözlüğü | 16.809 | 7.833 | **−%53,4** |
| 679 alan dışı cümle, aynı kıyas | 36.713 | 23.170 | −%36,9 |

EFEX2_MIMARI.md: 25.636 → **22.830** bayt, modelle 20.931. Kurulu modelin boyutu bu satırlara dahil değil (§5). Alan dışı cümlelerde genel metin karışımlı `mix_256k` modeli 21.155 bayt verdi; zstd sözlüğü o karışımla eğitilmediği için tabloya konmadı.

**Bedel.** Çözme yaklaşık 0,5 MB/sn, zstd 600–2.300 MB/sn. CM7 aynı makinede 0,6–1,3 MB/sn. 1 MiB dosya açılırken süreç belleği 76 MB. CMX sık açılan dosya için değil, arşiv ve dar bant içindir.

## 2. Ne eklendi

- **CMX (kodek 5).** 11 bağlam: derece 1, 2, 3, 4, 6; kelime ve kelime çifti (Türkçe `İ/i`, `I/ı` katlamalı); üst satırdaki alan; sütun + alan öneki; eşleşme modelinin beklediği bayt; seyrek bağlam. Her bağlam hem bit geçmişinden hem doğrudan sayaçtan tahmin verir. Üç ağırlık kümesi, ikinci katman karıştırıcı ve SSE. Kayan nokta ve GMP yok.
- **Kayıt boyu.** Kodlayıcı ikili veride satır uzunluğunu bulup yüke 2 baytla yazar. `sao` dev dosyasında 662.885 → 559.963 bayt.
- **Kodek 6/7** D1/D2 + CMX. **Kodek 8** kurulu Türkçe metinle başlatılmış CMX. Yük, metnin CRC-32'sini taşır; model yoksa veya farklıysa dosya reddedilir.
- **Kap revizyonu 2.** Başlık ve dizin 3.0 ile aynı; 5–8 kodekleri ve en çok 16 MiB parça. Revizyon 1 okunur ve bayt bayt aynı yazılır.
- **Mesaj kipi 3.** `03 ‖ model_id:u16le ‖ uzunluk varint ‖ yük`. Her mesaj aynı değişmez modelden başlar; kayıp veya sıra değişimi sonrakileri etkilemez. Kitaplık düzeyindedir, CLI komutu yok.
- **Sınırlı okuyucu.** CRC, ofset, parça boyu, zstd penceresi, LEB128 ve kanonik sonlandırma denetlenir.

## 3. Doğrulama

| Kontrol | Sonuç |
|---|---|
| 3.0 Python referansıyla rev1 karşılaştırması | 9 girdinin 9'u bayt bayt aynı, §1'deki boyutlar yeniden üretildi |
| Öz sınama (kesme, bit bozma, sınırlar, mesaj sırası) | 26.638 denetim, 0 hata; bir bölümü ASan + UBSan ile |
| GCC x86-64, MSVC x86-64, Clang ARM64 (QEMU) | Aynı tablo özetleri ve altın vektörler |

CMX altın vektörleri (uzunluk, CRC-32): boş `2, 41d912ff` · `abc` `5, 81f629ee` · `ff` `3, ff41d912` · 0…255 `253, 3f1314d7`.

Testlerin yakaladığı ve düzeltilen hatalar: model kopyasında eski tabloyu gösteren işaretçiler; CMX'in sona eklenen fazladan `00` baytını kabul etmesi.

## 4. Olumsuz ve düzeltici bulgular

1. **Ünlü uyumu bağlamı neredeyse işe yaramıyor.** Son arka-/ön-ünlü sınıfı ve ünsüz benzeşmesiyle soyutlanmış ek bağlamının dört biçimi Türkçe dev metinlerinde %0,1–0,2 kazandırdı. Eşik %2 idi, çıkarıldı. Derece ve kelime bağlamları bu bilgiyi zaten taşıyor. Bu, sözlüklü tam EKİN çözümleyicisinin sınandığı anlamına gelmez.
2. **Çınar-Z3 şimdilik yapılmamalı.** Z3'ten güçlü sayılabilecek 17.311 parametreli kayan noktalı GRU, modelsiz CMX'e %4,4 ekledi; fakat 21 KB'lık sıkıştırılmış metin modeli tek başına %6,8 verdi. Metin modelinin üstüne GRU katkısı %1,3, 200 bin parametreyle %2,4 — ikisi de %3 hedefinin altında. Sınır: tek tohum, CPU'da 5 dakika eğitim. Uzun GPU eğitimi sonucu değiştirebilir.
3. **Seçici testte hata yaptı.** Donmuş koşuda zstd ölçümüne güvenip CMX'i denemediği için OpenSSH 6.745, `num_power` 63.199 bayt çıktı. Artık CMX hep deneniyor: 4.376 ve 49.002. Bu düzeltme test sonuçları görüldükten sonra yapıldı. Düzeltmeden önceki toplam 2.131.509 bayt (−%21,3). `results/donmus_ozetler.txt` düzeltmeden önceki, `son_ozetler.txt` sonraki kaynaktır.
4. **D1/D2 gerçek kayıtlarda CMX'i geçemedi.** Tam aramada hiçbir gerçek dosyada kodek 6/7 kazanmadı. Yalnız hızlı profilde ve çok düzenli sayaçlarda anlamlı.
5. **Modelsiz küçük dosyada Brotli güçlü.** 100 Vikipedi belgesinde fark %1,7, güven aralığı −1,7…4,7; yani üstünlük kanıtlanmadı. 170 belgenin 95'inde en iyi klasik öndeydi. 56 baytlık başlık + dizin ve Brotli'nin yerleşik sözlüğü etkili.

## 5. Kurulu modelin gerçek maliyeti

| Model | Paket | Mesaj toplamı (600) | Ham iletiye göre başa baş |
|---|---:|---:|---:|
| `tr_mesaj_64k` | 18.764 | 8.720 | ≈ 760 mesaj |
| `tr_mesaj_256k` | 63.264 | 7.833 | ≈ 2.420 mesaj |

Modeller herkese açık Vikipedi, Vikikaynak ve Tatoeba metninden parçalardır. Dağıtmadan önce CC BY-SA ve CC BY atıf koşullarını karşıla.

## 6. Sınırlar

- Mesaj kümesi Tatoeba çeviri cümleleridir; kısa ve kalıplaşmıştır. Gerçek sohbet veya saha iletisi değildir. Alan dışı sonuç daha temkinli göstergedir.
- Eğitim/test ayrımı başlık ailesine göredir; aynı yazar iki tarafta da bulunabilir. Silesia ve `num_power` 1 MiB dilimle ölçüldü.
- paq8, cmix veya zpaq ile karşılaştırma yapılmadı. CMX bu ailenin bilinen tekniklerini kullanır; yenilik veya rekor iddiası yok.
- Şifreleme, age, Flutter ve gerçek ARM/ESP32 cihaz ölçümü yapılmadı. Kısa fuzz var, 24 saatlik fuzz yok. Kanal gizliliği için 3.0 §9 kuralları aynen geçerli.

## 7. Gece çalışması: eklenenler ve olumsuz bulgular

- **age v1 şifreleme** (`src/age.hpp`, libsodium): 92/92 C2SP vektörü; resmî age 1.4 ile anahtar ve parolada iki yönlü uyum. Hibrit ML-KEM anahtarları ve armor yok.
- **Kodek 9, CMX-hızlı:** 6 bağlam, tek ağırlık kümesi. Ayar kümesinde 2,0–2,2 kat hızlı; boyut tr_wikipedia'da +%2,5, birleşik Markdown'da +%11.
- **Markdown bağlamı:** CMX yükünün bayrak biti 11 ile açılır; bayrak 0 olan 3.1 dosyaları aynen çözülür. Küçük Markdown dosyalarında %0,5, toplamda %0,15 kazanç.
- **Ayrılmış Markdown testi** (139 dosya + 5 birleşik depo, 3.1 kodu dondurulmuşken): PPMd'ye göre −%1,3, zpaq -m5'e göre −%2,7; 139 dosyanın 62'sinde tek başına en iyi.
- **Olumsuz: uzun eşleşme kısayolu.** 16+ baytlık eşleşmede bağlamları atlayıp yalnız eşleşmeyle kodlamak loglarda boyutu %18–100 büyüttü (eşik 16–48). Kaldırıldı.
- **Olumsuz: bir bit önceden bellek çağırma.** Gürültü içinde fark yok; kaldırıldı. Darboğaz bellek değil hesaplama: 6 bağlamla bile bit başına ~300 döngü, lpaq ile aynı düzey.
- **Olumsuz: parçalara bölüp paralel açma (1 MiB içinde).** 256 KiB parçada 4 çekirdekle 2,4 kat hız, ama boyut +%9. Varsayılan yalnız 1 MiB üstünü böler.

## 9. EFEX 3.2 deneyleri

Ayar kararları `corpus/dev` üzerinde verildi; sonuçlar ayrılmış `corpus/test` kümesinden. Bu makinede deneyler sırasında başka bir program da CPU kullanıyordu; hızlar bu yüzden yalnız aynı anda yapılan ölçümler arasında karşılaştırılabilir.

**Tutanlar**

| Deney | Sonuç |
|---|---|
| Gömülü önbilgi (kodek 10): 64 KiB sentetik iki dilli metin, ≤ 256 KiB parçalar ısıtılmış modelden başlar | 139 Markdown: 836.429 → 773.620 (−%7,5), PPMd'ye göre −%8,7, dosya bazında 136/139 en iyi. 170 Türkçe belge: 507.543 → 436.880, PPMd'ye göre −%10,3, 168/170 en iyi |
| Sentetik metin, gerçek metne karşı (ayar kümesi, küçük dosyalar) | gerçek 64 KiB −%11,1, sentetik −%10,0. Markdown'da sentetik biraz daha iyi, Türkçede 1 puan geride |
| Gömülü metnin boyu (ayar kümesi) | 32 KiB −%9,2, 64 KiB −%11,1, 128 KiB −%12,6, 512 KiB −%14,6 (gerçek metinle). Eğitim süresi yüzünden 64 KiB seçildi |
| Durum önbelleği | küçük dosyada açma 0,69 s → 0,18 s. Bozuk önbellek reddedilip yeniden eğitildi |
| Metin testiyle Markdown bayrağı | her zaman açık bayrak ikili Silesia dosyalarında +%0,3–2,1 kaybettiriyordu; metin testiyle 14 dosyalık küme 2.120.498 → 2.115.570 |
| Mesaj komutu (`efex mc` / `mx`), gömülü metinle | ayrılmış 3000 mesaj (118.651 bayt): 63.062; başlıksız zstd‑19 + aynı metin sözlük 117.148, Brotli‑11 129.028. 64 KB mesaj modeliyle 46.475 (zstd + aynı metin 96.666). ASan altında 120 bozuk dosyada bellek hatası yok; 8'i sağlama toplamı olmadığı için hatasız açıldı |
| Mesaj kipinde günlüklü geri yükleme (yalnız dokunulan slotlar, eşleşme girdileri, karıştırıcı satırları ve SSE girdileri geri kopyalanır) ve gömülü mesaj modelinin önbelleği | mesaj başına kodlama + çözme 3,46 → 0,59 ms (5,9 kat), çıktı aynı (60.057 bayt). `efex mc` 3000 mesaj 10,07 → 2,31 s; tek mesajlık çağrı 0,39–0,57 → 0,13 s |
| Uyarlamalı mesaj kanalı (`-k`, `Channel`): kontrol noktalarında onaylanan mesajları öğrenen ortak model, CRC zinciri dönem etiketi, 16 MiB tablo, kompakt kayıt (1 bayt + `\n` sonlandırıcı) | 3000 mesaj: 63.062 → 54.086 (sabit) ve 37.363 (`-k 50`); uyarlanan zstd 93.931. Üst sınır her mesajdan sonra öğrenmek: aynı düzende −%1,4 daha. Kesik kompakt kayıtların %11'i, tek bit hatalarının %9'u yanlış metne açılıyor (sağlama toplamı yok; bütünlük taşıma katmanından) |
| Geniş karma tablosu (yük bayrağı bit 12, yalnız tablo boyunu değiştirdiğinde): 700 KB üstü parçalarda 2^22 slota kadar | ayar kümesi 4 MB: −%0,62 (varsayılan), −%1,75 (`-solid`). Ayrılmış test: 5 Markdown deposu 846.466 → 841.056, 14 dosya 2.115.570 → 2.107.886. 5 MB açma belleği yaklaşık 550 MB. Eski dosyalar aynen açılıyor, Windows ve Linux aynı çıktıyı veriyor |
| Yoğun karma tablosu: bayt başına 3 slot (CMX bayrak biti 13) ve gömülü önbilgide 2^19 slot (kodek 10 bayrak biti 12) | ayar: kodek 10 küçük dosyalar 2^17 → 2^19 −%1,71 (2^20 −%1,99). Ayrılmış test: 139 Markdown 773.620 → 768.012, 170 Türkçe belge 436.880 → 431.134, 5 Markdown deposu → 838.441, 14 dosya → 2.104.236. Küçük dosya açma 0,18 → 0,25 s (önbellek 12 → 37 MiB; CRC32 8'li dilimle hızlandırıldı) |
| Kodek 11: kurulu model, yoğun tablo ve metinde Markdown satır bağlamı | ayar: 102.659 → 101.745 (−%0,89). Ayrılmış 170 Türkçe belge, `-m tr_genel_256k`: 382.331 → 379.163 |
| Kurulu model önbelleği (eğitilmiş durum + açılmış model metni) | 11 KB belge `-m` ile açma 2,0 → 0,37 s; çıktı önbelleksiz yolla bayt bayt aynı. Bulunan eski hata: reddedilen önbellekten sonra model geçmişi 8 bayt büyük kuruluyordu, bu yüzden bir kez bozulan önbellek elle silinene kadar hep yeniden eğitiliyordu (doğruluğu etkilemiyordu); düzeltildi ve selftest'e eklendi |
| Üçüncü SSE: eşleşme uzunluğu × beklenen bit × kısmi bayt, son karışım 2:3:3:2 (CMX bayrak biti 14, CMXB/kodek 11 bayrak 8) | ayar −%0,15 (CMX tek başına, küçük dosya ortalaması −%1,0); ürün düzeyinde ayrılmış veride 139 Markdown 768.012 → 767.184, 170 belge 431.134 → 430.562, 19 büyük dosya 2.948.942 → 2.936.089 (−%0,44). Yaklaşık %3 yavaş. Eski dosyalar aynen açılıyor (69/69) |
| Dördüncü ağırlık kümesi (order-1 seçici, 4 tür) | en iyisi −%0,13, süre +%30. Benimsenmedi |
| Büyük harf dönüşümü (captx, yalnız kelime başı; CMX bayrak biti 15, kodek 10/11 bayrak 16) | önce tüm büyük harfler: Markdown'da kelime içi büyük harfler (`getElementById`) yüzünden +%0,44'e kadar kayıp; kelime başı varyantı kaybı kaldırdı. Gömülü önbilgi de dönüştürülünce ayrılmış veride (primebench) belge −%0,62, Markdown −%0,63. Ürün düzeyinde 139 Markdown 767.184 → 764.725, 170 belge 430.562 → 429.255, 19 büyük dosya 2.936.089 → 2.933.966; hiçbir büyük dosya %0,01'den fazla kötüleşmedi. Dönüştürülmüş uzunluk yazılmıyor: çözücü bayt bayt sayar (`captx::Count`), 1.000.000 rastgele girdide erken veya geç durma yok |
| Her mesajda öğrenen kanal (K = 1, 2, 5, 10, 20, 50) | 42.728 – 43.302 bayt arası; K=1 yalnız %1,3 daha iyi ama 6 kat yavaş. Tatoeba cümleleri birbirinden bağımsız olduğu için sıklık belirleyici değil |
| Gömülü önbilgi B2: 256 KiB sentetik (`synth_prior.py 256 _ 20000 0.35`), kodek 12, sabit 2^19 tablo | dev taraması (6 ayar, 40+40 dev belgesi ve 26 Markdown): B1'e göre belge −%4,1, Markdown −%1,0. Ayrılmış veride bir kez: belge 421.053 → 402.926 (primebench). Ürün düzeyinde 139 Markdown 764.725 → 759.393 (−%0,70), 170 belge 429.255 → 411.517 (−%4,13); dosya bazında en iyi 138/139 ve 169/170. Gerçek metin önbilgi (mix_256k) belgede −%12,5 ama Markdown'da +%6,5 ve gömülemez (lisans) |
| Mesaj kipinde B2 (`mc` varsayılanı) | ayrılmış 3000 mesaj: sabit 54.086 → 50.427, `-k 50` 37.363 → 36.519; alan dışı 679 mesaj: sabit 25.602 → 24.391, `-k 50` 21.465 → 20.633. B1 ile yapılmış `.efm` dosyaları açılıyor; eski sürüm yeni dosyayı "başka model" diye reddediyor |
| 512 KiB sentetik önbilgi | dev: belge 203.094 → 200.519 (−%1,3), Markdown değişmedi. Binary +95 KB ve iki kat eğitim süresi için şimdilik benimsenmedi |
| Büyük sayfa ayırıcısı (`HugeAlloc`, Linux THP) ve önbellekte CRC-32 yerine 64 bit hızlı özet | küçük dosya açma 150 → 80 ms (model kurma 25 → 10 ms, önbellek yükleme 55 → 15 ms, kopya 23 → 10 ms); 1 MB metin yaklaşık %10 hızlı. İlk sürümde ayırıcı küçük tablolarda 64 bayt hizalamayı bozuyordu ve `-O3` selftest'i çöktü; hizalı `operator new` ile düzeltildi |
| Trigram üreteçli önbilgi (6 kelimelik alıntı süzgeçli) | dev: belge 203.094 → 201.737–203.902, Markdown kötü. Benimsenmedi |
| Önbilginin sonuna sık kelime listesi | dev: belge −%1,6, Markdown +%0,9. Benimsenmedi |
| Paradigma denemesi 1, ortak evrilen hafıza (`research/docchain.cpp`): iki uç, paylaşılan her belgeden sonra aynı modeli eğitir | ayrılmış veri, karışık sıra: 170 belge 399.941 → 347.624 (−%13,1), 139 Markdown 752.976 → 561.850 (−%25,4); kazanç kullanıldıkça artıyor. Aynı hafızayla zstd-19: 465.305 ve 730.612, yani EFEX ondan %23–25 küçük kalıyor. zstd de bu yoldan −%11 ile −%24 kazandığı için fikir tek başına yeni değil (delta/sözlük ailesi) |
| Paradigma denemesi 2, getirmeyle güçlendirilmiş sıkıştırma (`research/ragc.cpp`): kodlayıcı ortak depodan kelime çifti örtüşmesi en yüksek k belgeyi seçer, 8 baytlık içerik adlarıyla bildirir, modeli onlarla ısıtır | k=5: belge −%10,0, Markdown −%25,3 (sıralı hafızaya eşit, ama sıradan ve kayıptan bağımsız, maliyeti k belgeyle sınırlı). Sıralı hafıza + k=3 getirme: Markdown −%26,7 (en iyi), belge −%12,0. İki web aramasında bağlam karıştırmalı bir kodlayıcıyı getirilen belgelerle koşullayan bir araç bulunamadı; belge başına önceden doldurulmuş sözlük seçimi ve ortak sözlükler ise patentlerde var |
| SENDROM (EFEX 4) S3: ortak değişimi örnek istemeden ilk paketten çözmek (`research/sendrom/s3x`) | ayrılmış 50 sentetik saha dosyası: tek kural 614 → 510, iki kural 736 → 510, bağımsız 3.328 → 591,5 bayt; 16 bitle temiz geçmiş 510 → 385,8. Aile dışı değişimlerde (iki alana yayılan kural, onaltılık harf) belgenin örnekli yöntemi 96–114 bayt daha ucuz. S2 metin kolu: 4,466 bit/bayt, EFEX 3.4 yan bilgisiz 2,230; metin kolu durdurulmalı |
| Ortak önekli paralel kodlama (`research/prefsplit.cpp`): her parçanın başı ortak bir öneke taşınır, önek seri kodlanır, parçalar onu görmüş modelin kopyasıyla paralel kodlanır | dev, 4 parça, 1 MB dosyalar: düz bölmenin kaybı (+%5–13) %20 önekle +%1,6–4,1'e iner; ama tek parça kodlamadan hâlâ büyük. 4 çekirdekte süre tek parçaya göre x1,4–2,6 hızlı (önek seri kodlandığı için düz bölmeden yavaş). Benimsenmedi: düz bölmeye göre küçük kazanç, tek parçaya göre kayıp |
| Huffman biçimli ikili ayrıştırma (`research/make_hmodel.py`, `research/hcmx.cpp`): bayt 8 bit yerine dosyanın sıklıklarından kurulan, en çok 8 derinlikli bir Huffman ağacıyla (kaçış yapraklı) kodlanır; bağlamlar, karıştırıcılar, SSE aynı | dev 6 dosya, 5,15 MB: bayt başına 3,7–5,3 karar; açma x1,56 hızlı (0,52 → 0,81 MB/s), ama boyut +%6,43 (+%2,4 CSV ile +%16,3 log arası). Benimsenmedi: oran kaybı hız kazancından ağır |
| Hız darboğazı analizi: hata küçükse karıştırıcıyı eğitmemek (`research/make_gmodel.py`, `gate.cpp`), tablo boyutu (`tbits.cpp`), aşama aşama kapatma (`make_ablate.py`, `ablate.cpp`) | Eğitim atlamak: x1,01–1,03 hız, oran ±%0,06. Tablo 128 MiB'den 256 KiB'ye (L2'ye sığar) inince hız değişmiyor (0,44–0,56 MB/s): darboğaz bellek değil. Aşama kapatma (ns/bit, toplam 227): slot güncelleme 74, slot arama 62, bağlam hesaplama 53, karıştırıcı 28, SSE 18; hepsi kapalıyken bile 70 kalıyor. Tek bir sıcak nokta yok; maliyet bit başına sıralı yapılan yaklaşık 25 küçük adıma yayılmış. Sonuç: ince ayarla 1,5–2 kattan fazlası beklenmemeli |
| Oran–hız sınırı (`research/frontier.cpp`, `tests/frontier_rivals.py`; dev 6 dosya, tek iş parçacığı açma) | CMX 0,41–0,63 MB/s en küçük çıktı. CMXF (6 bağlam) 0,80–1,21 MB/s, CMX'ten %3–61 büyük; PPMd6'yı (5,8–12,3 MB/s) 5 dosyada geçiyor, Dickens'ta 256.800'e 256.036 ile geçemiyor. zstd-19 465–1.135, Brotli-11 159–435, xz 46–188 MB/s. EFEX yalnız en iyi oran köşesinde önde; her hız düzeyinde önde değil |
| SYMIX: bayt düzeyinde geometrik karışım (`research/symix.cpp`). Her bağlam (sıra 1,2,3,4,6, kelime) 14 (bayt, sayım) çifti tutar; puan S(s) = ln p0(s) + Σ w·özellik, normalizasyon toplamı yalnız aday baytlar üzerinden kapalı biçimde hesaplanır, bayt başına tek adım; ağırlıklar tam log-kayıp gradyanıyla öğrenir. Yalnız ideal kod uzunluğu ölçüldü | İlk sürüm 1,6–4,5 MB/s ama CMX'ten %20–30 büyük. Dışlama terimi eklemek hiçbir şey değiştirmedi: normalizasyonda sadeleşiyor, model yapısı aynı kalıyor. En sık bayt özelliği ve 8 kat fazla ağırlık kümesiyle üç dosyada 753.850 bayt, yaklaşık 1 MB/s: PPMd6'dan (689.952) %9, CMXF'ten (653.380, aynı hız) %15 kötü. Benimsenmedi: CMXF bu yaklaşımdan her açıdan iyi |
| Hızlı katman: gömülü B2 başlangıç metni zstd-19'a sözlük olarak verilir (`tests/dict_tier.py`, ayrılmış test, bir kez) | 170 Türkçe belge: 525.614 bayt, 286 MB/s; Brotli-11 (556.563, 172 MB/s), xz ve düz zstd-19'u hem oranda hem hızda geçiyor, PPMd6 (487.108, 5 MB/s) oranda önde. 139 Markdown: 958.054, Brotli-11 (906.887) oranda önde. Yalnız Türkçe belgede, hız katmanında Brotli'yi geçiyor; genel bir üstünlük değil. Bilinen teknik (sözlüklü LZ) |
| Eğitilmiş zstd sözlüğü (`tests/dict_train.py`, `dict_train2.py`, `leak.py`; sözlük yalnız corpus/train'den, 256 KiB). Test kümesine iki kez bakıldı; ikinci bakıştan önce yöntem değişti (Markdown örnekleri eklendi) | Sızıntı: test metninin %0,8'i (32 baytlık parçalar) eğitimde de var, en kötü belge %74. %5'ten fazla örtüşen dosyalar çıkarılınca, 158 Türkçe belgede zstd-19 + Türkçe sözlük 461.624 bayt, 309 MB/s: PPMd6 (474.860, 4,7 MB/s), Brotli-11 (543.393, 174 MB/s) ve xz'yi oranda geçiyor; düz zstd-19 (572.729, 359 MB/s) dışında hepsinden hızlı. 124 temiz Markdown dosyasında Markdown sözlüğüyle 875.591: Brotli-11 (861.312) ve PPMd6 (802.533) oranda önde. EFEX CMX aynı belgelerde daha küçük, ama yavaş. Bilinen teknik; yeni olan yalnız ölçüm |
| Markdown için sözlük boyutu ve düzeyi, yalnız dev (`tests/dict_dev.py`; 26 dosya, 271.880 bayt) | Brotli-11 75.172, PPMd6 80.314. zstd + eğitilmiş sözlük: 256 KiB 77.701, 1 MiB 76.312, 2 MiB 76.253; düzey 22 boyutu değiştirmiyor; ham metin sözlüğü daha kötü (77.127–79.781). Markdown'da sözlüklü zstd Brotli'nin %1,4 gerisinde kalıyor; büyütmek yetmiyor. Benimsenmedi |
| Sözlüklü zstd ürüne kondu (kodek 14, `-m sözlük.zdict`, `corpus/make_zdict.py`) | Yük: sözlüğün CRC-32'si + zstd-19 çerçevesi; sözlüksüz, başka ya da bozuk sözlükle açma reddedilir. 170 test belgesi `efex c -fast -m` ile 481.237 bayt, hepsi doğru açıldı. Windows ve Linux aynı baytı üretiyor. Selftest 0 hata (6 tohum), 3.0 uyumu 9/9, age 110/110 |
| Markdown sözlüğünün eğitim seçenekleri, yalnız dev (`tests/dict_dev2.py`) | 1 MiB sözlük: fastCOVER 2/16/64 KiB parça 76.187 / 76.408 / 76.405; COVER k=1024 d=8 76.439; COVER eniyileme 77.160. Brotli-11 75.172 önde kalıyor |
| Dil modeliyle ideal kod uzunluğu (`research/llm_bits.py`, Qwen2.5-0.5B, Apache-2.0, işlemcide; kodlayıcı yok, yalnız −log2 p toplamı) | Dev örneği 158.516 bayt: model 18.970, EFEX (en iyisi, kurulu Türkçe modelle) 34.880 (−%46). Ama Dickens, Go wiki ve Vikipedi modelin eğitim verisinde olabilir (ezber). Modelin görmediği, eğitim tarihinden sonra yazılmış iki belge (`REPORT.md` ve `EFEX31_EK.md`'nin ilk 12.000 karakteri): 3.284'e karşı 4.332 (−%24) ve 2.713'e karşı 4.062 (−%33); PPMd6 5.111 / 4.908. Hız yaklaşık 0,25 KB/s, CMX'in yaklaşık 2.000'de biri. Gerçek kodlayıcı için kodlayıcı ve çözücünün bit bit aynı olasılığı hesaplaması gerekir; yapılmadı |
| Üretim için turbo kip (3.6; `-turbo`, `-level N`) | Ölçüm: 3.5'in hızlı kipi bile saniyede 0,4–0,8 MB sıkıştırıyordu, çünkü her parçada üç zstd-19 denemesi ve bütün dosya için ayrıca zstd-19 çalışıyordu. Turbo tek geçişte, çok çekirdekli zstd (en az bir işçiyle, böylece çıktı -j'den bağımsız) ya da sözlükle 1 MiB parçalar kullanıyor. Sözlük bir kez hazırlanıp sağlama toplamıyla birlikte saklanıyor (önceden her belgede 256 KiB sözlüğün CRC'si yeniden hesaplanıyordu: sözlüklü açma 34 → 125 MB/s); zstd bağlamları yeniden kullanılıyor. 11,5 MB karışık veri: 3.045.000 bayt, 157 MB/s sıkıştırma, 300 MB/s açma. 168 Türkçe belgede `-level 19 -m sözlük` 479.658 bayt (Brotli-11 554.397), 2,2 MB/s sıkıştırma. Yöntem zstd'nin kendisi; yenilik değil. Diğer kipler 3.5 ile bayt bayt aynı (46/46) |
| Yapısal veri için `-synth` (3.7, kodek 15) | Şemasız dönüşüm (CSV/TSV sütunları + tamsayı doğrusal tahmin, log şablonu, ikili kayıt alanları) + zstd. Dev'de tasarlandı, ayrılmış 12 test dosyasında bir kez ölçüldü: `-synth -level 19` 2.175.899 bayt, `-turbo -level 19` 2.451.669 (−%11,2); `num_power.csv` 113.841 → 75.629. Dev'de `num_air.csv`'de bağlam karıştırmayı %11 geçmişti (99.773 / 112.251), ama testteki `num_power.csv`'de bağlam karıştırma (56.863) daha küçük: genellenmedi. Görüntü kolu (sil_mr −%10 bağlam karıştırmaya göre), kelime ağacı uzmanı (test −%1,76, MiB başına 13–22 s ek süre) ve BWT tabanlı "Hawkes" modeli (bsc ile aynı seviye: tr_wikipedia 276.654 / 275.498, sil_osdb 272.480 / 259.942) araştırmada kaldı. Özel şifreleme kapları (vault, EFXO1) ürüne alınmadı; şifreleme age v1 |
| Dil modeli ile CMX karışımı (`research/llm_mix.py`, `research/cmxcost.cpp`, `research/extlab.cpp`; sonuçlar `results/llm_cmx_mix.txt`) | Aynı iki görülmemiş belgede, token sınırı bayrakları dahil: dil modeli tek başına 5.997 bayt. Bayt başına doğrusal karışım 5.965 (−%0,5). Dil modeli CMX karıştırıcısına ek girdi olarak verilince 6.769 (daha kötü; SSE katmanları CMX'e geri çekiyor). CMX'in son olasılığı ile dil modelini birleştiren son karıştırıcı 5.893 (dil modeline göre −%1,7, CMX'e göre −%30). Öğrenme hızı aynı iki belgede seçildi. Kazancın neredeyse tamamı dil modelinden geliyor; karışım küçük bir ek. Ürüne konmadı: hız yaklaşık 0,15 KB/s ve kayan noktalı olasılıklar makineler arasında bit bit aynı değil |
| Ortak depo ürüne kondu (kodek 13, `-s`, `efex s`) | ürün düzeyinde, karışık sıra, boş depodan: 170 belge 411.517 → 386.578 (%2 örtüşme eşiğiyle; 78 belgede hiç referans seçilmedi) → 372.401 (eşik bir ortak çifte indirilince, −%9,5); 139 Markdown 759.393 → 575.338 (−%24,2, %2 eşiğiyle). Her dosya ayrı depoyla açıldı, 0 hata, iki depo sonunda aynı. Gevşek eşikle Markdown ölçümü yavaş olduğu için yarıda bırakıldı |
| İ'yi kelime başında `0x04` + i yapmak | belgelerde −%0,01. Benimsenmedi |
| Karıştırıcıda satır başına öğrenme hızı | en iyisi −%0,15. Benimsenmedi |
| Uzun tekrar ayıklama (kind 3), yalnız metin parçalarında | 8 MB Markdown (eğitim kümesinden): bkz. README. Ayrılmış Silesia birleşiminde devreye girmiyor, ayrılmış 5 MB Markdown'da tekrar az |
| İki dilli kurulu model (`-m`, 256 KB) | 139 Markdown −%11,4 (modelsiz CMX'e göre), Türkçe belgelerde Türkçe modele göre +%5,4 |

**Tutmayanlar**

| Deney | Sonuç |
|---|---|
| EKİN tokenizer 2 (64k) ön dönüşüm, parça numarası 1–3 bayt | küçük Türkçe belgede −%15,6 ama kurulu modelin −%27,1'inin gerisinde; büyük dosyalarda +%11–24, İngilizce Markdown'da +%20. Bayt bağlamlarını bozuyor |
| EKİN-LM 150M + rANS (araştırma kodu `research/lmz.py`) | 5,3 KB Türkçe belge: 1.724 bayt; kurulu modelli CMX 1.447. Hız 32 bayt/sn. Kayıpsız geri dönüş doğrulandı ama hem daha büyük hem binlerce kat yavaş |
| BWT (libsais) + küçük bit karıştırıcı (`src/bwx.hpp`) | aynı anda ölçümde CMX'ten 6 kat, CMX-hızlı'dan 3 kat hızlı; boyut düzyazıda CMX-hızlı düzeyinde, Markdown'da %14 kötü (250 KB'a karşı 219 KB) |
| Isıtılmış karıştırıcı ağırlıkları tek başına | küçük dosyada −%2–3,8, toplamda −%0,6; gömülü önbilgi bunu kapsıyor |
| Parçaları önbilgiyle ısıtıp bölmek | 256 KiB parçada bölme kaybı %9,3 → %4,9; yeterli değil |
| Çatallanan model (parça i, ata parçanın bitiş durumundan başlar) | 1 MB dosyada yıldız düzeni kaybı %10 → %1,5–2, ama 8 MB'da omurga düzeninde bile +%7,5; biçime eklenmedi |
| Uzun tekrar ayıklama, her yerde | 4 MB karışık dosyada +%2,9, ikili Silesia birleşiminde +%1,8. Bu yüzden yalnız parçalar arası ve yalnız metin |
| Dolaylı bağlam (son 1–2 baytı izleyen baytların geçmişi), 12. bağlam olarak, 5 tür | ayar kümesinde 316.783 → 317.044–317.431 (+%0,08–0,20). Benimsenmedi |
| Slot dolgusunda 8 bitlik hızlı sayaçlar (bağlam başına üçüncü girdi) | toplam −%0,07, ortalama bit/bayt 2,5437 → 2,5517–2,5658 (küçük dosyalar kötüleşti) |
| Dosya başına öğrenme hızı seçimi (kodlayıcı arar, bayrağa yazar) | en iyi ayar dosya bazında seçilse bile toplam yalnız −%0,09 |
| 1 MiB parçaları gömülü metinle ısıtmak | Markdown ve Türkçede −%0,4–0,7, İngilizce düzyazı, log ve CSV'de +%0,25–0,72; toplam −%0,30 |
| Küçük hatada karıştırıcı eğitimini atlamak | eşik 2000'de kullanıcı CPU süresi 12,46 → 11,75 s (yaklaşık −%6, gürültü ±0,7 s), boyut +%0,03 |
| 4 yollu kova (2 yerine) | toplam −%0,14, kodlama yaklaşık %12 yavaş. Benimsenmedi |
| Yoğun tabloyla 12. bağlam (dolaylı, seyrek, alan + kelime) | en iyisi toplam −%0,10. Benimsenmedi; bağlam eklemek doymuş görünüyor |
| Sentetik mesaj önbilgisi (`corpus/synth_msg.py`, eğitim mesajlarının kelime çifti istatistiği) | 3000 mesaj sabit kipte 59.382 → 47.678, `-k 50` ile yalnız −%4, alan dışı mesajlarda etkisiz. Test ve eğitim mesajları aynı kaynaktan (Tatoeba) geldiği için gerçek sohbet kazancı belirsiz; ürüne konmadı |
| Daha küçük parçalarla paralel açma (`-part 256`, `-part 128`; `results/test_paralel.txt`) | 5 MB Markdown: 853.876 → 923.803 (+%8,2) ve 963.486 (+%12,8); açma 13,97 s → 10,42 s. Başka bir yük altında hız kazancı kaybı karşılamadı |
| PGO ve `-march=native` | 0,186 → 0,179 ve 0,184 MB/sn; fark yok |
| 128 KiB sentetik gömülü metin | 64 KiB'a göre yalnız −%0,9 daha; eğitim süresi iki kat. Benimsenmedi |

**Şifreleme:** age'in kuantum sonrası hibrit alıcısı (`mlkem768x25519`: X-Wing KEM, HKDF-SHA256, ChaCha20-Poly1305 ile HPKE temel kipi) libsodium 1.0.23 üzerine eklendi. libsodium paketi, yayımlanan minisign anahtarıyla `tests/minisign_verify.c` kullanılarak doğrulandı; indirme betiği SHA-256'yı sabitler. Sonuç: zırhsız 110 CCTV vektörü geçti (18'i hibrit), age 1.4 ile hibrit anahtarda iki yönlü uyum sağlandı ve karışık alıcılar reddediliyor. `efex keygen` artık varsayılan olarak hibrit anahtar üretir. Windows derlemesi de imzası doğrulanmış MSVC libsodium paketiyle şifrelemeyi içerir; aynı 110 vektörü geçer ve Linux ile resmî age dosyalarını iki yönde açar.

**Bulunan hata:** CMX-hızlı'da (kodek 9) `sel[1]` ve `sel[2]` boyu 1 olan diziye yazılıyordu (UBSan). Taşan değerler kullanılmadan önce yeniden yazıldığı için çıktı değişmiyordu; düzeltme sonrası kodek 9 dosyaları bayt bayt aynı kaldı.

## 10. Sonraki adım önerisi

1. Gerçek saha kaydı ve izinli mesaj örnekleriyle model üretip aynı testi yinele.
2. Tek parçalı dosyalar için kısa başlık (dizinsiz tür); küçük dosyada 23 bayt kazandırır.
3. Hız: bağlam başına bellek erişimini azaltan sürüm, ardından bağımsız parçalarla paralel çözme.
