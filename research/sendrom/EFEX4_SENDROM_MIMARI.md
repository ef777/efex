# EFEX 4 | SENDROM 2

**Alıcıdaki bilgiye göre tamamlanan veri aktarımı**  
Araştırma taslağı · 27 Aralık 2026 · EFEX araştırma notu

> **Araştırma sorusu**  
> Bir cihazın gönderdiği ilk paket aynı kalırken alıcı, elindeki eski kayıtları ve yerel kuralları kullanarak ek veri ihtiyacını azaltabilir mi?

**En ilginç bulgu, tek bir kaydın başka 28 kaydı açıklayabilmesi.** Geçmişteki 29 kayıt aynı biçimde değişmişse alıcı bir örneği geri isteyip bu değişimi kalan kayıtlara uygulayabildi. Son 50 sentetik veri kümesinin her birinde tek örnek yetti. Toplu istemeye göre trafik **3.302 bayttan 614 bayta** indi. Değişimler bağımsızken yöntem 26 bayt fazladan harcadı. Deney ve olumsuz kontroller §6.5–6.6'da.

Ayrı bir deneyde aynı 488 baytlık paketi iki farklı alıcı yorumladı. Birincisi 29 saha kaydını yeniden istedi. İkincisi olası ekip değişikliklerini de hesaba kattı ve paketten 13.824 baytın tamamını geri üretti. Yanıt dahil maliyet **3.302 bayttan 510 bayta** düştü. Beklenmeyen değişikliği başka bir alana taşıdığımızda kazanç kayboldu.

Bu sonuç, alıcıdaki eski durum ve kural bilgisinin değerini gösteriyor. 13.824 baytlık genel bir dosyanın 488 baytta saklanabileceği anlamına gelmiyor. Eski kayıtlar ve kural tablosu alıcıda önceden mevcut. Test sentetik. Hiçbir sinir ağı eğitilmedi.

## 1. Hangi problemi çözmek istiyoruz?

EFEX 3'te iki uç aynı olasılık hesabını çalıştırıyor. SENDROM v1'de gönderici kısa bir doğrusal özet çıkarıyor, alıcı olası metinler arasında arama yapıyor. Bu belgede önerilen değişiklik **alıcının kendi verisini kullanarak yalnız eksik kısımları belirlemesi ve ilk paketi farklı modellerle tekrar değerlendirebilmesi**.

| Durum | Önerilen yöntem | Gerekçe |
|---|---|---|
| Yıllar sonra çevrimdışı açılacak tek arşiv | EFEX 3, CM7 veya zstd | Geri bildirim ve eski bir alıcı durumu gerektirmez. |
| Gönderici çok basit, alıcıda yalnız dil önbilgisi var | S2, çift yönlü ve kademeli metin aktarımı | Her zor bölge için ayrı ek bilgi istenebilir. |
| Alıcıda dosyanın eski veya kısmen kaymış sürümü var | S2, yerel sürüm eşleme | İlk paketten hangi eski parçanın işe yaradığını alıcı kestirir. |
| Alıcı iş emrini, sayacın geçmişini ve olası olayları biliyor | S3, kayıt adayları | Alıcı yalnız geçerli durum değişimlerini sınar. |
| İki taraf aynı şema ve eski sürümü biliyor | Sürüm farkı, alan kodlama veya sözlüklü zstd | Önceden paylaşılan bilgiyi doğrudan kullanmak çoğu durumda daha ucuzdur. |

**Terminoloji.** EFEX 4 bu belgenin önerdiği araştırma dalı. S2 ve S3 iki deney prototipi. Bunlar önceki `SDRM`, `SDRC` veya `EFX3` dosyalarıyla uyumlu biçimler değildir. Faz 0'ın K0 düz veri, K1 şifreli röle ve K2 geri bildirimli çalışma ayrımı korunuyor. Çalışan kod K0/K2 kapsamındaki yerel simülasyonlardır. K1, üretim ağı ve cihaz portu uygulanmadı.

**Okuma sırası.** Hızlı karar için §1.1 ve §6.5–6.6'yı oku. Matematiksel eleştiri §2'de, metin çekirdeği ve gerçek dosya ölçümleri §3–5'te. Sonraki araştırma ve uygulama planı §7–8'de. Yeniden üretim komutları §9'da.

### 1.1 En önemli sonuçlar

| Deney | Ölçülen sonuç | Karar |
|---|---|---|
| Özgün Faz 0 | 11 koşunun başarı, başarısızlık ve ilk fark konumları tekrarlandı. Üç normatif vektör de eşleşti. | Referansı koru. |
| Düz yazı, eski sürüm yok | Faz 0'da başarılı nominal 6,50. S2'de onarım ve ileri ve geri trafik dahil ortalama **4,466 bit/bayt**. | İlerleme var. 4,0 hedefi henüz geçilmedi. |
| Teknik rapor, eski sürüm yok | 7,00 nominalden onarımlı S2'de ortalama **5,767 bit/bayta**. | Serbest metin ve sayı karışımı güçlük yaratıyor. |
| Kaydırılmış yapay eski sürüm | S2 ile düz yazıda 2,249 ve raporda 3,019 bit/bayt. | Ayrı yan bilgi koşulu. Metin hedefini geçti diye sayılmaz. |
| Sentetik saha, önceki durum var | S3 ile 144 kayıtta 510 bayt, 0,295 bit/bayt. | Gerçek kayıtlarla sınanacak asıl ürün hipotezi. |
| Aynı paket, farklı alıcı modeli | Üç tohumda da 29 eski ekip bilgisinin tamamı ek aktarım olmadan düzeldi. | Modelin ilk paketten sonra geliştirilebilmesi ölçülebiliyor. |
| Aktarım sırasında ortak değişimi öğrenme | Son 50 sentetik örnekte tek ortak kural koşulunda 3.302 → 614 bayt. | Sonraki deneyde hangi kaydın isteneceğini öğren. |

**Maliyet tanımı.** `bpb = 8 × (ileri bayt + geri bayt) / özgün bayt`. S2 ve S3 başlıkları, bit yuvarlaması, doğrulama bilgisi, gönderilen ek katmanlar ve geri bildirim bu hesaba dahil. IP, radyo, güvenli oturum, kayıp, disk, enerji, sözlük ve önceki sürümü edinme bedelleri dahil değil. Birim, uygulama düzeyindeki aktarım maliyeti. Faz 0'daki `q` yalnız hedef denetim yoğunluğudur.

### 1.2 Ne kadar yeni?

Slepian–Wolf, yalnız alıcıda bulunan ilişkili bir kaynaktan yararlanmayı temellendiriyor [1]. Modelle kodu ayırmak [2], kademeli oran ve geri bildirim [3, 4], şifrelemeden sonra belirli koşullarda sıkıştırma [5] literatürde var. Dolayısıyla «model yalnız alıcıda», «röle anahtarsız çalışıyor» veya «daha fazla bit isteniyor» tek başına öncelik iddiası taşımaz.

**Yayın için sınanabilir katkı** aynı ilk paketi sabit tutup tek bir düzeltmenin kaç başka isteği önlediğini ölçmek ve aktarım sırasında en yararlı örneği seçmeyi öğrenmektir. Kaynak istatistiğini önceden bilmeden oran uyarlama da çalışılmıştır [9]. İkinci katkı, aynı kademeli metin ölçümlerini iki yönden okuyarak komşu parçalardan öğrenmenin ayrı ayrı ölçülmesidir. Hangi bileşimin özgün olduğuna karar vermek için daha kapsamlı önceki çalışma taraması gerekir.

---

## 2. SENDROM v1 incelemesi

### 2.1 Yeniden üretim ve veri ayrımı

Kaynaklar `SENDROM_MIMARI.md` ve `sendrom_faz0.zip`. ZIP içindeki C, kabuk ve Python kaynakları belgenin eklerindeki metinlerle eşleşiyor. Betik GCC 14.2.0, x86-64 üzerinde çalıştırıldı. Ek C için yazılan bağımsız Python kodu, üç örneğin denetim sayılarını, ilk ofsetlerini, seçilen maskelerini, tüm maske dizisinin FNV değerini ve bit paketlerini doğruladı.

| Girdi ve hazırlık metni | Bayt | P0 çapraz entropisi | Koşullu H½ ortalaması | Yeniden görülen sonuç |
|---|---:|---:|---:|---|
| `test_prose.md` + `prime2.md` | 29.422 | 2,478 | 5,059 | 6,50 iki tohumda geçti. 6,25'te ilk fark 20.179. |
| `chunk20k.md` + `prime_tr.md` | 20.000 | 3,333 | 5,224 | 7,00 geçti. 6,50'de ilk fark 4.521. |
| `iid_test.bin` + `iid_prime.bin` | 20.000 | 3,202 | 4,936 | 6,00 iki tohumda geçti. 5,50'de ilk fark 17.741. |

**Veri sızıntısı riski.** `prime_tr.md` içinde `test_prose.md` dosyasının tamamı sıfır tabanlı 19.903 ofsetinde yer alıyor. Özgün düz yazı deneyi `prime2.md` kullandığı için bu tespit o sonucu geçersiz kılmıyor. İki hazırlık metnini bir havuzda toplamak ise düz yazı testini kirletir.

Doğrudan kontrol için test dosyasındaki ayrık 32 baytlık tam parçaların hazırlık metninin herhangi bir yerinde bulunup bulunmadığına baktım. Düz yazı ve doğru sözlükte **18/919**, rapor ve doğru sözlükte **0/625**, düz yazı ve yanlış sözlükte **919/919** bulundu. Orijinal belgedeki rapor paydası farklı bir sayım kullanıyor. Yeni deneylerde ölçüm tanımını ve dosya özetlerini sakla.

