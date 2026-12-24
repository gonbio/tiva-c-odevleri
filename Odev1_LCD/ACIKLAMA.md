# Ödev 1: kod açıklaması, sorular ve karta yükleme

Bu dosya sana çalışma notu; teslim edilecekler `.c` dosyası ve `baglanti_semasi.png`.

**Durum:** Kod derlendi ve 24 Aralık 2026'da gerçek kartta ve LCD'de çalıştı (öğrenci denedi).

## 1. Program ne yapıyor?

| Süre | Ekran |
|---|---|
| 0 - 0,1 sn | LCD başlatılır |
| 3 sn | 1. satırda ad soyad, 2. satırda numara, ortalı. İlk 1,5 sn imleç yanıp söner, son 1,5 sn gizlidir |
| yaklaşık 8,5 sn | Ekran temizlenir, `MIKROISLEMCI` 2. satırda sağdan sola geçer (`0x18`) |
| yaklaşık 8,5 sn | Yazı bir kez soldan sağa geri döner (`0x1C`) |
| sonra sürekli | Yazı hep sağdan sola kayar |

Ad soyad 18 karakter olduğu için (`YUSUF SEMIH YILMAZ`) 16 sütuna sığmıyor; ekranda kısaltılmış hâli yazıyor (16. satır).

## 2. Önce üç temel bilgi

**LCD'ye bir şey nasıl gider?** RS ne gönderdiğimizi söyler (0 = komut, 1 = karakter). Veri D4-D7'ye konur. E 1 yapılıp 0'a indirilince LCD veriyi içeri alır.

**4-bit mod:** Bir bayt 8 bit, ama 4 veri telimiz var. Bu yüzden her bayt iki seferde gider: önce üst 4 bit, sonra alt 4 bit.

Örnek, `'A'` = `0x41` = `0100 0001`:

| Adım | İşlem | PB7 PB6 PB5 PB4 |
|---|---|---|
| Üst yarı | `0x41 & 0xF0 = 0x40` | 0 1 0 0 |
| Alt yarı | `0x41 << 4 = 0x410`, 8 bite sığan kısmı `0x10` | 0 0 0 1 |

**LCD belleği ekrandan geniştir:** Her satırda 40 karakterlik yer var, 16'sı görünür. Ekranı bu 40'lık şeridin üstünde gezen bir pencere gibi düşün. `0x18` ve `0x1C` yazıyı silip yeniden yazmaz, pencereyi kaydırır.

## 3. Satır satır kod

### Başlık kısmı (8-38)

- **8-9** `stdint.h`: `uint8_t`, `uint32_t` tipleri. `stdbool.h`: TivaWare başlıklarının istediği `bool` tipi.
- **10** `string.h`: metnin uzunluğunu veren `strlen` için.
- **11** `hw_memmap.h`: `GPIO_PORTB_BASE` gibi adresler. **12** `sysctl.h`: saat, gecikme, çevre birimi açma. **13** `gpio.h`: pin fonksiyonları.
- **16-20** Ekrana yazılacak metinler.
- **23-26** Pinler. `GPIO_PIN_0` bir numara değil **bit maskesidir**: `GPIO_PIN_0` = 1, `GPIO_PIN_1` = 2, `GPIO_PIN_4` = 16. `|` ile dört veri pini tek maskede birleşir: `LCD_DATA` = `0xF0`.
- **29-35** Komutlara isim verdik; koddaki `0x18` yerine `KOMUT_EKRAN_SOLA` okunuyor.
- **37-38** Görünen sütun sayısı ve kayma hızı.

### `bekle_ms` (41-44)

`SysCtlDelay(1)` 3 saat çevrimi sürer. 1 saniyede `saat` kadar çevrim var, 1 ms'de `saat / 1000`. Her tur 3 çevrim olduğu için 1 ms = `saat / 3000` tur. 40 MHz'de 13333 tur. Saati `SysCtlClockGet()` ile okuduğumuz için saat hızı değişse de süre doğru kalır.

### `LCD_Yarim` (47-54): işin özü

