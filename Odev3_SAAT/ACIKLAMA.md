# Ödev 3: LCD'de saat. Kod açıklaması, sorular ve karta yükleme

Bu dosya sana çalışma notu; teslim edilecekler `.c` dosyası ve `baglanti_semasi.png`.

**Durum:** Kod derlendi, kesme tablosu doğru yerde. Mantığı bilgisayarda sahte LCD, timer ve butonlarla sınandı. **Gerçek kartta henüz denenmedi.**

**Tanım hakkında:** Hocanın 2026 tanımı elimizde yok. Saat kısmı 2020 videosundaki ödeve, butonla ±15 dk ayarı bu dönem yapılmış bir örnek projeye dayanıyor. Tanımı bulursan önce bununla karşılaştır.

## 1. Program ne yapıyor?

- LCD'nin 1. satırının ilk 8 sütununda `SS:DD:sn` biçiminde saat görünür, `00:00:00`'dan başlar.
- Timer0 saniyede bir kesme üretir, her kesmede saat 1 saniye ilerler. 23:59:59'dan sonra 00:00:00 gelir.
- SW1 saati 15 dakika ileri, SW2 15 dakika geri alır. Saniye değişmez.
- Bir basış = bir adım. Buton basılı tutulurken saat ekranda ilerlemeye devam eder.

**Ana fikir:** Saat, dakika ve saniye için üç ayrı değişken yok. Tek değişken var: `zaman`, gece yarısından beri geçen saniye. Örnek: 01:15:05 = 3600 + 15·60 + 5 = 4505.

## 2. Satır satır kod

### Başlık kısmı (9-42)

- **9-10** `uint32_t` ve `bool` tipleri. **11** Port ve timer adresleri. **12** `HWREG`. **13** `GPIO_O_LOCK`, `GPIO_O_CR`. **14** `INT_TIMER0A` kesme numarası.
- **15-18** TivaWare: saat ve gecikme, pinler, timer, kesme aç/kapat.
- **21-24** LCD pinleri, Ödev 1 ile aynı. **27-29** Butonlar, Ödev 2 ile aynı. Hepsi bit maskesi.
- **32** Bir gün 24 · 60 · 60 = 86400 saniye. **33** 15 dakika = 900 saniye. Adımı değiştirmek için yalnız bu satır değişir.
- **38** `zaman`: saatin kendisi. **39** `ekran_yenile`: "saat değişti, LCD'ye yaz" bayrağı. Başta `true`, böylece açılışta `00:00:00` hemen yazılır.
- `volatile`: bu iki değişkeni kesme değiştiriyor. Derleyiciye "her seferinde bellekten oku" der. Yazılmazsa derleyici eski değeri kullanabilir ve `main` değişikliği hiç görmeyebilir.
- **42** `onceki_durum`: butonların son bilinen hâli. Başta ikisi de bırakılmış (1).

### LCD fonksiyonları (45-117)

Ödev 1'deki fonksiyonların aynısı; yalnız `LCD_Iki_Hane` yeni.

- **45-48** `bekle_ms`: 40 MHz'de 13333 tur = 1 ms.
- **51-58** `LCD_Yarim`: `veri & 0xF0` üst 4 biti ayırır, E darbesiyle LCD'ye verir.
- **61-66** `LCD_Bayt`: önce üst 4 bit, sonra `<< 4` ile yukarı taşınan alt 4 bit.
- **69-73** `LCD_Komut`: RS = 0. **76-80** `LCD_Karakter`: RS = 1.
- **83-93** `LCD_Git`: 1. satır `0x80 + sutun`, 2. satır `0xC0 + sutun`.
- **96-100** `LCD_Iki_Hane`: 37 için `37 / 10 = 3`, `37 % 10 = 7`. `'0'` (48) eklenince rakamın ASCII kodu olur. 7 için 0 ve 7 çıkar, ekrana `07` yazılır.
- **103-117** `LCD_Baslat`: Ödev 1'deki başlatma sırası.

### `Saati_Yaz` (120-130)