### 2.2 Tasarımın düzeltilmesi gereken yerleri

| v1 bölümü | Sorun | Önerilen düzeltme |
|---|---|---|
| §2.2 | Sabit bir dil modeli ile örneğe özgü yan bilgi aynı şey sayılıyor. | Eğitilmiş önbilgi M ve o kayda ilişkin yerel veri Y ayrı girişlerdir. Aynı M ile Y var/yok karşılaştırması yap. |
| §3 ve §13 | İlk bölümde model değişince eski dosyaların açılacağı söyleniyor. Riskler bölümünde bunun garanti edilemeyeceği kabul ediliyor. | Biçimin okunabilmesi ile özgün dizinin bulunmasını ayır. Tek başına kurtarılabilir arşiv için tamamlayıcı veri sakla. |
| §5.2 | Tablodaki en küçük başarılı q, okuyucuda gerçek sınır izlenimi yaratabilir. | Sonuçları «denenen başarılı oran» olarak adlandır. Sabit bir test bütçesi, çoklu tohum ve başarısız örnek maliyeti kullan. |
| §5.4 | Özetteki kesin sınır ifadesi, aynı bölümde verilen ε=0 karşı örneğinden daha güçlü. | Tahmin sırası momentleri kuramını sınırlı genişlikte, uyarlanan gerçek kodun teoremi olarak kullanma [6]. |
| §5.5 ve `rmap` | Gerçek baytların şaşkınlığı ve çözücü modeli kullanılıyor. Gönderici bu bilgiye sahip değil. | Bu hesabı yalnız tanı deneyi olarak sakla. Gerçek protokol ek bilgiyi alıcıdan gelen bit eşlemiyle talep etsin. |
| §7.3 | 120 bitlik pencere tüm programın RAM ihtiyacı gibi anlaşılabilir. | Pencere, tohumlar, tablolar, kuyruk, gönderim tamponu ve yeniden gönderim kaynağını ayrı ölç. C prototipi maskeleri tahsis ediyor. |
| §7.4 | Tek yüksek skorlu yolu tutarak birleştirme, son doğrulamada ilk K farklı tam diziyi korumayabilir. | Aynı son bağlam için kaybedilen alternatifleri raporla. Yeni prototip tüm dosya yerine kısa parça içinde sınırlı geçmiş tutuyor. |
| §7.6 | C referansı yalnız en iyi tek çıktıyı özgün veriyle `memcmp` üzerinden karşılaştırıyor. | Bu bir laboratuvar testi. Gerçek alıcının girişine özgün veri verilmez. S2'de yerel denetim ve son bütünlük kontrolü ayrıldı. |
| §9–10 | Röle veriyi hemen siliyor, sonraki aşama ondan yeni katman bekliyor. | Onay veya süre sonuna kadar yeniden üretim kaynağını koru. Veri mevcut değilse bekleyen isteği açıkça sonlandır. |
| §10 ve `sweep` | q değişince üretilen eski satırlar değişebilir. İkili arama başarıyı monoton varsayıyor. | Tek bir sabit ölçüm dizisinden yalnız eksik bitleri ekle. Sabit genişlikte aramanın başarısı yine monoton olmak zorunda değil. |
| §12 | BWT, içerik inceleyen dönüşümler ve şifreli röle aynı kısıtlarla sunulmuş. | Gönderenin içeriğe eriştiği profil ile içeriği yorumlayamayan röleyi ayrı yeteneklerle tanımla. |

### 2.3 Teorik sınırların doğru okunması

n baytlık her olası girdiyi m bit ile temsil eden sabit uzunluklu bir göndericide `m < 8n` ise en az iki girdi aynı çıktıya gider. Model her ikisi için de aynı ve başka yan bilgi yoksa tek mesajla her zaman doğru geri dönüş mümkün değildir. Ek etiketler de gönderilen bitlerin parçasıdır. Özet uyuşmazlığı hatayı gösterebilir, eksik veriyi kendiliğinden oluşturmaz.

Sabit bir M için `H(X | M) = H(X)`. M kaynak dağılımını daha iyi tahmin etmeyi sağlayabilir. Her kayda ilişkin eski sürüm Y ise `H(X | Y)` değerini gerçekten azaltabilir. Örneğe göre değişen ve dosyayı zaten içeren bir sözlüğün bilgisi de maliyet hesabında yer almalıdır.

Arıkan'ın çalışması belirli varsayımlarda tahmin sırasının momentlerini Rényi entropisine bağlar. P0'ın doğru metin öneği boyunca verdiği tek adımlık H½ değerlerinin aritmetik ortalaması, bu metnin tüm koşullu dizi dağılımının Rényi entropisi olmak zorunda değildir. `q ≈ 1,3 × H½` ancak sınanacak bir başlangıç kuralıdır. Ayrıca `p^β` ile normalize etmeden tüm log skorları aynı pozitif β ile çarpmak sıralamayı değiştirmez. Bağlama göre yeniden normalleştirme ayrı bir deneydir.

**Gerçek maliyet örneği.** Faz 0 düz yazıda `floor((29422−15) × 6,5) + 15 × 8 = 191265` denetim biti üretir. Bu 23.909 paketlenmiş bayt eder. K0 taslağındaki en kısa alanlarla, sözlük ipucu olmadan hesaplanan 59 baytlık başlık eklenince 23.968 bayt ve 6,517 bit/bayt olur. Bu, biçimden yapılan hesaptır. Özgün C prototipi bu kabı diske yazmıyor. Aynı hesabın rapor sonucu 7,0244 bit/bayttır.

---

## 3. S2 tasarımı | Aynı parçayı iki uçtan okumak

**Çalışan prototip.** `s2.cpp` içindeki Tx yalnız girdi parçasını ve açık biçim parametrelerini alır. Dil modeli, sözlük, eski sürüm ve yerel kurallar Rx tarafındadır. Deney tüm rolleri aynı süreçte çalıştırır. Fiziksel olarak ayrılmış bir ağ servisi kurulmadı.

```mermaid
flowchart TD
    A["Gönderici parçayı sabit ölçümlere dönüştürür"] --> B["İlk bitler ve parça denetimleri"]
    B --> C["Alıcı yerel geçmişi ve komşuları seçer"]
    C --> D["Soldan ve sağdan aday üretir"]
    D --> E{"Parça denetimi geçti mi?"}
    E -->|Evet| F["Kabul edilen parçalarla modeli günceller"]
    F --> G{"Eksik parça var mı?"}
    E -->|Hayır| G
    G -->|Var| H["Aynı bitlerle bir kez daha dener"]
    H --> I["Kalan parçalar için ek bit ister"]
    I --> C
    G -->|Yok| J["Bütün çıktıyı doğrular"]
```

Şema kavramsaldır. Kod, yeni kabul edilen parça varsa ikinci yerel geçişi çalıştırır. Eksik parça kalmadıysa boş istek yerine son onay gönderir. Oran 8'e ulaştığında o parça doğrudan geri alınır.

### 3.1 İlk pakete nasıl iki okuma yönü verilir?

Bir parçada B bayt, yerel bağımlılık mesafesi w olsun. Parçanın iki yanındaki eksik konumlar sıfırdır. Her kaynak konumu i ve gecikme d için 8 bitlik tersinir doğrusal bir bayt dönüşümü `A[i,d]` sabit tohumdan üretilir. Çıktı B+w adet ölçüm baytıdır.

```text
i = 0 … B−1, d = 0 … w
y[i+d] ← y[i+d] XOR A[i,d](x[i])
```

Soldan ilerlerken `y[i]` içinde daha eski baytların katkısı bilinir. Sağdan ilerlerken `y[i+w]` içinde daha yeni baytların katkısı bilinir. İki kenardaki dönüşüm de tersinirdir. Bu yüzden o konumda k ölçüm biti biliniyorsa, öteki gereken komşular verildiğinde tam `2^(8−k)` yerel bayt seçeneği kalır. Bütün `y[0…B−1]` baytları gelmişse soldan tek geçişle kaynak tam olarak geri alınır. Son w ölçümün geri kalan bitlerine ihtiyaç kalmaz.

**Kodun kesin ayrıntıları.** Parça i için başlangıç durumu `seed XOR ((i+1) × 0xd1b54a32d192ed03 mod 2^64)`. `draw` yardımcı işlevi SplitMix64 kullanır. Kaynak konumu, sonra gecikme sırasıyla her dönüşümde sekiz birim vektörle başla. 64 kez iki farklı indisi `a=draw()%8` ve `b=(a+1+draw()%7)%8` yoluyla seçip `r[a] ^= r[b]` uygula. Bir baytın 1 bitlerine karşılık gelen r vektörlerini XOR'la. Bunlar sıkıştırma dönüşümleridir. Rastgele tohum sır değildir.

### 3.2 Kademeli aktarım

Gönderici y'yi bir kez belirler. Oran değişince y değişmez. `q8` hedef oranın sekiz katıdır. Ölçüm j için bilinen düşük bit sayısı aşağıdaki gibidir.

```text
k(j,q8) = floor((j+1) × q8 / 8) − floor(j × q8 / 8)
```

Prototip yalnız çift `q8` ve çift artış kullanır. Böylece 0,25 bit/bayt ızgarasında bir sonraki katman önceki düşük bitleri korur. Yeni sürümde 1/8 çözünürlüğe geçilecekse bu özellik yeniden kontrol edilmeli. Son adımda kuyruk ölçümlerinin daha önce iletilen bitleri maliyette kalır, yenileri gönderilmez.

