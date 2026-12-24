# Ödev 4: Seri port (UART0). Kod açıklaması, sorular ve karta yükleme

Bu dosya sana çalışma notu; teslim edilecekler `.c` dosyası ve `baglanti_semasi.png`.

**Durum:** Kod derlendi, kesme tablosu doğru yerde. Mantığı bilgisayarda sahte bir UART ile sınandı. **Gerçek kartta henüz denenmedi.**

**Tanım hakkında:** Hocanın 2026 tanımı elimizde yok. İstenen davranış, bu dönem yapılmış bir örnek projeden çıkarıldı. Tanımı bulursan önce bununla karşılaştır.

## 1. Program ne yapıyor?

- Bilgisayar USB üzerinden karta bir karakter yollar.
- Kart, ASCII tablosunda ondan bir sonraki karakteri geri yollar: `A` → `B`, `a` → `b`, `1` → `2`.
- Ayar 9600 baud, 8N1: 8 veri biti, eşlik (parity) yok, 1 stop biti.

**Ana fikir:** Karakter aslında bir sayıdır. `A` = 65, `B` = 66. Bir sonraki harfi bulmak için sayıya 1 eklemek yeter.

## 2. Satır satır kod

### Başlık kısmı (10-24)

- **10-11** `uint8_t` ve `bool` tipleri. **12** `UART0_BASE`, `GPIO_PORTA_BASE` adresleri.
- **13-14** Saat ayarı ve pinler. **15** `GPIO_PA0_U0RX` ve `GPIO_PA1_U0TX` tanımları; bunlar projede `PART_TM4C123GH6PM` tanımlı olduğu için görünür. **16** UART fonksiyonları.
- **19-20** PA0 = RX (alma), PA1 = TX (gönderme). Bit maskesidir.
- **23** Hız. **24** Çerçeve: 8 bit, eşlik yok, 1 stop. `|` üç ayarı tek sayıda birleştirir.

### `UART_Baslat` (27-43)

- **30-31** Port A'ya ve UART0'a saat verilir. İkisi de gerekli: UART veriyi üretir, Port A onu pine çıkarır.
- **32-34** İkisi de hazır olana kadar bekler. Hazır olmadan ayar yapılırsa işlemci hataya düşebilir.
- **37-38** Bir pin birden çok işte kullanılabilir. Bu satırlar PA0'ı UART0'ın RX'ine, PA1'i TX'ine bağlar.
- **39** Pinlerin elektriksel ayarı: normal giriş/çıkış değil, çevre birimi yönetir.
- **42** Hız ve çerçeve ayarlanır. `SysCtlClockGet()` verilir çünkü 9600, işlemci saati bölünerek elde edilir. Bu fonksiyon sonunda UART'ı kendisi çalıştırır, ayrıca `UARTEnable` gerekmez.

### `Seri_Portu_Kontrol_Et` (46-57)

- **50-53** Yeni karakter var mı? Yoksa fonksiyondan hemen çık.
- **55** Karakteri oku. `UARTCharGet` 32 bit döndürür: alt 8 bit karakter, 8-11. bitler hata bilgisi. `(uint8_t)` yalnız karakteri alır.
- **56** 1 ekleyip geri yolla.

### `main` (59-70)

- **62** 40 MHz. **64** Seri portu hazırla. **66-69** Sürekli porta bak.

## 3. Sorulabilecek sorular

**UART nedir?** Veriyi tek hattan, bit bit yollayan seri haberleşme birimi. Ortak saat hattı yoktur; bu yüzden iki tarafın hızı önceden aynı seçilir.

**9600 baud ne demek?** Saniyede 9600 bit. Bir bit yaklaşık 104 µs sürer.

**8N1 ne demek? Bir karakter kaç bit tutar?** 8 veri, eşlik yok, 1 stop. Başta bir de start biti vardır, toplam 10 bit. Bir karakter yaklaşık 1,04 ms sürer, saniyede en çok 960 karakter gider.

**Hatta bitler hangi sırayla gider?** Hat boşta 1'dir. Start biti 0, sonra en düşük bitten başlayarak 8 veri biti, sonra stop biti 1. `A` = 65 = `01000001` için hatta `0 10000010 1` görülür.

**Eşlik biti ne işe yarar?** Tek bitlik hataları fark etmeye. Burada kullanmıyoruz.

**9600 nasıl elde ediliyor?** 40 000 000 / (16 · 9600) = 260,4167. Tam kısım 260, kesir kısmı 0,4167 · 64 ≈ 27. UART her biti 16 kez örneklediği için 16 var. Gerçek hız yaklaşık 9599,8 baud olur.

