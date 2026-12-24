# Ödev 2: kod açıklaması, sorular ve karta yükleme

Bu dosya sana çalışma notu; teslim edilecekler `.c` dosyası ve `baglanti_semasi.png`.

**Durum:** Kod derlendi, buton mantığı bilgisayarda sahte butonlarla sınandı. **Gerçek kartta henüz denenmedi.**

## 1. Program ne yapıyor?

- Kırmızı LED 500 ms yanar, 500 ms söner.
- SW1'e her basış iki süreyi de 100 ms uzatır (en çok 2000), SW2 100 ms kısaltır (en az 100).
- Sınıra gelince süre orada kalır, başa dönmez.
- Yeni süre bir sonraki yanma ya da sönmede geçerli olur; o an süren bekleme eski süreyle biter.
- **Buton basılıyken LED o anki hâlinde kalır**, bırakınca devam eder. Bu hata değil: PDF "buton bırakılana kadar beklenmeli" diyor.

## 2. Satır satır kod

### Başlık kısmı (9-31)

- **9-10** `stdint.h`: `uint32_t` tipi. `stdbool.h`: TivaWare başlıklarının istediği `bool` tipi.
- **11** `hw_memmap.h`: `GPIO_PORTF_BASE` adresi. **12** `hw_types.h`: `HWREG`. **13** `hw_gpio.h`: `GPIO_O_LOCK`, `GPIO_O_CR`, `GPIO_LOCK_KEY`.
- **14** `sysctl.h`: saat, gecikme, port açma. **15** `gpio.h`: pin fonksiyonları.
- **18-20** Pinler. Bunlar pin numarası değil **bit maskesidir**: `GPIO_PIN_0` = 1, `GPIO_PIN_1` = 2, `GPIO_PIN_4` = 16.
- **21** `BUTONLAR` = 16 + 1 = 17. İki buton pinini birlikte okumak ve ayarlamak için.
- **24-28** Süreler. Hoca "adımı 200 yap" derse yalnız 24. satır değişir (o durumda sınır için aşağıdaki soruya bak).
- **31** `sure_ms`: o anki süre, başta 500. `volatile` derleyiciye "her seferinde bellekten oku" der. Kesme kullanmadığımız için burada şart değil; iskelette böyle verilmiş.

### `bekle_ms` (34-37)

`SysCtlDelay(1)` 3 saat çevrimi sürer. 1 ms'de `saat / 1000` çevrim var, 3'e bölünce `saat / 3000` tur eder. 40 MHz'de 13333 tur = 1 ms.

### `Butonlari_Kontrol_Et` (40-70): işin özü

- **43** İki pini birlikte okur. Basılmayan buton 1 okunur; sonuç `BUTONLAR`'a eşitse ikisi de basılı değildir.
- **45** Basılan yoksa hemen çık.
- **48** Bir buton 0 okundu. 20 ms bekle, arkın (titreşimin) bitmesini bekliyoruz.
- **50** SW1'i **yeniden** oku. Hâlâ 0 ise gerçekten basılmıştır.
- **52-54** Süre 2000'den küçükse 100 ekle. 2000 olunca koşul yanlış olur, süre değişmez.
- **57** SW1 değilse SW2'ye bak. **59-61** Süre 100'den büyükse 100 çıkar.
- 20 ms sonra ikisi de 1 okunursa kısa bir parazitti; süre değişmez.
- **66** İki pin de 1 olana, yani buton bırakılana kadar döngüde kal. "Bir basış = bir adım" kuralını sağlayan satır budur.
- **69** Bırakırken de ark olur; 20 ms bekle ki bu titreşim yeni basış sanılmasın.

### `Bekle_ve_Dinle` (73-82)

- **75** `gecen`: şu ana kadar beklenen süre.
- **77** `gecen` `ms`'ye ulaşana kadar 10'ar artar. 500 ms için döngü 50 kez döner.
- **79** 10 ms bekle. **80** Butonlara bak.

Tek seferde `bekle_ms(2000)` yazsaydık 2 saniye boyunca butonlar hiç okunmazdı.

### `main` (84-112)

- **87** Saat ayarı: 16 MHz kristal, PLL ile 200 MHz, 5'e bölünür: 40 MHz.
- **90** Port F'ye saat verir. **91-93** Port hazır olana kadar bekler.
- **96** LOCK kaydına anahtarı (`0x4C4F434B`) yazar: kilit açılır.
- **97** CR (commit) kaydında PF0'ın bitini 1 yapar: PF0'ın ayarları artık değiştirilebilir. `|=` diğer bitleri bozmaz.
- **98** LOCK'a anahtar dışında bir değer yazınca CR yeniden kilitlenir. PF0'a verilen izin kalır.
- **101** PF1 çıkış. **102** PF4 ve PF0 giriş. **103** İkisinde de iç pull-up açılır (`STD_WPU` = weak pull-up). 2 mA akım ayarı çıkışlar içindir, girişte etkisi yok ama fonksiyon bir değer ister.
- **107** LED'i yak. Değer olarak 1 değil `KIRMIZI_LED` (2) yazıyoruz, çünkü bu da maskedir. 1 yazsaydık LED yanmazdı.
- **108** Süre kadar bekle, beklerken butonları dinle. **109** Söndür. **110** Aynı süre bekle.