**Tek bir ölçüm sırası sayesinde** sonraki turun bitleri öncekilere eklenir. Alıcı önceki arama geçmişini yeniden kullanmak zorunda değildir. Deneyde her katmanda arama tekrar başlıyor. Bu basitlik süreyi artırıyor.

### 3.3 Alıcının çalışma düzeni

1. Sözlükten ileri ve geri okunan iki ayrı, en çok beşinci dereceden bayt modeli hazırla. Görülmemiş bağlamda daha kısaya geri dön. Witten–Bell karışımına `0,004/256` düzgün dağılım payı ekle. Sayaçlar bu prototipte 32 bit. Önceki v1 P0 ayarlarıyla aynı model kullanılmadı.
2. Yerel bir eski sürüm varsa §5'teki konum eşlemesini yap. Önceki geçişte kabul edilmiş komşudan en çok beş bayt başlangıç bağlamı al.
3. Sol uçtan en iyi L kısmi metni sakla. Her adımda o ana kadar görülen ölçümler ile uyumlu baytları değerlendir. Tam adayda parça CRC'si ve gelen bütün gerekli ölçümler uyuşmalıdır.
4. Sol okuma sonuç vermediyse sağ uçtan ayrı modelle dene. O da başarısızsa yarı, dörtte bir ve dörtte üç noktalarında soldan gelen öneklerle sağdan gelen son ekleri birleştir. Sınırı geçen ölçümleri denetle. Sonra parça kontrolünü uygula.
5. Aynı geçişte adayları değerlendirirken modeli dondur. Kabul edilen parçaları artan sıra numarasıyla, ayrı bağlamlardan başlayarak öğret. Bir parça başarılı oldukça ötekiler için yeni bir eğitim örneği doğar.
6. Bu geçişte yeni kabul varsa başarısız parçaları aynı bitlerle bir kez daha dene. Yalnız kalanlara yeni bit iste. Tüm parçalardan sonra SHA-256 ile bütün dosyayı karşılaştır. Uyuşmazlıkta teslim etme.

**Sınır.** CRC denetimi geçen yanlış bir parça sonraki modeli geçici olarak yanıltabilir. Son bütünlük kontrolü böyle bir sonucu reddetmeye yarar. Onarım kapalıysa koşu başarısızdır. Onarım açıkken §4.1'deki ek tur uygulanır. Üretim tasarımında şüpheli güncellemeler geri alınmalı ve eksik veriye erişim korunmalıdır. Herhangi bir kriptografik kimlik doğrulama iddiası yoktur.

### 3.4 Uygulama düzeyinde bayt hesabı

| S2P1 alanı | Boyut | İçerik |
|---|---:|---|
| Sihir ve özgün uzunluk | 4 + 4 | `S2P1`, toplam bayt |
| Parça ve arama tanımı | 2 + 6 | B, w, başlangıç q8, artış, tam parça aralığı, kısa CRC bayrağı, sıfır |
| Tohum ve dosya özeti | 8 + 32 | Profilin açık tohumu ve SHA-256 |
| İlk tur | 4 + değişken | Tur numarası, her parça için bir yerel CRC ve ilk ölçüm bitleri |
| Sonraki tur | 4 + değişken | Tur numarası ve etkin parçaların yalnız yeni bitleri |
| Geri yanıt | 4 + ⌈etkin parça / 8⌉ | Tur numarası ve sırayla her etkin parça için istek biti |

Başlık 56 bayt. Sayılar küçük uçlu, bit paketleri düşük bit önce. Etkin parçalar önceki yanıttan türetilir. Her tur kendi son baytına yuvarlanır. Deneyde CRC-32 kullanılır. İnce adımlı varyantta onun düşük 24 biti kullanılır. Daha kısa denetim daha fazla yanlış aday riski getirir. Ağ üzerinde gerekli oturum, sıra kaybı onarımı ve taşıyıcı kimlik doğrulaması bu başlıkta yoktur.

**Bellek.** Bu araştırma C++ kodu ölçüm tablolarını kolay deney için saklar. B=96 ve w=4 için tek projeksiyonun ileri ve ters 256 girişli tabloları `96 × (5+2) × 256 = 172.032` bayt yer kaplar. Bu, cihazın yalnız 120 bit RAM ile çalıştığı anlamına gelmez. Düşük bellekli gönderici için ileri tablolar yerine sekiz sütunu sırayla üretmek, ölçüm akümülatörlerini tutmak ve eski parçayı yeniden okuyabilmek gerekir. Henüz ölçülmedi.

---

## 4. İki gerçek metindeki maliyet

Her satırda daha küçük sayı daha iyi. Önceki sürüm Y kullanılmadı. SENDROM için yalnız ilgili hazırlık metni var. Klasik yöntemler o metni kullanmıyor. EFEX 3'ün önceki C++ referansı aynı iki dosyayla tekrar çalıştırıldı. CM7 yüküne biçimindeki 56 bayt eklendi.

| Yöntem | Düz yazı, bit/bayt | Rapor, bit/bayt | Okuma biçimi |
|---|---:|---:|---|
| EFEX 3, CM7 | **2,844** | **3,366** | Bağımsız dosya |
| bzip2-9 | 2,965 | 3,604 | Bağımsız dosya |
| xz-9e | 3,037 | 3,554 | Bağımsız dosya |
| zstd-19 | 3,090 | 3,606 | Bağımsız dosya |
| Faz 0, başarılı nominal q | 6,500 | 7,000 | Başlık ve kuyruk hariç |
| S2 standart, 5 tohum | 5,256 | 6,570 | 5 tur, iki yön dahil |
| S2 derin, 3 tohum | 4,665 | 5,923 | 9 tur, iki yön dahil |
| S2 ince, onarımlı, 3 tohum | **4,466** | **5,767** | 15–17 ölçüm turu, gerektiğinde onarım |

**Doğru yorum.** S2'nin tek yönlü Faz 0'a göre daha az veri kullanmasında etkileşim de rol oynuyor. Bu iki satır eşit koşullu yöntem yarışı sayılamaz. Üstelik bir belgeyi birden fazla tohumla ölçmek bağımsız belgelerden oluşan bir test kümesi yaratmaz. Sonuçlar mühendislik deneyi düzeyinde.

### 4.1 Arama bütçesi

| Profil | B, w, L | Başlangıç ve artış | Denetim | Tohumlar | Düz yazı / rapor, ortalama saniye |
|---|---|---|---|---|---:|
| Standart | 96, 4, 32 | 3,0 ve 1,0 | 32 bit | 1…5 | 13,2 / 13,1 |
| Derin | 96, 2, 128 | 2,5 ve 0,5 | 32 bit | 6…8 | 73,8 / 75,8 |
| İnce | 96, 2, 192 | 2,5 ve 0,25 | 24 bit | 9…11 | 170,5 / 172,0 |

Zamanlar yerel simülasyonun tamamına aittir. x86-64 AMD EPYC 9V74 ortamı, GCC 14.2.0 ve `-O3 -march=native` kullanıldı. Birden fazla koşu aynı anda yürütüldü. İnce profil süreleri onarımın etkin olduğu çalıştırmadan alındı. Bu nedenle süreler yük altındaki örnek değerlerdir. Ağ bekleme süresi yoktur. Tek profil içinde bir aktarımın CPU süresi veya telefondaki hız için ayrı, izole ölçüm gerekir.

**Derin profilin ham sonuçları.** Düz yazıda 4,66508 / 4,66970 / 4,66100, raporda 5,88560 / 5,96480 / 5,91760. Faz 0'a göre nominal oran farkıyla düz yazıda yaklaşık %28,2 daha az bit kullanılıyor. Buna rağmen düz yazı için bağımsız CM7 çıktısı 10.461 bayt, S2 derin ortalama toplamı 17.158 bayt. Salt dosya sıkıştırmayı hedefliyorsan CM7 daha iyi seçim.

#### İnce profilde yakalanan hata ve onarım

İlk denemede 24 bitlik yerel kontrolden geçen hatalı parçalar yüzünden dosyaların **3/6'sı reddedildi**. Düz yazıda tohum 9, raporda 9 ve 10. Başarısız koşular `fine.csv` içinde olduğu gibi tutuldu. `repair.csv` aynı giriş ve tohumlarla onarım açıkken yapılan ikinci koşudur. Bu örnek sayısından genel bir hata olasılığı çıkarılamaz.

1. Son dosya özeti tutmazsa alıcı 4 baytla her parçanın eksik sekiz kontrol bitini ister. Gönderici 4 bayt ve M parça için M bayt döner.
2. Alıcı uyuşmayan konumları 4 bayt ve ⌈M/8⌉ baytlık haritayla bildirir. Gönderici 4 bayt ve seçilen parçaları döner. Dosya yeniden doğrulanır. Gerekirse tamamı tekrar istenir. Son onay 4 bayttır.
3. Her hatada yalnız bir tam boy parça geri istendi. Ek maliyet düz yazıda 411 ileri + 51 geri, raporda 313 ileri + 39 geri bayt. Bunlar iki ek istek ve yanıt çevrimi gerektirir. CSV'deki `rounds` yalnız ölçüm turlarını sayar.

| Belge | Tohum 9 | Tohum 10 | Tohum 11 | Başarılı son çıktı |
|---|---:|---:|---:|---:|
| Düz yazı | 4,55387 | 4,42227 | 4,42091 | 3/3 |
| Rapor | 5,80000 | 5,79240 | 5,70920 | 3/3 |