- **49** `veri & 0xF0` alt 4 biti sıfırlar, **maskeleme burada**. Üst 4 bit PB4-PB7'ye yazılır. Üst bitler zaten 4-7 numaralı olduğundan pinlerle birebir denk gelir. İkinci parametre `LCD_DATA` olduğu için RS ve E değişmez.
- **50** E = 1. **51** yaklaşık 3 µs bekle (40 × 3 = 120 çevrim, 40 MHz'de 3 µs).
- **52** E = 0. LCD veriyi bu düşen kenarda alır. **53** sonraki darbeden önce kısa bekleme.

### `LCD_Bayt` (57-62)

- **59** Baytı olduğu gibi yollar; `LCD_Yarim` üst yarısını alır.
- **60** `<< 4` alt yarıyı üste taşır, `LCD_Yarim` bu kez onu yollar.
- **61** LCD işini bitirsin diye 2 ms bekle. Çoğu komut yaklaşık 40 µs, ekran silme yaklaşık 1,5 ms sürer; 2 ms hepsine yeter.

### `LCD_Komut` (65-69) ve `LCD_Karakter` (72-76)

Tek farkları RS: komutta 0, karakterde 1. Aynı `0x01` sayısı RS = 0 iken "ekranı sil", RS = 1 iken bir karakter demektir. **74**'te 1 yerine `LCD_RS` yazdık, çünkü `GPIOPinWrite` değeri de maske ister. **75**'teki `(uint8_t)` karakteri işaretsiz sayıya çevirir.

### `LCD_Temizle` (79-82)

`0x01`: ekranı boşlukla doldurur, imleci başa alır, kaydırılmış pencereyi de yerine getirir.

### `LCD_Git` (85-95)

`0x80` "imleci şu adrese götür" komutudur. 1. satır 0. adresten başlar: `0x80 + sutun`. 2. satır `0x40` adresinden başlar: `0x80 + 0x40 = 0xC0`, yani `0xC0 + sutun`.

### `LCD_Yazi` (98-105)

C'de metnin sonunda görünmeyen bir `'\0'` bulunur. `s` o anki harfin adresi, `*s` harfin kendisidir. `'\0'` görülene kadar harfi yaz (102), `s++` ile sonrakine geç (103). İmleci biz ilerletmiyoruz; `0x06` komutu sayesinde LCD kendisi sağa geçiyor.

### `LCD_Ortala` (108-119)

- **110** Metnin uzunluğu. **111** Sütun başta 0.
- **113-116** Metin 16'dan kısaysa kalan boşluğun yarısı solda kalır: `(16 - 10) / 2 = 3`. Tek sayı çıkarsa bölme aşağı yuvarlanır.
- `if` neden var? 16'dan uzun metinde `16 - uzunluk` eksi çıkar, `uint8_t` içinde 250 gibi bir sayıya döner. `if` sayesinde sütun 0 kalır.

### `LCD_Kaydir` (122-131)

Verilen kaydırma komutunu `adim` kez yollar, her adımda 300 ms bekler. Aynı fonksiyon hem sola hem sağa çalışır.

### `LCD_Baslat` (134-148)

- **136** 50 ms bekle (LCD en az 15 ms istiyor). **137** RS = 0.
- **139-141** Üç kez `0x30`, **142** `0x20`: 4-bit mod. Bunlar `LCD_Bayt` değil **`LCD_Yarim`** ile gider, çünkü LCD bu anda hâlâ 8-bit moddadır ve her E darbesini tam bir komut sayar.
- **144** `0x28`: 4-bit, 2 satır, 5x8 nokta. Artık iki yarımlı gönderim başlar.
- **145** `0x0C`: ekran açık, imleç kapalı. **146** `0x06`: yazınca imleç sağa. **147** ekranı sil.

### `main` (150-189)

- **152** Yazının ekranı tam geçmesi için gereken adım: 16 + 12 = 28.
- **155** Saat ayarı. 16 MHz kristal PLL ile 200 MHz olur, 5'e bölünür: 40 MHz.
- **158** Port B'ye saat verir; vermeden pine erişirsek işlemci hataya düşer. **159-161** Port hazır olana kadar bekler. **162** Altı pini çıkış yapar.
- **167-168** Ad ve numarayı ortalar. **169-172** İmleç 1,5 sn açık, 1,5 sn kapalı: toplam 3 sn.
- **175** Ekranı temizler. **176** 2. satırın 16. sütununa gider. Görünen sütunlar 0-15 olduğu için burası ekranın hemen dışıdır. **177** Yazı belleğe yazılır ama henüz görünmez.
- **180** 28 kez sola: yazı sağdan girer, soldan çıkar. **181** 28 kez sağa: aynı yoldan döner.
- **185-188** Sonsuz döngüde sola kaydırır. Satır belleği 40'lık bir halka olduğu için soldan çıkan yazı bir süre sonra (boşluk yaklaşık 4 sn) sağdan yeniden girer.

## 4. Sorulabilecek sorular

**Neden üç kez `0x30`?**
Program başlarken LCD'nin hangi durumda olduğunu bilmeyiz: 8-bit modda, 4-bit modda, hatta yarım kalmış bir baytın ortasında olabilir (yalnızca karta reset atılınca LCD'nin enerjisi kesilmez). Üç kez `0x30` her durumda LCD'yi 8-bit moda getirir. Sonra `0x20` ile bilinen bir noktadan 4-bit moda geçeriz.