- **122** `zaman` bir kez `t`'ye kopyalanır. Ekrana yazmak yaklaşık 18 ms sürer; arada kesme gelirse saat ve saniye farklı anlara ait olabilirdi.
- **124** 1. satırın başına git. Ekran silinmez, eski rakamların üstüne yazılır; bu yüzden titreme olmaz.
- **125** `t / 3600` = saat. **127** `(t / 60) % 60` = dakika. **129** `t % 60` = saniye.
- Örnek 4505: 4505/3600 = 1, (4505/60) % 60 = 75 % 60 = 15, 4505 % 60 = 5. Ekran `01:15:05`.

### `Timer_Kesmesi` (133-139): kesme fonksiyonu

- **135** Kesme bayrağını temizle. Temizlenmezse işlemci fonksiyondan çıkar çıkmaz yine buraya girer.
- **137** Bir saniye ekle. `% BIR_GUN`: 86399 + 1 = 86400, kalan 0. Yani 23:59:59'dan sonra 00:00:00.
- **138** Bayrağı kaldır. LCD'ye burada yazmıyoruz; bu işi `main` yapıyor.

### `Saati_Ayarla` (142-148)

- **144** Kesmeleri kapat. **145** Saniyeyi ekle, günü aşarsa başa dön. **147** Kesmeleri aç.
- 145. satır üç iş yapar: oku, topla, yaz. Okuma ile yazma arasında timer kesmesi gelseydi onun eklediği saniye kaybolurdu. Kapalıyken gelen kesme kaybolmaz, bekler ve 147'den sonra çalışır.

### `Butonlari_Kontrol_Et` (151-173)

- **153** İki pini birlikte oku. **155-158** Son bilinen hâlle aynıysa çık. Buton basılı tutulurken de buradan çıkılır, bu yüzden tekrar saymaz.
- **160-161** Bir değişiklik var: ark için 20 ms bekle, yeniden oku.
- **163-166** SW1 önce 1'di, şimdi 0: yeni basılmış, 900 saniye ekle.
- **167-170** SW2 için geri alma. Çıkarmak yerine 86400 - 900 = 85500 ekliyoruz. Bir tam gün eklemek saati değiştirmediği için sonuç 15 dk geri olur. `zaman` işaretsizdir; 00:05'ten doğrudan 900 çıkarsak eksiye düşemez, çok büyük bir sayıya dönerdi.
- **172** Yeni hâli sakla. Buton bırakılınca da yalnız bu satır iş yapar.

### `Timer_Baslat` (176-192)

- **178-181** Timer0'a saat ver, hazır olmasını bekle.
- **183** 32 bitlik, periyodik: sıfıra inince kendini yeniden yükler.
- **184** Sayılacak değer 40 000 000 - 1. Timer 0'ı da saydığı için 1 çıkarılır. 40 MHz'de 40 milyon çevrim = 1 saniye.
- **186** Kesme gelince çalışacak fonksiyon. **187** Timer'ın "süre doldu" kesmesine izin. **188** İşlemcinin kesme denetleyicisinde (NVIC) Timer0A'ya izin. **189** Bütün kesmelere genel izin.
- **191** Timer'ı başlat.

### `main` (194-231)