Tüm son çıktılar özgün dosyayla bayt bayt eşleşti. Düz yazı ortalaması 4,5 sınırının hemen altında, en kötü tohum üstünde. 4,0 hedefi açık. Düz yazıda ortalama 16.423,7 bayttan 4,0 için 14.711 bayta inmek gerekiyor. Aradaki fark 1.712,7 bayt. 307 parçanın ilk 24 bitlik kontrollerinin tamamı 921 bayt ediyor. Bunları sıfır maliyetle kaldırabilsek bile tek başına hedefe yetmezdi. **Asıl iş daha az ölçümle doğru adayı bulmak.**

### 4.2 Hangi parça işe yaradı?

Aynı B, w, L, başlangıç, artış ve tohum 1 ile tek tek deneyler yapıldı. Tekrarlanan geçiş yeni ağ biti almadan önce yapılır.

| Ayar | Düz yazı | Rapor |
|---|---:|---:|
| Yalnız soldan, her turdan sonra öğrenme | 5,711 | 7,125 |
| Soldan + sağdan | 5,539 | 6,966 |
| İki yön + parçaları ortada birleştirme | 5,491 | 6,921 |
| İki yön + birleştirme, model donuk | 5,457 | 6,963 |
| Soldan + yerel tekrar | 5,509 | 6,784 |
| İki yön + yerel tekrar | 5,351 | 6,592 |
| **İki yön + birleştirme + yerel tekrar** | **5,281** | **6,567** |

Standart profilde beş tohum boyunca 1.535 düz yazı parçasının 1.156'sı soldan, 285'i sağdan, 94'ü birleştirmeyle tamamlandı. Bunların 323'ü aynı veriyle yapılan ikinci geçişte açıldı. Son sayı önceki üç sınıfla kesişir. Raporda 1.045 parçanın 350'si ikinci geçişte açıldı. **En önemli gözlem, ek veri istemeden önce eldeki bilgiyi bir kez daha kullanmanın ölçülebilir katkısı.**

Tek tohumlu denemede öğrenme açılıp yerel tekrar kapatılınca düz yazıda donuk modelden biraz daha kötü sonuç alındı. Öğrenmenin her zaman yararlı olduğu varsayılmamalı. Tam tarama `variants.csv` ve `stress.csv` içinde.

### 4.3 Başlangıç sözlüğü yoksa

Düzgün dağılımla başlayan bir model hiçbir parçayı erken kabul edemezse sonraki tur için öğrenecek verisi de olmaz. Bunu çözmek için belirli aralıklarla tam gönderilen parçalar kullandım. Hangi parçaların tam gideceğini yalnız sıra numarası belirliyor.

| Önceden tam gönderilen parçalar | Düz yazı | Rapor |
|---|---:|---:|
| Yok | 8,719 | 8,734 |
| Her 32 parçadan 1'i | 6,363 | 6,811 |
| Her 16 parçadan 1'i | 6,168 | 6,655 |
| Her 8 parçadan 1'i | **6,041** | 6,510 |
| Her 4 parçadan 1'i | 6,179 | **6,487** |

Tohum 1, diğer ayarlar standart profil. Daha fazla tam parça her zaman daha iyi değil. Verilen raporda belge içinden öğrenmek, ilgisiz olabilecek ön hazırlık metninden daha iyi sonuç verebiliyor. Başlangıç sözlüğünün dağıtım maliyetini ölçmek bu yüzden önemli.

---

## 5. Önceki sürüm yalnız alıcıdaysa

**Kontrollü deney.** Gerçek dosyaları X olarak sabit tuttum. Her 16 baytlık grupta rastgele bir baytı farklı bir değere dönüştürerek yapay Y ürettim. İkinci koşulda Y'ye sekiz ayrı yerde dörder bayt ekledim. Bu gerçek bir Git geçmişi değildir. Yan bilgi miktarını denetleyebilmek için yapılmış bir deneydir.

Alıcı, her parçanın beklenen başlangıcının en çok 40 bayt sağını ve solunu dener. Her Y adayını aynı ölçüm düzeninden geçirir. Mevcut bitlerle eşleşen ölçüm baytlarını sayar. Düzgün rastgele eşleşme için referans puanı `b = Σ 2^(−k_j)` alır. En iyi puan `b + 0,30 × (B+w−b)` eşiğini geçerse ilgili adayın her uyuşan baytına +9 log₂ skor ekler. Bu bir sıralama sezgisidir. Bağımsızlık veya olasılık kalibrasyonu garantisi yoktur. Alıcı arama konumunu göndericiye bildirmez.

| Alıcıdaki veri | Düz yazı | Rapor | Deney sayısı |
|---|---:|---:|---:|
| Önceki sürüm yok | 5,688 | 7,155 | 1 |
| İlgisiz referans | 5,688 | 7,155 | 1 |
| Yalnız bayt değişimleri | 2,193 | 2,941 | 3 |
| Eklemeler var, hizalama kapalı | 5,115 | 6,573 | 1 |
| Eklemeler var, ±40 bayt hizalama | **2,249** | **3,019** | 3 |

Bu deneyde B=96, w=4, L=16, ilk oran 1,5, artış 1,0. Öğrenme var, aynı katmanda tekrar yok. Tohum hem Y üretimini hem ölçüm seçimini etkiliyor. Tohum 1'de aynı kaydırılmış Y ile hizalamayı açmak iki dosyada sırasıyla 5,115 → 2,252 ve 6,573 → 3,074 sonucunu verdi.

**Güçlü karşılaştırma.** Aynı kaydırılmış Y'yi göndericiye de verirsek zstd-19 ham sözlük modunda düz yazı için 2.799, rapor için 1.881 bayt kullandı. Aynı tohumda S2 toplamı 8.284 ve 7.685 bayt. Bu kullanımlarda iki taraf da eski sürümü tutabiliyorsa zstd daha iyi. S2'nin teknik değeri, göndericinin alıcının hangi eski sürümü tuttuğunu bilmesine gerek kalmaması.

**Daha ileri deney.** Gerçek sürüm geçmişinde eski ve yeni dosya çiftleri dondurulmalı. Ekleme, silme, taşınan paragraf ve yeni içerik ayrı raporlanmalı. Doğru sürümün hangisi olduğunu alıcıya söylemeden 1, 4 ve 16 belge arasından seçim yaptırılmalı. Sürüm arama süresi ve yanlış eşleşmeler de maliyete dahil edilmeli.

---

## 6. S3 | Bir dosyayı olası durum değişimleriyle açıklamak

Bir saha terminalinin akşam gönderdiği 144 satırın çoğu sabahki iş emirlerinde zaten bulunuyor. Tablet, merkezde hangi sürümün kaldığını bilmiyor. Her iki uca aynı modeli yüklemeden bu bilgiden nasıl yararlanırız?

**Bu bölümde üç farklı yeteneği ayrı ayrı sınadım.** Birincisi, alıcıda daha çok geçmiş olması. İkincisi, alıcıya sonradan daha iyi kurallar yüklenmesi. Üçüncüsü, aktarım sırasında tek bir örnek isteyerek yeni bir kural öğrenilmesi. Üçüncüsü EFEX için en çok araştırmaya değer yön.

### 6.1 İlk kontrol | Alıcı iki farklı kaynağı birleştirebilir mi?

`field.py` önce 144 adet 96 baytlık iş emri Y üretiyor. Daha sonra ayrı bir rastgele sayı akışıyla sayaç, sıcaklık ve durumu değiştirip X'i oluşturuyor. Y ile X arasındaki farklı bayt sayıları 835, 870 ve 826. Her X toplam 13.824 bayt. Bir hazırlık metni için ayrı tohum 982 kullanılıyor.

İlk kontrol **S2** ile yapıldı. B=96, w=4, L=16, başlangıç 1,0 ve artış 1,0. Her tohumda ilk **2.436 baytın** SHA-256 değeri alıcının dört halinde de eşleşti. Alıcı eksik parçayı yerel kaynaklardan seçiyor. A'da çift, B'de tek numaralı satırlar mevcut. Eksik kısımları sıfırlar dolduruyor.

| Alıcının önceden bildiği | Toplam ortalama bayt | Bit/bayt |
|---|---:|---:|
| Yalnız hazırlık metni | 8.626,7 | 4,992 |
| Hazırlık metni ve A | 6.423 | 3,717 |
| Hazırlık metni, A ve B ayrı kaynaklarda | 4.307 | 2,492 |
| Hazırlık metni ve tek parça Y | 4.307 | 2,492 |

İki eksik kaynak burada tam geçmişle aynı sonucu verdi. zstd-19 tek başına ortalama 3.937 bayt kullanıyor. Dolayısıyla S2 bu örnekte uygulama yapısını kullanmadan zstd'yi geçemedi. Bir sonraki deneyde göndericinin ölçüm biçimini de değiştiriyoruz. S2 ile S3 arasındaki farkın tamamını tek başına modele yükleyemeyiz.

### 6.2 Yeni ölçüm ve alıcı

S3, sabit uzunlukta kayıtlar için ayrı bir biçim. Gönderici 96 bayt sınırlarının nerede olduğunu ve paketin profilini biliyor. Hangi alanların değişebildiğini, kayıtların anlamını, eski değerleri ve alıcı modelini bilmiyor.

| S3P1 | Bayt | Tanım |
|---|---:|---|
| Başlık | 56 | Küçük uçlu `<4sIHBBQI32s>`. Sihir, X boyutu, satır boyu, etiket bayt sayısı, sürüm, tohum, ayrılmış sıfır, dosya özeti. |
| Kayıt ölçümleri | 432 | 144 × 3 bayt. Kısa varyantta 144 × 2 bayt. |
| İlk geri yanıt | 22 | 4 bayt tür ve 144 bit istek haritası. İstek yoksa ve bütünlük sağlanıyorsa onay görevi görür. |
| Seçili onarım | 4 + 96U | U adet çözülemeyen satır varsa sıra numarasına göre özgün satırları gönder. |
| Son geri yanıt | 4 | Onarım yapıldıysa onay veya tümünü iste. Tam tekrarın maliyeti de sayılır. |