## 3. Sorulabilecek sorular

**PF0 neden kilitli, kilidi nasıl açtınız?**
PF0 aynı zamanda NMI (engellenemeyen kesme) girişi olabilir. Yanlışlıkla değiştirilmesin diye üretici kilitlemiş. LOCK kaydına `GPIO_LOCK_KEY` yazdık, CR'de PF0'a izin verdik, sonra kilidi geri kapattık (96-98). Bunu yapmazsak PF0'ın pull-up ayarı işlemez, SW2 çalışmaz.

**Butona basınca neden 0 okunuyor?**
Butonun bir ucu pinde, diğer ucu GND'de. Basılı değilken iç pull-up direnci pini 3,3 V'a çeker: 1. Basınca pin GND'ye bağlanır: 0.

**Pull-up olmasaydı?** Buton açıkken pin boşta kalırdı, rastgele 0 ya da 1 okunurdu.

**Butonu basılı tutarsam ne olur?**
Süre yalnız bir adım değişir. Program 66. satırda bırakmanı bekler, LED o anki hâlinde kalır.

**Ark (bounce) nedir, nasıl önlediniz?**
Butonun metal parçaları birbirine değerken birkaç milisaniye titrer; pin hızla 0-1-0-1 olur ve bir basış birkaç basış sanılabilir. Basınca 20 ms bekleyip yeniden okuyoruz (48, 50), bırakınca da 20 ms bekliyoruz (69).

**Neden kesme değil yoklama (polling)?**
Program zaten yalnız LED'i bekletiyor, beklerken 10 ms'de bir butona bakmak yeterli. Parmakla basış genelde 50 ms'den uzun sürer, bu yüzden kaçmaz. Kod kısa ve ark kontrolü kolay. Kesmede de ark sorunu ayrıca çözülmek zorundaydı. İşlemcinin başka işi olsaydı kesme daha uygun olurdu.

**Hiç basış kaçmaz mı?** Normal basışta hayır. Bir basışın sayılması için yaklaşık 30 ms (10 ms yoklama + 20 ms ark beklemesi) sürmesi gerekir. Bilgisayardaki denemede 50 ms ve daha uzun basışların hepsi (44 300 deneme, LED yanıkken ve sönükken, 18 ms'ye kadar arkla) tam bir adım saydı. 40 ms ve daha kısa basışlarda, özellikle ark uzunsa, kaçanlar oldu.

**LED sönükken basınca nasıl yakalanıyor?** Hem yanık hem sönük beklemede aynı `Bekle_ve_Dinle` çağrılıyor (108 ve 110).

**İkisine birden basarsam?** Önce SW1'e bakıldığı için süre bir adım artar. SW1 basılı tutulurken SW2'ye basıp bırakmak sayılmaz; önce iki butonun da bırakılması beklenir.

**Süre tam 500 ms mi?** Çok yakın. `SysCtlDelay` dışındaki satırlar da çok az zaman harcar. Butona basılan turda LED, basma süresi kadar daha uzun kalır.

**Adımı 200 ms yaparsam sınırlar bozulur mu?** 500'den başlayınca 1900 + 200 = 2100 olur, yani 2000 aşılır; aşağıda da 100'den sonra durur. 100'lük adımda süre hep 100'ün katı olduğu için sorun yok. Adım değişecekse 52. satır `if (sure_ms + ADIM_MS <= MAX_MS)`, 59. satır `if (sure_ms >= MIN_MS + ADIM_MS)` yapılmalı.

## 4. CCS'de açma ve yükleme

Ek devre yok. Breadboard'daki LCD bağlı kalabilir; bu program onu kullanmaz.

> **Dikkat:** Yükleme karttaki Ödev 1'in üzerine yazar. Geri dönmek için `Odev1_LCD` projesini yeniden yüklemen yeter.

1. **File > Import Project(s)** ile `Odev2_LED` klasörünü seç.
2. Listeden `Odev2_LED` projesini seç (Ödev 1 seçili kalmasın), **Build** de. 0 hata olmalı; `wchar_t`, `.rodata`, `.stack` uyarıları zararsız.
3. Kartı DEBUG girişinden bağla, **Run > Debug** de.
4. Program yüklenir ve `main` başında **durur**, LED yanmaz. **Continue (F5)** de ya da kartın RESET tuşuna bas.
5. Kodu değiştirirsen yeniden Build et, yoksa eski program yüklenir.

### Kartta denenecekler

- [ ] LED yaklaşık 500 ms yanıp 500 ms sönüyor
- [ ] SW1'e 5 kez bas: 1000 ms, gözle görülür yavaşlama
- [ ] SW1'e 15 kez daha bas: 2000 ms'de kalıyor
- [ ] SW2'ye 25 kez bas: 100 ms'de kalıyor, hızlı yanıp sönüyor
- [ ] Bir butonu 3 sn basılı tut: bırakınca yalnız bir adım değişmiş
- [ ] LED yanıkken ve sönükken birer kez bas: ikisi de sayılıyor

SW1 karta USB girişi yukarıdayken **soldaki**, SW2 **sağdaki** butondur (yanlarında yazar).