- **197** 40 MHz. **200-204** Port B ve F'yi aç, hazır olmalarını bekle. **206** LCD pinleri çıkış.
- **209-211** PF0 kilidini aç (Ödev 2'deki gibi). **214-215** Butonlar giriş, pull-up açık.
- **217** Önce LCD, **218** sonra timer başlar.
- **222-226** Bayrak kalkmışsa önce indir, sonra yaz. Ters sırada yapsaydık yazma sırasında gelen kesmenin bayrağını da silerdik.
- **228-229** Butonlara bak, 10 ms bekle.

## 3. Sorulabilecek sorular

**Saati neden `bekle_ms(1000)` ile yapmadınız?**
LCD'ye yazmak ve butonlara bakmak da zaman alır, her saniye biraz geri kalırdı. Timer donanımda sayar, programın ne yaptığından etkilenmez.

**Timer'a neden `SysCtlClockGet() - 1` yazdınız?**
Bir saniyede `SysCtlClockGet()` kadar çevrim var. Timer bu değerden 0'a kadar sayar, 0 da bir adımdır, bu yüzden 1 eksik yazılır.

**40 milyon sayısı timer'a sığar mı?** Evet. `TIMER_CFG_PERIODIC` 32 bittir, en çok yaklaşık 4,29 milyar. 16 bitlik kullansaydık en çok 65535 olurdu.

**Kesme bayrağını neden temizliyorsunuz?** Temizlenmezse aynı kesme sürekli yeniden çalışır, `main` ilerleyemez.

**LCD'ye neden kesmenin içinde yazmıyorsunuz?**
Yazma yaklaşık 18 ms sürer, kesme kısa olmalı. Ayrıca `main` LCD'ye bir baytın yarısını yollamışken kesme araya girip yazsaydı 4-bitlik parçalar karışır, ekran bozulurdu.

**`volatile` ne işe yarıyor?** Değişkeni kesme değiştiriyor. `volatile` derleyicinin onu önbelleğe alıp eski değeri kullanmasını önler.

**Neden kesmeleri kısa süre kapattınız?** `zaman`'ı hem kesme hem `main` değiştiriyor. Oku-topla-yaz işleminin ortasında kesme gelirse bir saniye kaybolur.

**Buna rağmen saniye kaçar mı?** Hayır, kesme yalnız birkaç çevrim kapalı. O sırada gelirse bekletilir, açılınca çalışır.

**Neden tek değişken?** 60'ta, 60'ta ve 24'te sıfırlama için iç içe `if` gerekmiyor; hepsini `% BIR_GUN` çözüyor. Butonla ayarlama da tek toplama oluyor.

**Üç değişkenle nasıl olurdu?** Saniye artar; 60 olunca sıfırlanıp dakika artar; dakika 60 olunca sıfırlanıp saat artar; saat 24 olunca sıfırlanır.

**23:50'de SW1'e basarsam?** 00:05 olur. **00:05'te SW2'ye basarsam?** 23:50 olur.

**İkisine aynı anda basarsam?** +15 ve -15 birbirini götürür, saat değişmez.

**Kart kapanınca saat ne olur?** `zaman` RAM'de olduğu için silinir, `00:00:00`'dan başlar. Kalıcı saat için pille çalışan Hibernation/RTC birimi gerekir.

**Kesme fonksiyonunun adresi nerede tutuluyor?** Kesme tablosunda. `TimerIntRegister` tabloyu RAM'e kopyalar ve Timer0A satırına `Timer_Kesmesi`'nin adresini yazar.

**Butonlar için neden kesme değil yoklama?** `main` zaten boşta dönüyor, 10 ms'de bir bakmak yeterli ve ark kontrolü kolay.

## 4. CCS'de açma ve yükleme

Bağlantılar Ödev 1 ile aynı, yeni tel yok.

> **Dikkat:** Yükleme karttaki önceki ödevin üzerine yazar. Geri dönmek için o projeyi yeniden yüklemen yeter.

1. **File > Import Project(s)** ile `Odev3_SAAT` klasörünü seç.
2. Listeden `Odev3_SAAT` projesini seç, **Build** de. 0 hata olmalı; `wchar_t`, `.rodata`, `.stack` uyarıları zararsız.
3. Kartı DEBUG girişinden bağla, **Run > Debug** de.
4. Program yüklenir ve `main` başında **durur**. **Continue (F5)** de ya da kartın RESET tuşuna bas.
5. Kodu değiştirirsen yeniden Build et, yoksa eski program yüklenir.

### Kartta denenecekler

- [ ] Açılışta `00:00:00` görünüyor ve saniye artıyor
- [ ] 1 dakika sonra `00:01:00`
- [ ] Telefon kronometresiyle 5 dakika karşılaştır: fark 1 saniyeden az
- [ ] SW1'e bas: 15 dk ileri. SW2'ye bas: 15 dk geri
- [ ] Bir butonu 5 sn basılı tut: tek adım değişiyor, saniye ilerlemeye devam ediyor
- [ ] Açılıştan hemen sonra SW2'ye bas: `23:45:..`. Sonra SW1: yeniden `00:00:..`
- [ ] Gece yarısı: `23:45:..` iken 15 dakika bekle, `23:59:59`'dan sonra `00:00:00`

Gece yarısını hızlı görmek için 38. satırdaki `zaman = 0` geçici olarak `zaman = 86390` yapılabilir; 10 saniye sonra döner. Denedikten sonra 0'a geri al.

Ekranda hiç yazı yoksa önce kontrast potansiyometresini çevir.