`states.py` içinde i numaralı kayıt için Python `random.Random(seed*1000003+i)` ile sırayla 96 × 8 tane 24 bitlik sütun üretilir. Baytlar sırayla, içlerindeki bitler düşükten yükseğe ele alınır. Kaynakta 1 olan konumların sütunları XOR'lanır. Sonuç küçük uçlu üç bayt. Kısa varyant en düşük iki baytı kullanır. Bu üreteç deneyin tekrarlanabilmesi için seçildi. Başka dillere geçmeden önce üretim düzenini test vektörüyle sabitle.

**Alıcıdaki aday kümesi.** Bir önceki sayaç değerinin üzerine 1…30 ekle. Sıcaklık değişimini −8…+8 arasında tut. Durum için `OPEN`, `PLAN` ve `DONE` seçeneklerini kullan. Öteki baytları aynen koru. Her eski kayıt için 30 × 17 × 3 = **1.530 olası yeni kayıt** var. Sayıların başındaki sıfırlar, boşluklar ve satır sonu aynen geri gelmeli.

```text
her kayıt için
    eski kaydın ölçümünü bir kez hesapla
    her alandaki seçenek için yalnız değişen baytların etkisini hesapla
    etki tablolarını birleştirerek ölçüme uyan adayları say
    yalnız bir eşleşme bulunursa geçici sonuç olarak sakla
    sıfır veya birden çok eşleşme varsa kaydı işaretle
işaretli kayıtları tamamla
dosyanın tamamını doğrula
uyuşmuyorsa tam kaynağı iste veya teslimi reddet
```

Her 1.530 satırı baştan üretmeye gerek yok. Doğrusal özet sayesinde önceki satırın katkısını bir kez, 30 + 17 + 3 alan değişikliğini ayrı ayrı hesaplayıp kombinasyonları küçük tamsayılarla sınayabiliyoruz. Bu adım bayt başına arama maliyetini azaltma fikrinin ilk örneği.

**İdeal bir kontrol hesabı.** Gerçek kayıt K adayın içindeyse ve ölçüm sütunları ideal bağımsız düzgün örneklerse başka bir adayın da aynı m bit ile uyuşma olasılığı en fazla `(K−1) / 2^m`. Her sabit farklı aday için farklı olan en az bir sütun vardır. O sütun üzerinden eşitlik olasılığı `2^(−m)` olur. Adaylar için birleşim sınırı yeterlidir. K=1.530 ve m=24 iken kayıt başına yaklaşık 0,000091, 144 kayıt için en fazla 0,01313 çıkar. Bu hesap aday kümesinin ölçümden bağımsız kurulmasını gerektirir. Gerçek kaydın dışarıda kaldığı duruma, uyarlanan modelin tüm denemelerine veya kullanılan sözde rastgele üretece garanti sağlamaz.

### 6.3 Yan bilginin bozulma deneyi

`states.py` belirli sayıda eski kaydın ekip alanını `99` yapıyor. Temel kural ekip değişimi öngörmüyor. Her satır üç tohumda da aynı **24 bitlik** toplamı verdi.

| Eski ekip bilgisi hatalı kayıt | Geri istenen kayıt | Toplam bayt | Bit/bayt |
|---:|---:|---:|---:|
| 0 | 0 | **510** | **0,295** |
| 1 | 1 | 614 | 0,355 |
| 7 | 7 | 1.190 | 0,689 |
| 29 | 29 | 3.302 | 1,911 |
| 144 | 144 | 14.342 | 8,300 |

İlk paket 488 bayt. İstek yoksa toplam `488 + 22 = 510`. Bir veya daha fazla satır istenirse ve doğrulama başarılıysa toplam `518 + 96U`. 36 satır yeniden istendiğinde 3.974 bayta çıkılır. Bu, aynı X için bağımsız zstd ortalamasını geçer. Tam aktarımı başlatmadan önce belirsizliğin maliyetini kestirmek gerekiyor.

**Kısa etiketin bedeli.** Temiz geçmişle 16 bitlik ölçüm, üç tohumda 3, 1 ve 3 belirsiz satır bıraktı. Maliyet 662, 470 ve 662 bayt oldu. 144 satırın geçmişi hatalıyken 16 bitlik varyant üç kez de yanlış tekil adaylar kabul etti. Son denetim tam tekrar gerektirdi. Maliyet 16,110 / 16,054 / 15,999 bit/bayta çıktı. Bu yüzden bir aday kalmasını tek başına doğruluk kanıtı saymıyoruz.

**En güçlü karşılaştırmalar.** Y iki tarafa da verildiğinde zstd-19 sözlükle 697, 697 ve 732 bayt tüketti. İki uç Y'yi ve değişim kurallarını beraber biliyorsa 1.530 seçenek için 11 bitlik sıra numarası yeter. Bu, aynı başlık ve onay varsayımıyla `198 + 56 + 22 = 276` baytlık bir tasarım hesabı. Bu ikinci yöntem çalıştırılmadı. 510 baytın anlamı, göndericide bir önceki durumun bulunmaması koşuluna bağlı.

### 6.4 Göndericiye dönmeden alıcıyı değiştirmek

`replay.py` her tohum için **bir kez** 488 baytlık paket üretiyor. Aynı bellek nesnesini iki alıcıya veriyor. Burada eski ekip alanını başka bir geçerli ekip numarasına dönüştürdüm. İlk alıcı ekip değişmeyecek diye düşünüyor. İkincisi temel arama boş dönerse 49 olası ekibi hesaba katabiliyor. En geniş aday kümesi 1.530 × 49 = 74.970. İki alıcıya da aynı eski görünüm veriliyor.

| Geçmişteki değişiklik | İlk alıcı, toplam bayt | Genişletilmiş alıcı, toplam bayt | Sonuç |
|---|---:|---:|---|
| 7 ekip | 1.190 | 510 | Üçünde de ek kayıt isteği kalktı. |
| 29 ekip | 3.302 | 510 | Üçünde de ek kayıt isteği kalktı. |
| 144 ekip | 14.342 | 510 / 510 / 614 | Bir tohumda bir kayıt istendi. |
| 29 saha kodu | 3.302 | 3.302 | Ekip kuralı başka bir alanı düzeltemedi. |

29 ekipte iki alıcı arasında **2.792 bayt** fark oluştu. Bu fark daha önce aktarılmış baytları geri kazandırmaz. İkinci alıcıyı ek istek gönderilmeden çalıştırmak gerekir. Bu deney bir paketi çevrimdışı tekrar değerlendirme olanağını ölçüyor. Eşzamanlı çoklu yayın veya gerçek bir ağ bağlantısı kullanılmadı.

### 6.5 Asıl deney | Bir kayıt, başka kaç kaydı açıklayabilir?

Gün sonu aktarımında 29 kayıt çözülememiş olsun. Bunların hepsini istemeden önce birini seçiyoruz. O tek örnek, merkezdeki geçmişin hangi yönde eskidiğini gösterebilir. Böylece **her ek isteğin değeri, doğrudan getirdiği baytların yanında başka kaç isteği ortadan kaldırdığıyla ölçülür**.

`teach.py` önceki deneyin ilk paketini ve temel modelini kullanıyor. Alıcı sayaç, sıcaklık ve durum alanlarını zaten biliyor. Bozulan öteki alanın yeri, değişen kayıtların listesi, kaç ortak kural olduğu ve değerleri kendisine verilmedi. Alıcının önceden bildiği ek varsayım, sabit konumlardaki ondalık rakamların ortak bir kayma gösterebileceği.

1. Temel modelden sonra açıkta kalan kayıtların ilkini iste. Bu seçim henüz öğrenilmiş bir politika içermiyor.
2. Örneği eski haliyle karşılaştır. Üç değişken alanı dışarıda tut. Diğer değişmiş rakamlar için basamak başına `(yeni − eski) mod 10` hesapla. Elde edilen konumları ve farkları bir dönüşüm olarak sakla.
3. Bu dönüşümü yalnız açık kayıtlarda dene. Olası sayaç, sıcaklık ve durumları yeniden değerlendir. Gelen ilk ölçümle uyuşan tekil adayları geçici kabul et.
4. İlk örnek kendi dışında en az iki kaydı açıklıyorsa gerekirse ikinci örneği iste. İki örneği aşma. Kalan açıkları toplu al, bütün dosyayı doğrula. Dönüşümü başka müşteriye veya sonraki oturuma taşıma.

Deney üreteci beş basamaklı saha kodunu seçiyor. Bir koşulda 29 eski kayda tek bir basamak dönüşümü, ikincisinde iki farklı dönüşüm, üçüncüsünde her satıra bağımsız bir dönüşüm uyguluyor. Her tohumda durumların tamamına aynı ilk paket veriliyor. On tohum, dört koşul, iki yöntem, toplam 80 aktarım. İlk üç paketin özeti §6.4 ile de eşleşiyor.

| Bozulan geçmiş | Hepsini iste | Örnekle öğren, ortalama | Tohumlara göre dağılım |
|---|---:|---:|---|
| 29 kayıt, tek ortak kural | 3.302 B | **626,2 B** | 9 kez 614 B, 1 kez 736 B |
| 29 kayıt, iki ortak kural | 3.302 B | **882,6 B** | 9 kez 736 B, 1 kez 2.202 B |
| 29 kayıt, bağımsız değişimler | **3.302 B** | 3.328 B | 10 kez 26 B ek maliyet |
| 144 kayıt, tek ortak kural | 14.342 B | **626,2 B** | 9 kez 614 B, 1 kez 736 B |

