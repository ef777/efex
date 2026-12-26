# EFEX 3 deney paketi

Bu paket sıkıştırma fikirlerini sınayan küçük bir referans deneyidir. Dışarıdan alınmış arşivleri açmak için kullanmayın. Şifreleme, mesajlaşma ve Çınar-Z3 eğitim kodu içermez.

## Çalıştırma

Klasörü açın. Özgün EFEX 2 Markdown dosyasını bir üst klasöre yerleştirin. Bu dosya pakete dahil edilmedi. Python 3.12 ile denendi. `python3` yerine Windows'ta `py -3.12` kullanılabilir.

```bash
python3 -m pip install -r requirements.txt
python3 deney.py ../EFEX2_MIMARI.md
python3 dogrula.py
python3 karsilastir.py ../EFEX2_MIMARI.md
```

İlk komuttan sonra ana deney için yalnız zstandard gerekir. Karşılaştırma betiği Python Brotli modülünü veya sistemdeki libbrotli kitaplıklarını kullanabilir. Kayıtlı ölçüm sistemdeki libbrotli ile alındı. xz-9e çok bellek ayırabilir. Python deneyinin çalışması bir dakikayı aşabilir. Denetimler `assert` kullandığı için Python optimizasyonu kapalı olmalıdır.

## İkinci uygulama ve süre ölçümü

İsteğe bağlı Linux komutları C++20, GMP ve zstd geliştirme kitaplıklarını gerektirir. Yalnız kendiniz derlediğiniz programı `--native` ile verin. Bu seçenek belirtilen yerel programı çalıştırır.

```bash
g++ -std=c++20 -O3 cm7.cpp -lgmp -o cm7
python3 deney.py ../EFEX2_MIMARI.md --native ./cm7
g++ -std=c++20 -O3 olcum.cpp -lgmp -lzstd -o olcum
./olcum < ../EFEX2_MIMARI.md
```

## Sonuçları okuma

- `sonuc.txt` özgün belge ve beş sentetik girdideki boyutları gösterir. Dosyanın SHA-256 özeti ilk satırdadır. Kendi dosyanızla çalıştırırsanız ilk satır, md ve mix satırları değişebilir.
- `dizin-0` yalnız ham ve zstd kullanan dizinli dosyadır. `dizin-tam` D1, D2 ve uygun küçük dosyalarda CM7'yi de deneyen sürümdür. `seçilen` ham, tek zstd ve bu genişletilmiş dizinli dosya arasındaki en küçük toplamdır.
- Tür 0 ham, tür 1 tek zstd çerçevesi, tür 2 dizinli dosyadır. Son sütun yalnızca dizinli adayın yöntemlerini gösterir. Kazanan farklı olabilir. Dizin kipleri sırayla 0 ham, 1 zstd, 2 D1, 3 D2, 4 CM7'dir.
- `dogrulama.txt` küçük girdilerde tam sayımı ve sınır örneklerini, `rakipler.txt` diğer yöntemleri, `olcum.txt` ise tek kodek sürelerini verir. Zamanları kendi cihazınızda yeniden ölçün.
- Deney girdileri 1 bayt ile 1 MiB arasında olmalıdır. CM7 yalnızca 128 KiB'yi aşmayan tam girdi için adaydır. Ham girdiler, kişisel veriler ve derlenmiş programlar pakete eklenmedi.