**4-bit modda bayt nasıl gider, maskeleme hangi satırda?**
Önce üst, sonra alt 4 bit; her birinden sonra E darbesi. Maskeleme 49. satırda (`veri & 0xF0`), kaydırma 60. satırda (`bayt << 4`).

**2. satırın 5. sütununa hangi komutla gidilir?**
Sütunu 0'dan sayarsak `0xC0 + 5 = 0xC5`. 1'den sayarsak beşinci sütunun numarası 4'tür: `0xC4`. Benim fonksiyonum 0'dan sayıyor. Hangisini kastettiğini hocaya söyleyerek cevapla.

**'A' için hangi sayı gider?**
`0x41` (65), RS = 1 iken. Önce 4, sonra 1.

**RW neden GND'de, meşgul bayrağı okunmazsa ne yapılır?**
LCD'den hiç okumuyoruz, yalnız yazıyoruz; RW = 0 yazma demek. Bir pin de boşa çıkıyor. Meşgul bayrağını okuyamadığımız için her bayttan sonra en uzun işlemden uzun süre (2 ms) bekliyoruz. Ayrıca LCD 5 V ile çalışıyor; okuma yapsaydık Tiva pinlerine 5 V gelebilirdi.

**E darbesi olmazsa?** LCD veri hattına bakmaz, ekrana hiçbir şey gelmez.

**LCD 5 V, Tiva 3,3 V; nasıl çalışıyor?** HD44780 5 V beslemede yaklaşık 2,2 V'un üstünü 1 sayar; 3,3 V yeterli.

**Kaydırma komutu ile yazıyı yeniden yazmak arasındaki fark?** `0x18` tek komutla iki satırın görüntüsünü birden kaydırır, belleği değiştirmez. Yazıyı her adımda silip yeniden yazsaydık daha çok veri gider, ekran titreyebilirdi.

**1. satırda da yazı olsaydı?** O da kayardı. Burada 1. satır boş olduğu için yalnız 2. satır kayıyor gibi görünür.

**`strlen` hazır fonksiyon değil mi?** C'nin standart metin fonksiyonu, LCD kütüphanesi değil. LCD fonksiyonlarının hepsi bu dosyada yazılı.

**Yazıyı hızlandır derse?** 38. satırdaki `ADIM_MS` değerini küçült (ör. 150).

## 5. Devreyi kurma

`baglanti_semasi.png` dosyasına göre, **USB takılı değilken** kur.

- USB kablosunu kartın **DEBUG** girişine tak, güç anahtarı DEBUG tarafında olsun.
- VBUS (5 V) telini Tiva'nın PB pinlerine değdirme; PB0 ve PB1 5 V'a dayanmaz.
- PD0 ve PD1'e bir şey bağlama; kartta PB6 ve PB7 ile birleşiktirler.
- LCD modülünün arkasında arka ışık direnci varsa bile 220 Ω eklemek zarar vermez, ışık biraz kısılır.

## 6. CCS'de açma ve yükleme

> **Not:** "Uygulama Denetimi ilkesi bu dosyayı engelledi" hatası kodla ilgili değildir; Windows'un Akıllı Uygulama Denetimi CCS'nin imzasız dosyalarını engelliyordur. Bu bilgisayarda 24 Aralık 2026'da kapatıldı ve proje CCS'de derlendi.

1. CCS'yi aç. **File > Import Project(s)** ile `Odev1_LCD` klasörünü seç. Proje dosyaları, include yolu ve `driverlib.lib` hazır (TivaWare `C:\ti\TivaWare_C_Series-2.2.0.295` klasöründe olmalı).
2. Projeyi seçip **Build** (çekiç) de. `incompatible wchar_t types` uyarıları zararsız, 0 hata olmalı.
3. Kartı DEBUG girişinden bağla. Windows Aygıt Yöneticisi'nde "Stellaris In-Circuit Debug Interface" görünmeli.
4. **Run > Debug** de. Program karta yazılır ve `main` başında durur. **Continue** (F5) ile çalıştır.
5. Bir kez yüklenince program kartta kalır; RESET tuşuna basınca baştan başlar.

Menü adları CCS sürümüne göre biraz değişebilir.

### Ekranda bir şey görünmezse

| Belirti | Bak |
|---|---|
| Arka ışık yok | A, K, VBUS ve GND telleri |
| Işık var, yazı yok | **Önce potansiyometreyi çevir.** Sonra E (PB1) ve RS (PB0) |
| 1. satırda dolu kutular | LCD başlatılmamış: E, RS, RW-GND ve D4-D7 telleri; program çalışıyor mu |
| Anlamsız karakterler | D4-D7 sırası (PB4-PB7), gevşek tel |