**Neden 614 bayt?** Gönderici 488 baytla başlıyor. Alıcı 22 baytla tek kayıt istiyor. Gönderici 4 bayt başlık ve 96 bayt veri yolluyor. Alıcı 4 baytla tamamlandığını bildiriyor. Böylece 10 denemenin 9'unda **bir örnek, kendisi dışında 28 kaydı** açıklıyor. Bağımsız değişimlerde aynı strateji bir tur fazladan gerektiriyor. Bu durumda ek 22 baytlık istek ve 4 baytlık yanıt başlığı kayıp.

Bu sonuçlar ortak kural varsayımıyla tasarlanmış sentetik düzene ait. Önceden belirlenmiş bir dönüşüm ailesinin parametrelerini bir örnekten çıkarıyoruz. Serbest biçimli bir dil öğrenimi, gerçek saha başarısı veya bilinmeyen her türlü dönüşümü bulma iddiası yok. Sekizinci tohumda iki kural koşulu için toplam 17 kaydın yeniden istenmesi, ilk açık kaydı seçmenin zayıflığını gösteriyor.


### 6.6 Yeni veriyle kontrol ve pahalı bir istisna

İlk deneylerde aynı tohum numarası hem veri üretiminde hem ölçüm seçiminde kullanıldı. Alıcı test üretecini çağırmasa da bu bağı ortadan kaldırmak önemli. Bu kez bütün paketler için ölçüm tohumunu **3.141.592.653** olarak sabitledim. Veriler yeni 101…150 ve 151…200 tohumlarından geldi. Aynı tohum içindeki iki politika ilk paketin aynısını kullanıyor.

**İlk 50 veri kümesi.** Tek ortak kuralda 49 kez bir örnek yetti. 128 numaralı tohumda asıl kayıt temel aday listesinde yoktu. Yanlış bir aday ölçümle uyuştuğu için 29 sorundan yalnızca 28'i açık olarak görüldü. Bir örnek bunların 27'sini açıkladı. Son dosya kontrolü yanlış geçici kabulü buldu ve tam tekrar gerekti. O tek aktarım **14.446 bayt** tuttu. Bu hatayı sayınca ilk 50 ortalaması 890,64 bayt oldu.

**Düzeltme.** S2 onarımındaki fikri S3'e taşıdım. Son dosya kontrolü tutmazsa doğrudan tam tekrar istemeden önce 144 satırın her biri için CRC-32'nin düşük bir baytını al. Uyuşmayan satırları iste ve tekrar doğrula. Hâlâ uyuşmazsa tüm dosyayı al. Bu kontrol yalnız hata yerini kestirmek içindir. 128 numaralı örnekte tek satır saptandı. İleri 248, geri 26 ek baytla **614 + 274 = 888 bayt** yeterli oldu. İlk 50'deki iyileşme, sorunu gördükten sonra yapılan düzeltmenin geriye dönük ölçümüdür.

**Sonraki 50 veri kümesi.** Onarımı değiştirmeden 151…200 tohumlarına geçtim. Aşağıdaki her hücre 50 aktarımın ortalama bayt maliyetidir. Her koşulda geçmişteki 29 kaydın saha kodu bozuldu.

| Koşul | İlk 50, toplu / örnek | İlk 50, onarımla toplu / örnek | Yeni 50, onarımla toplu / örnek |
|---|---:|---:|---:|
| Tek ortak kural | 3.576,72 / 890,64 | 3.305,56 / 619,48 | **3.302 / 614** |
| İki ortak kural | 3.576,72 / 1.012,64 | 3.305,56 / 741,48 | **3.302 / 736** |
| Bağımsız değişimler | 3.302 / 3.328 | 3.302 / 3.328 | **3.302 / 3.328** |

Yeni 50'de tek ortak kural için 50 kez 1, iki kural için 50 kez 2 kayıt istendi. Toplu istemeye göre sırasıyla **%81,4** ve **%77,7** daha az uygulama trafiği oluştu. Bağımsız değişimlerde **%0,8 fazla** trafik ve bir ek tur gerekti. Yeni grupta tam tekrar veya yerel kontrol tetiklenmedi. Dolayısıyla yerel kontrolün nadir olaylardaki yararı için gözlem hâlâ sınırlı.

**Bu neyi ölçüyor?** Aynı S3 paketinden sonra iki farklı onarım kararının farkını. Yüzdeler ham metin, zstd veya EFEX 3 karşısında sıkıştırma üstünlüğü göstermiyor. Yeni tohumlar aynı sentetik üreticiyi kullanıyor. Görülmemiş cihaz şeması ve gerçek müşteri verisi için başarı henüz bilinmiyor.

---

## 7. Önerilen EFEX 4 mimarisi | Hangi örneği istemeliyiz?

**Bundan sonrası araştırma önerisi.** §6.5'te ilk eksik kaydı seçtik. Gerçek bir akışta bir telefonda uygulama sürümü değişmiş, başka bir ekip farklı bölgeye atanmış, üçüncü grupta her sensör bağımsız bozuntuya uğramış olabilir. İlk iki grupta bir örneğin değeri yüksek olabilir. Üçüncü grupta tek tek istemek gereksiz bekleme yaratır.

Alıcı dört eylem arasında karar verebilmeli. Daha fazla yerel hesap yapabilir, mevcut ölçümün eksik bitlerini isteyebilir, seçtiği bir kaydı örnek alabilir veya kalanları toplu isteyebilir. Yeni araştırma sorusu, bu dört seçeneğin **beklenen toplam maliyetini** doğru karşılaştırabilmek.

```mermaid
flowchart TD
    A["İlk paket ve alıcının geçmişi"] --> B["Geçerli durum adayları"]
    B --> C{"Bütün çıktı doğrulandı mı?"}
    C -->|Evet| D["Onayla ve teslim et"]
    C -->|Hayır| E["Açık kayıtları ve maliyeti değerlendir"]
    E --> F{"Hangi eylem daha ucuz?"}
    F --> G["Yerel modeli genişlet"]
    F --> H["Ek ölçüm iste"]
    F --> I["Öğretici bir kayıt iste"]
    F --> J["Kalanları toplu al"]
    I --> K["Geçici dönüşüm öğren"]
    K --> B
    G --> B
    H --> B
    J --> L{"Son doğrulama"}
    L -->|Başarılı| D
    L -->|Başarısız| M["Tam tekrar veya açık hata"]
```

### 7.1 Karar hesabı

Bir örnek için gözlenen kazanç `gᵢ = önceki açık sayısı − sonraki açık sayısı − 1` olsun. 1 çıkarıyoruz çünkü istenen kaydın kendisi zaten geri geldi. 96 baytlık kayıtları toplu tamamlamaya kıyasla örnek isteğinin ek bir tura yol açtığı durumda ek sabit gider 26 bayt. Örnek tek başına tüm açıkları kapatırsa bu ek gider sıfır.

```text
tahmini_net_kazanç(i) =
    96 × E[gᵢ]
  − 26 × P(bir istek daha gerekir)
  − beklenen ek tam tekrar baytları
  − zaman ve enerji için seçilen maliyet
```

Bu formül §6.5'in sabit boyutlu mesajları için tek adımlık karar yaklaşımıdır. Başka bir örnek seçilirse durum yeniden değerlendirilir. Ek tur kesin, zaman ve tekrar cezası sıfırsa `E[gᵢ] > 26/96 ≈ 0,271` yeterlidir. Örneğin %5 olasılıkla 28 başka kaydı açabilen bir isteğin beklenen brüt kazancı 134,4 bayttır. Ağ gecikmesi veya model maliyeti bu kararı değiştirebilir. Sabit bayt karşılığı belirlenemiyorsa gecikme ve enerji için ayrı üst sınır kullan.

**Karar için izinli girdiler.** Alıcıdaki eski kayıt, gerçek zamanlı erişilebilen cihaz ve uygulama sürümü, önceki onaylar, aday sayısı, hangi alan olasılıklarının tükendiği, son turda çözülen komşu oranı ve kalan zaman. Gerçek X, bozulan alanların etiketi, örnek üreticisinin gizli tohumu, sonraki tur sonuçları ve gelecekteki durum yasak. Kullanılan ölçüm tohumu ise pakette zaten açık.

### 7.2 İlk sürümde sinir ağına gerek yok

| Sıra | Politika | İspatlaması gereken |
|---|---|---|
| P0 | Tüm açıkları tek seferde al. | Basit maliyet referansı. |
| P1 | İlk açığı iste, §6.5 kuralını uygula. | Ortak değişimin faydasını göster. |
| P2 | Açıkları bilinen uygulama sürümü, cihaz ailesi ve hata belirtisine göre gruplandır. En büyük gruptan temsili kayıt seç. | Ucuz seçim, ilk veya rastgele kaydı geçiyor mu? |
| P3 | Eşit zaman bütçesinde ek ölçüm, örnek ve toplu tamamlama maliyetlerini doğrulama verisinden kestir. | Gruplama belirsizken gereksiz istekleri önlüyor mu? |
| P4 | ÇINAR ile geçiş adayları ve örneğin beklenen faydasını tahmin et. | Küçük tablo ve ağaç modellerinden daha az toplam bayt veya gecikme sağlıyor mu? |