**Bilgisayarda başka hız seçersem?** Bitler yanlış anlarda okunur, ekranda anlamsız karakterler çıkar ya da hiçbir şey çıkmaz.

**`UARTCharsAvail` olmasa ne olur?** `UARTCharGet` karakter gelene kadar içeride bekler. Bu programda başka iş olmadığı için sonuç değişmezdi. Ama saat ya da LCD de olsaydı program orada takılırdı; bu yüzden önce bakıyoruz.

**İki karakter peş peşe gelirse kaybolur mu?** Hayır. UART'ın 16 karakterlik donanım kuyruğu (FIFO) var; döngü de bir karakterin gelme süresinden çok daha hızlı döner.

**Neden kesme kullanmadınız?** Programın tek işi porta bakmak, yoklama yeterli ve daha sade. Başka uzun işler olsaydı UART kesmesi daha uygun olurdu.

**`Z` yollarsam?** `[` gelir, çünkü ASCII'de 90'dan sonra 91 = `[` var. Harf başa dönmez. `9` → `:`, boşluk → `!`.

**Neden `gelen` `char` değil `uint8_t`?** Onunla sayı gibi işlem yapıyoruz; 0-255 arası işaretsiz tip bunun için uygun.

**255 gelirse?** 256 sekiz bite sığmaz, 0 gider.

**Enter'a basarsam?** Enter'ın kodu 13'tür, 14 geri gider. 14 görünmeyen bir karakterdir, satır başına geçilmez.

**Neden Port A ve UART0?** Kartta PA0/PA1, USB'ye çeviren yongaya (ICDI) hazır bağlıdır. Ek kablo ya da çevirici gerekmez.

**RX ile TX neden çapraz bağlanır?** Birinin gönderdiğini öbürü almalı: bilgisayarın TX'i kartın RX'ine gider.

## 4. CCS'de açma ve yükleme

Tel yok, yalnız USB kablosu. LCD bağlıysa sökmene gerek yok; bu program onu kullanmaz.

> **Dikkat:** Yükleme karttaki önceki ödevin üzerine yazar. Geri dönmek için o projeyi yeniden yüklemen yeter.

1. **File > Import Project(s)** ile `Odev4_SERIPORT` klasörünü seç.
2. Listeden `Odev4_SERIPORT` projesini seç, **Build** de. 0 hata olmalı; `wchar_t`, `.rodata`, `.stack` uyarıları zararsız.
3. Kartı DEBUG girişinden bağla, **Run > Debug** de.
4. Program yüklenir ve `main` başında **durur**. **Continue (F5)** de ya da kartın RESET tuşuna bas.

## 5. Seri terminalle deneme

**COM numarasını bul:** Başlat'a sağ tıkla > **Aygıt Yöneticisi** > **Bağlantı noktaları (COM ve LPT)**. `Stellaris Virtual Serial Port (COMx)` satırına bak. Bu dosya hazırlanırken bu bilgisayarda **COM7** görünüyordu; başka USB girişinde değişebilir. Bluetooth yazan COM portları kart değildir.

**Yol 1, PuTTY ile:**

1. Connection type: **Serial**, Serial line: `COM7`, Speed: `9600`.
2. Soldan **Connection > Serial**: Data bits 8, Stop bits 1, Parity **None**, Flow control **None**.
3. **Open** de ve `A` yaz. Ekranda yalnız `B` görünür. Yazdığın harf görünmez, çünkü ekrandaki yalnız karttan gelendir.

**Yol 2, program kurmadan PowerShell ile:** (COM numarasını kendine göre değiştir)

```powershell
$p = New-Object System.IO.Ports.SerialPort 'COM7', 9600, 'None', 8, 'One'; $p.Open(); $p.Write('Merhaba 129'); Start-Sleep -Milliseconds 300; $p.ReadExisting(); $p.Close()
```

Beklenen cevap: `Nfsibcb!23:`

Bir COM portunu aynı anda tek program açabilir. "Erişim engellendi" hatası alırsan öbür terminali kapat.

### Kartta denenecekler

- [ ] `A` → `B`, `a` → `b`, `1` → `2`
- [ ] `Merhaba 129` → `Nfsibcb!23:`
- [ ] `Z` → `[`, `9` → `:`
- [ ] Bir tuşu basılı tut: cevaplar sürekli gelir, takılmaz
- [ ] RESET'e bas, yeniden yaz: çalışmaya devam eder
- [ ] Terminali bilerek 115200 yap: cevap bozulur ya da gelmez. Sonra 9600'e geri al

Hiç cevap yoksa sırayla bak: program `main` başında mı duruyor (F5), COM numarası doğru mu, hız 9600 mü, Flow control None mı.