**Yeni kritik kontrol.** Yalnız bir kayıt istemek, o kaydın yalnızca değişebilecek 5 baytını istemekten pahalı olabilir. Ek bir prototipte alıcı, şemayı göndericiye öğretmeden bayt aralığı ve kayıt sırasını bildirsin. İstek ofseti, uzunluk ve yeni tur maliyeti dahil sayılsın. Bilinmeyen alanı seçmek için gereken bilgi mevcut değilse bu yönteme gerçek alanı deney üretecinden verme.

### 7.3 ÇINAR'ı nereye eklerdim?

ÇINAR'ın önerilen görevi, geçmişi ve bugünkü belirsizliği okuyarak **hangi geçişlerin denenmeye değer olduğunu ve hangi örneğin fayda sağlayacağını** tahmin etmek. Öğrenilmiş dağıtık kaynak kodlaması daha önce çalışıldı [7, 8]. Buradaki araştırma hedefi, geçerli bayt dizileriyle sınırlı bir alıcıyı etkileşim maliyetine göre eğitmek.

- **Girdi.** Yalnız geçmişte doğrulanmış son 8 olay, aynı cihazın son bilinen durumu, kayıt türü ve alıcının ilk deneme istatistikleri. Modeli olmayan eski cihazlar aynı ilk paketi göndermeye devam eder.
- **Geçiş başlığı.** Sayaç farkı, durum, ekip değişimi ve yeni alan olasılığı için küçük dağılımlar üret. Bağımlı alanları koşullu sırala. Geçerli birleşimleri K=32, 128, 512 ve 2.048 bütçelerinde tara. Aynı bayt dizisini veren adayları tekilleştir. Sınırsız metin üretme.
- **Eylem başlığı.** Yerel genişleme, ek bit, örnek ve toplu tamamlama için beklenen bayt, ek tur ve tam tekrar olasılığı tahmin et. Model düşük güvenliyse P0 veya P2'ye dön.
- **Etiket üretimi.** Yalnız eğitim bölmesinde aynı ilk paketin durumunu kopyala. En fazla sekiz farklı örnek seçimini ayrı ayrı simüle et. Her birinin gerçek ek trafiğini ve açtığı kayıt sayısını ölç. Öğrenme hedefi, bütün doğrulamalar sonrası oluşan maliyet olsun. Test sırasında bu karşılaştırmanın sonuçları kullanılamaz.
- **Ölçümler.** Doğru kaydın aday listesine girme oranı `Recall@K`, geçici yanlış tekil kabul, ilk pakette biten dosya oranı, kalan kayıt başına aday sayısı, tam tekrar oranı ve toplam aktarım. En yüksek aday doğruluğu en ucuz eylem anlamına gelmeyebilir.
- **Denetim.** Aday sayısını sınırlamak doğru adayı dışarıda bırakabilir. Tekil görünen sonuca rağmen tam dosyayı doğrula. Oturumdaki geçici verilerden öğrenilen kuralları son doğrulama gelene kadar kalıcı yapma.

İlk donanım deneyi için 1–5 milyon parametreli küçük bir model, önce CPU sonra mevcut Arc A770 üzerinde aynı kayıt kümeleriyle ölçülebilir. GPU'ya kopyalama ve bekleme dahil p95 süreyi, en yüksek ayrılmış belleği ve tek dosya ile toplu çalışmayı ayrı raporla. Bu kartta henüz ölçüm yapılmadı. P3'ü aşmıyorsa büyük eğitim koşusuna geçme.

### 7.4 Metin kolunda 4,0'ı nasıl sınardım?

1. **Sabit pakette model seçimi.** Aynı S2 paketine genel Türkçe, kaynak kodu ve tablo/sayı ağırlıklı üç küçük alıcı uygula. Bağlam türünü yalnız çözülen komşulardan çıkar. En iyi modeli sonradan seçen ölçümü erişilebilir gerçek yöntemle karıştırma. Denenen toplam aday sayısını sabitle.
2. **Kademeli kontrol.** Birden çok tam aday bulunduğunda ilk K farklı adayı kısa süreli sakla. Önce ek kontrol baytı veya yeni ölçüm düzlemi iste. Yalnız seçenekler tükenince tam parça iste. Bunu sabit 32 bit ve §4.1 onarımıyla aynı tohumlarda karşılaştır.
3. **Örnekle öğrenme.** Bir tabloda aynı hizada çok sayıda çözülemeyen parça varsa bir tam örnek iste. Oradan çıkardığın sayı biçimi, alan ayırıcıları veya tekrarlanan öneklerle diğer adayları sırala. Aynı sayıda rastgele örnek ve §4.3 düzenli aralık kontrolünü kullan.
4. **Bloklar arası bilgi.** Kalan zayıf bloklar için v1'in 3B–3D deneylerini ayrı profil olarak tut. Uzun bloklu bir koda geçmeden önce doğru adayın hiç üretilmediği, aramada elendiği ve son doğrulamada reddedildiği durumları ayır. Üretilmeyen adayın sorununu yalnız son kontrolü değiştirerek çözemeyiz.

**Maliyet hedefi.** Onarımlı ince profilin metin başına süresi yaklaşık 170 saniye. Genişliği tekrar büyütmek pahalı. İlk hedef aynı aday ve zaman bütçesinde daha az ek bit. İkinci hedef en az 10 KiB/s hızla karşılaştırılabilir sonuç. Bu iki hedefi ayrı raporla.

---

## 8. Uygulama planı ve bırakma ölçütleri

### 8.1 EFEX'e bağlama

EFEX 3 arşiv yolunu koru. Araştırmayı bağımsız `crates/sendrom/` içinde geliştir. Depo yapılandırması izin vermiyorsa ayrı bir çalışma alanı kullan. `SDRM` v1, `S2P1` ve `S3P1` sihir değerlerini birbirine dönüştürmeden ayrı oku. Bilinmeyen bir sürümü açık hatayla reddet.

| Birim | Girdi | Sorumluluk ve sınır |
|---|---|---|
| `tx` | Bayt kaynağı, profil, açık tohum | İlk paket ve istenen katmanlar. Model veya geçmiş arayüzüne erişemez. |
| `rx/history` | Zamanı belli, izinli yerel kayıtlar | Uygun geçmişleri getirir. Farklı müşteri verilerinin karışmasını önler. |
| `rx/candidates` | Ölçümler, bağlam, yerel durum | Geçerli adaylar, açık kayıtlar ve denetim sonuçları. |
| `rx/policy` | Aday istatistikleri, zaman ve trafik bütçesi | Sonlu sayıda yerel deneme, örnek, ek ölçüm veya toplu istek seçer. |
| `session` | Oturum, tur, istek haritası, süre sonu | Tekrarlanan isteğe aynı yanıtı verir. Önceki turların karışmasını önler. |
| `verify` | Geçici çıktı ve beklenen dosya özeti | Tam doğrulama olmadan teslim etmez. Uyuşmazlıkta yeniden ister veya durur. |
| `bench` | Gizli özgün X ve tüm mesajlar | Sonuçları bayt bayt karşılaştırır. Seçim yapan birime test gerçeğini vermez. |

**Kritik durum geçişleri.** Gönderici ilk mesajdan sonra kaynak veya eksiksiz yeniden üretim bilgisi tutar. Alıcının parça kabulü geçicidir. Başarılı dosya onayından sonra gönderici serbest bırakabilir. Zaman aşımında tüm işlem eksik olarak kaydedilir. Gönderici artık yoksa alıcı `NeedSource` döndürür. Tek başına arşivlenmesi gereken kayıt için doğrulanmış bağımsız EFEX 3 kopyası tut. İki kopya tutuluyorsa saklama maliyetine ikisini de ekle.

**K1 ayrı kalır.** Bu deney yalnız düz verili benzetimdir. K1'de bütünlük, kaynağın kimliği, üstveri görünürlüğü ve tekrar iletimi ayrıca tasarlanıp incelenmelidir. K0'ın yerel CRC ve SHA-256 kontrollerini doğrulanmış bir bağlantının yerine koyma. Yeni bir kriptografik ilkel geliştirme. Mevcut güvenli taşıma ve yerleşik kütüphanelerle ayrı birlikte çalışabilirlik testleri olmadan K1 desteği duyurma.

### 8.2 Sınanabilir deney planı

Aşağıdaki sayılar **önerilen karar eşikleri**. Pilot sonuçlar bu eşikleri geçmiş sayılmaz.

| Aşama | Deney | Devam koşulu |
|---|---|---|
| A0 | Özgün Faz 0, üç vektör ve ZIP'teki sonuç tutarlılığı | Başarı ve negatif kontroller beklendiği gibi. Bu yerel koşul geçti. |
| A1 | Gönderici ve alıcıyı ayrı süreçlere ayır. Aynı X için geçmiş ve modeli değiştir. | Aynı profil ve tohumda ilk paket birebir eşit. Eksik durumlar açık hata veriyor. |
| A2 | En az 30 bağımsız Türkçe belge, belge başına 5 tohum. Donmuş yöntemle yeni test. | Düz yazıda belge ortalaması ≤4,0 bit/bayt. 4,5'in üzerindeyse o bütçede metin kolunu durdur. Arada kalırsa yalnız bir ek geliştirme turu. |
| A3 | En az 10.000 izinli veya anonimleştirilmiş saha geçişi, en az 3 ayrı cihaz veya kaynak grubu | En iyi uygulanabilir basit yönteme göre iki yön toplamında en az %15 tasarruf. Gruplar arası taşınabilirliği ayrı göster. |
| A4 | P0–P4 karşılaştırması, aynı ilk paketler ve aynı kaynak erişimi | Öğrenilmiş seçim en iyi basit politikadan en az %10 daha az trafik ve en çok %10 p95 gecikme artışı sağlamalı. Aksi durumda basit politika kalır. |
| A5 | Cihaz, ağ ve bozulma testleri | Hatalı teslim sıfır. Tekrarlar, kesintiler, tepe RAM ve enerji raporlanmış. |

**Karşılaştırmalar.** Metin için CM7, zstd, xz, bzip2 ve tek yönlü sendrom. Saha için aynı gönderici erişimiyle zstd, sıradan kayıt sıkıştırması, P0 ve P1. Gerçek uygulamada gönderici şemayı biliyorsa alan kodlayıcıyı da dahil et. Y'nin iki tarafta bulunduğu sürüm farkı ve sözlüklü zstd sonuçlarını ayrı sütunda göster. Güçlü bir basit rakip daha ucuzsa onu kullan.

**Veri ayrımı.** Zamanı ileri doğru böl. Aynı iş emrinin farklı satırlarını veya aynı belgenin kopyalarını eğitim ve teste dağıtma. Bir deneyde müşteriyi, diğerinde cihaz ailesini dışarıda bırak. Test X'i yalnız değerlendirme sürecinde tut. Gerçek eski durum için yalnız gönderim anından önce mevcut Y'yi kullan. Bugünkü sentetik Y bozulmalarını gerçek veriyle birleştirip tek ortalama verme.

**Rapor.** Her belge için tohum ortalamasını al, sonra belgeler arasında eşit ağırlıklı ortalamayı ve toplam bayta göre oranı ayrı yaz. Eşleştirilmiş fark için yeniden örneklemeyi belge veya müşteri düzeyinde yap. Tohumları bağımsız müşteri sayma. Başarısız transferleri çıkarma. Tam tekrarları ücretlendir. Sonuca ulaşmayan aktarımların oranını ve harcanan baytı ayrıca bildir.

**Ölçek kontrolü.** İlk senkronizasyon bedeli D bayt, sefer başına ek model dağıtımı A ve aktarımdaki ortalama kazanç G ise `G > A` koşuluyla başlangıç bedelini karşılamak için en az `ceil(D / (G−A))` tekrar gerekir. Geçmiş zaten ürünün kendi çalışmasından doğuyorsa yalnız bu özellik için ödenen ek maliyeti kullan. Her karşılaştırmada varsayımı açıkla.

### 8.3 Uygulayıcıya ilk görev

> Önce `demo.py` ile aynı pakette üç değişim türünü yeniden üret. Sonra `teach.py` içindeki ilk eksik kaydı seçme davranışını ayrı bir politika fonksiyonuna taşı. Gerçek X'e erişim vermeden P0, P1 ve P2'yi aynı paketlerde karşılaştır. Eğitimde rastlanmayan alan konumları ve birbirine karışmış gruplar ekle. Hangi uygulama sürümü veya cihaz bilgisinin geçmişte gerçekten mevcut olduğunu kaydet. Son kararı ayrılmış testte bir kez ölç. Daha az bayta karşılık artan tur sayısını raporla. ÇINAR eğitimine ancak bu ölçüm bittikten sonra geç.

Zorunlu olumsuz kontroller arasında ilgisiz geçmiş, tamamen yeni cihaz, değişken satır uzunluğu, kaymış sıra, eksik son parça, bozuk uzunluk, yinelenen istek, geç gelen yanıt, yarıda kapanan gönderici ve son bütünlük uyuşmazlığı olsun. Sabit 96 bayt garantisi yoksa ilk sürümde S3'ü kapat. Şema dönüştürücüsü eklendiğinde boşluk, alan sırası, UTF-8, sayı biçimi ve satır sonunun eksiksiz geri üretildiğini göster.


---

## 9. Çalıştırma ve kanıt dosyaları

`EFEX4_SENDROM_DENEY.zip` içindeki klasörde şu komut ana fikri yalnız Python ile gösterir. Ağ bağlantısı, GPU, model indirme veya metin dosyası gerekmez.

```bash
python3 demo.py
```

Tohum 1 ile üç satır grubunda tek paketin toplam maliyetleri sırasıyla 3.302 → 614, 3.302 → 736 ve 3.302 → 3.328 bayt olmalı. Tüm çıktılar özgün veriyle karşılaştırılır. Tek örnek hızla mekanizmayı görmek içindir. Çoklu tohum sonuçları için tablolara bak.

| Dosya | Neyi doğrular? |
|---|---|
| `faz0_verify.py`, `faz0_tv.txt`, `faz0_rerun.txt` | v1 örnekleri, veri örtüşmesi, 11 özgün sonuç |
| `s2.cpp` ve `run.py` | Parça ölçümü, iki yönlü arama, yerel tekrar, başlık ve onarım hesabı |
| `main.csv`, `variants.csv`, `control.csv`, `stress.csv` | Standart ayarlar ve bileşen karşılaştırmaları |
| `deep.csv`, `fine.csv`, `repair.csv` | Yüksek arama bütçeleri ve üç başarısız koşunun onarımı |
| `bases.csv`, `cm7.cpp`, `bases.py` | Girdi özetleri, klasik yöntemler ve EFEX 3 referansı |
| `cold.csv`, `versions.csv`, `field.csv` | Sözlüksüz başlangıç, kaymış geçmiş, birden fazla alıcı görünümü |
| `states.csv`, `replay.csv` | Durum adayları, eski kayıt hataları ve sabit paketi yeniden okuma |
| `teach.csv`, `independent.csv`, `audit.csv` | Örnek seçme, veri ve ölçüm tohumlarını ayırma, sonradan yerel kontrol |
| `check.py` | 520 bit ilerleme kontrolü, 32 sınır ve tam geri dönüş testi, kayıt ve trafik tutarlılığı |

**Kayıt sayısı.** Denetleyici 15 deney tablosunda 1.130 koşuyu kontrol eder. Bu sayıya aynı girdilerde farklı profiller, olumsuz kontroller ve onarımlı tekrarlar dahildir. Bağımsız dosya sayısını ifade etmez.

**C++ için kısa yol.** Linux üzerinde C++20, zlib ve OpenSSL geliştirme dosyalarıyla çalışır. İlk komut deney yürütücüsünü derler. İkinci komut sınırları ve kaydedilmiş CSV'leri denetler. Üçüncü komut özgün metinlerle onarımlı profili yeniden çalıştırır.

```bash
g++ -std=c++20 -O3 -march=native s2.cpp -lz -lcrypto -o s2
python3 check.py
python3 run.py ../base repair --jobs 2 > yeni_onarim.csv
```

Özgün girdileri `sendrom_faz0.zip` içinden `../base` klasörüne aç. Paket, kullanıcı metinlerinin ikinci bir kopyasını içermez. Karşılaştırmalarda Python 3.12, `zstandard==0.25.0` ve zstd 1.5.7 kullanıldı. CM7 için GMP gerekir. Tüm komutlar, sınırlar, çıktı alanları ve negatif kontroller ZIP içindeki `README.md` dosyasında bulunuyor.

---

## 10. Kaynaklar

1. D. Slepian ve J. K. Wolf (1973). [Noiseless Coding of Correlated Information Sources](https://doi.org/10.1109/TIT.1973.1055037). İlişkili kaynakların ayrı kodlanmasının bilgi kuramsal temeli.
2. Y.-Z. Huang ve G. W. Wornell (2015). [Practical Compression with Model-Code Separation](https://www.yhuang.org/papers/15dcc_full.pdf). Model ile kodun ayrı tasarlanması.
3. D. Varodayan, A. Aaron ve B. Girod (2006). [Rate-adaptive codes for distributed source coding](https://doi.org/10.1016/j.sigpro.2006.03.012). Kademeli oran uyarlaması.
4. [Improving the redundancy of Slepian–Wolf coding by feedback](https://research.ibm.com/publications/improving-the-redundancy-of-slepian-wolf-coding-by-feedback) (Allerton, 2006). Geri bildirimin oran üzerindeki rolü.
5. M. Johnson, D. Wagner ve K. Ramchandran (2004). [On Compressing Encrypted Data Without the Encryption Key](https://escholarship.org/uc/item/11z87317). K1 fikrinin tarihsel bağlamı.
6. E. Arıkan (1996). [An Inequality on Guessing and its Application to Sequential Decoding](https://doi.org/10.1109/18.481781). Tahmin sayısı momentleri ile Rényi entropisi ilişkisi.
7. E. Ozyilkan ve E. Erkip (2024). [Distributed Compression in the Era of Machine Learning](https://arxiv.org/abs/2402.07997). Öğrenilmiş yöntemlere genel bakış.
8. J. Whang ve diğerleri (2021). [Neural Distributed Source Coding](https://arxiv.org/abs/2106.02797). Kayıplı dağıtık sıkıştırma üzerine bir örnek. Buradaki birebir geri üretim hedefinin kanıtı sayılmaz.
9. D. H. Schonberg (2007). [Practical Distributed Source Coding and Its Application to the Compression of Encrypted Data, bölüm 6](https://www2.eecs.berkeley.edu/Pubs/TechRpts/2007/EECS-2007-93.pdf#page=98). Önceden bilinmeyen kaynak istatistikleriyle oran uyarlama.

**Son karar.** EFEX 3 bağımsız arşivleyici olarak kalmalı. EFEX 4'ün ilk ürün deneyi, önceden kayıt tutan bir merkez ile basit bir cihaz arasında yapılmalı. Araştırma açısından en değerli soru, alıcının **bir sonraki isteğini diğer istekleri de azaltacak biçimde seçip seçemeyeceği**. Bunu gerçek, görülmemiş kayıtlarda basit politikaları geçerek kanıtlamak, yeni bir model büyütmekten önce geliyor.

