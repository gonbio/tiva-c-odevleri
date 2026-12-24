# Ödev 5: Saat ve seri port. Kod açıklaması, sorular ve karta yükleme

Bu dosya sana çalışma notu; teslim edilecekler `.c` dosyası ve `baglanti_semasi.png`.

**Durum:** Kod derlendi, kesme tablosu doğru yerde. Mantığı bilgisayarda sahte LCD, timer, buton ve UART ile sınandı. **Gerçek kartta henüz denenmedi.**

**Tanım hakkında:** Hocanın 2026 tanımı elimizde yok. İstenen davranış, bu dönem yapılmış bir örnek projeden çıkarıldı. Tanımı bulursan önce bununla karşılaştır.

## 1. Program ne yapıyor?

- LCD 1. satırda Ödev 3'teki saat: `SS:DD:sn`, SW1 +15 dk, SW2 -15 dk.
- Bilgisayardan `#12:34:56` satırı gelince saat 12:34:56 olur. 2. satır değişmez.
- Başka bir satır gelince LCD'nin 2. satırına yazılır. 16 karakterden uzunsa ilk 16'sı görünür, eski yazı silinir. Boş satır 2. satırı temizler.
- Hatalı saat (ör. `#25:00:00`) saati değiştirmez, metin gibi 2. satırda görünür. Böylece neyi yanlış yazdığını görürsün.
- Satır, `\n` (satır sonu) karakteriyle biter. O gelmeden hiçbir şey olmaz. `\r` gelirse atılır.

**Ana fikir:** Karakterin yolu şöyle:

`PC → UART donanım FIFO'su (16) → UART_Kesmesi → kuyruk (128) → main → mesaj (16) → saat ya da metin → LCD`

Kesme yalnız karakteri kuyruğa koyar. Satırı anlamak ve LCD'ye yazmak `main`'in işi.

**Neden kuyruk gerekli?** 9600 baud'da yaklaşık 1,04 ms'de bir karakter gelir, donanım FIFO'su 16 karakter tutar; yani 17 ms'de dolar. Saati yazmak 18 ms, 2. satırı yazmak 34 ms, ark beklemesi 20 ms sürer. Yalnız yoklama yapsaydık bu sırada gelen karakterler kaybolurdu.

**Neden 128?** Bir döngünün en uzun hâli 18 + 34 + 20 + 10 = 82 ms, bu sürede en çok 79-80 karakter gelir. 128 yeter. Aralıksız 400 bin karakterlik sınamada kuyrukta en çok 80 karakter birikti, kayıp olmadı. Aynı sınama kesmesiz yapıldığında karakter kayboldu.

**Ardı ardına iki satır gelirse:** İkisi de sırayla işlenir, hiçbiri kaybolmaz. Ama LCD'ye yalnız en son metin yazılır; arada kalan metin hiç görünmeyebilir. Biri saat, öbürü metinse ikisi de etkisini gösterir.

## 2. Satır satır kod

Saat, LCD ve buton fonksiyonları Ödev 3'tekilerin aynısı; burada kısa geçiliyor. Yeni kısımlar kalın başlıklı.

### Başlık kısmı (13-71)

- **13-24** Kütüphaneler. `pin_map.h` PA0/PA1'in UART tanımları, `uart.h` UART fonksiyonları için.
- **27-35** LCD ve buton pinleri. **38-41** Seri port ayarları, Ödev 4 ile aynı.
- **44** Kuyruk boyu. **45** LCD satırı 16 karakter. **46** `#SS:DD:SN` 9 karakterdir. **47** "Bu iki karakter rakam değil" anlamına gelen sayı.
- **50-53** Zaman sabitleri. **56-57** `zaman` ve `ekran_yenile`.
- **60** `kuyruk`: gelen karakterlerin beklediği dizi. **61** `yazma`: kesmenin koyacağı yer. **62** `okuma`: `main`'in alacağı yer. İkisi eşitse kuyruk boştur. Kesme ile `main` ortak kullandığı için `volatile`.
- **65-66** `mesaj`: o an gelmekte olan satır ve uzunluğu.
- **67-68** `metin`: LCD'ye yazılacak bitmiş satır ve "yaz" bayrağı. `mesaj`'dan ayrı, çünkü LCD'ye yazılmadan önce yeni satırın başı `mesaj`'a gelmiş olabilir.
- **71** Butonların son hâli.

### LCD ve saat fonksiyonları (73-180)

- **74-77** `bekle_ms`. **80-95** `LCD_Yarim` ve `LCD_Bayt`: baytı 4'er bitlik iki parçada yollar. **98-109** `LCD_Komut` (RS = 0), `LCD_Karakter` (RS = 1).
- **112-122** `LCD_Git`. **125-129** `LCD_Iki_Hane`. **132-146** `LCD_Baslat`. **149-159** `Saati_Yaz`.
- **162-171** `Metni_Yaz` (yeni): 2. satırın başına gider, 16 karakterin hepsini yazar. Kalan yerler boşluk olduğu için eski yazı silinir.
- **174-180** `Timer_Kesmesi`: saniyeyi artırır, bayrağı kaldırır.

### **`UART_Kesmesi` (183-201)**

- **188** Hangi UART kesmesinin geldiğini oku (`UARTIntStatus`) ve onu temizle.
- **190** Donanım FIFO'sunda karakter olduğu sürece dön. Bir kesmede birden çok karakter alınabilir.
- **192** Karakteri oku. `(char)` üstteki hata bitlerini atar.
- **193** Bir sonraki yeri hesapla. `% 128`: 127'den sonra 0'a döner. Bu yüzden dizinin dışına hiç çıkılmaz.
- **195** Sonraki yer `okuma`'ya eşitse kuyruk doludur, karakter atılır. Aksi hâlde okunmamış karakterlerin üstüne yazardık.
- **197-198** Önce karakteri koy, sonra `yazma`'yı ilerlet. Sıra önemli: `yazma` ilerlediği anda `main` o karakteri okuyabilir.

### **`Iki_Rakam` (204-214)**

- **206-207** Yan yana iki karakter. **209-212** Biri rakam değilse 99 döndür. 99 zaten saat, dakika ve saniye sınırlarını aştığı için mesaj geçersiz sayılır.
- **213** `'3'` = 51, `'0'` = 48, fark 3. `'3','4'` için 3 · 10 + 4 = 34.

### **`Saat_Mesajini_Dene` (217-237)**

- **221-224** Biçim: uzunluk tam 9 mu, başta `#`, 3. ve 6. yerde `:` var mı? (0'dan sayarak)
- **226-228** Saat 1. yerde, dakika 4. yerde, saniye 7. yerde başlar.
- **229-232** Sınırlar: saat 0-23, dakika ve saniye 0-59.
- **234** Hepsini saniyeye çevir. 12:34:56 = 43200 + 2040 + 56 = 45296. **235** Ekran yenilensin. **236** "Bu bir saat mesajıydı."

### **`Mesaji_Isle` (240-261)**

- **244-247** Saat mesajıysa iş bitti.
- **249-259** Değilse 16 karakterlik `metin` dizisini doldur: önce mesaj, kalan yerlere boşluk.
- **260** LCD'ye yazılsın diye bayrağı kaldır.

### **`Seri_Portu_Kontrol_Et` (264-284)**

- **268** Kuyrukta karakter olduğu sürece dön. **270-271** Karakteri al, `okuma`'yı ilerlet.
- **273-277** `\n` geldi: satır bitti, işle, yeni satır için uzunluğu sıfırla.
- **278-282** `\r` değilse ve yer varsa `mesaj`'a ekle. 16'dan sonrası atılır, dizi taşmaz.

### Butonlar ve timer (287-337)

- **287-293** `Saati_Ayarla`: oku-topla-yaz işlemi kesmeler kapalıyken yapılır.
- **296-318** `Butonlari_Kontrol_Et`: yeni basış, 20 ms ark beklemesi, tek adım.
- **321-337** `Timer_Baslat`: saniyede bir kesme.

### **`UART_Baslat` (340-360)**

- **342-354** Ödev 4 ile aynı: saat ver, bekle, pinleri bağla, 9600 8N1.
- **357** UART0 kesmesi gelince `UART_Kesmesi` çalışsın.
- **358** İki kesme nedeni açılır:
  - `UART_INT_RX`: FIFO'da 8 karakter birikti (16'nın yarısı, varsayılan ayar).
  - `UART_INT_RT`: FIFO'da karakter var ama 32 bit süresi (yaklaşık 3,3 ms) yenisi gelmedi. Bu olmasa 8'den kısa mesajların sonu FIFO'da beklerdi.
- **359** İşlemcinin kesme denetleyicisinde (NVIC) UART0'a izin.

### `main` (362-407)

- **365-383** Saat, portlar, PF0 kilidi, butonlar. Ödev 3 ile aynı.
- **385-387** LCD, UART, timer. Genel kesme izni (`IntMasterEnable`) `Timer_Baslat` içinde.
- **391** Gelen karakterleri işle. **393-397** Saat değiştiyse yaz. **398-402** Metin değiştiyse yaz. **404-405** Butonlara bak, 10 ms bekle.

## 3. Sorulabilecek sorular

**Ödev 4'te kesme yoktu, burada neden var?** Orada tek iş porta bakmaktı. Burada LCD yazımı ve ark beklemesi 17 ms'den uzun sürebiliyor; bu sürede 16'lık FIFO dolar ve karakter kaybolur.

**Kesme varken kuyruk neden gerekli?** Kesme karakteri alır ama işleyemez, çünkü `main` o anda LCD'ye yazıyor olabilir. Karakterler sıralarını bozmadan bir yerde beklemeli.

**Mesajı neden kesmenin içinde LCD'ye yazmadınız?** 34 ms sürer, kesme kısa olmalı. Ayrıca `main` bir baytın yarısını yollamışken araya girerse LCD'ye giden parçalar karışır.

**Halka kuyruk (ring buffer) nedir?** Sonuna gelince başa dönen dizi. Yazan ve okuyan ayrı sayaç kullanır, karakterleri kaydırmak gerekmez.

**Kuyruktan okurken neden kesmeyi kapatmadınız?** `yazma`'yı yalnız kesme, `okuma`'yı yalnız `main` değiştiriyor. İkisinin değiştirdiği ortak bir sayaç yok.

**Kuyruk dolarsa?** Yeni karakter atılır, eskiler korunur. 9600 baud'da en çok 80 karakter biriktiği için olmaz. 115200'de aralıksız veri gelirse dolabilir.

**128 yerin hepsi kullanılıyor mu?** En çok 127'si. Hepsi dolsaydı `yazma == okuma` olurdu ve boş kuyruktan ayırt edilemezdi.

**Mesaj neden `#` ile başlıyor?** Saat ayarını düz metinden ayırmak için.

**`12:34:56` yollarsam (`#` yok)?** Metin sayılır, 2. satıra yazılır.

**`#9:05:00` yollarsam?** Uzunluk 8 olduğu için geçersiz, metin olarak görünür. Doğrusu `#09:05:00`.

**`\r` neden atılıyor?** Windows programları satır sonunda çoğunlukla `\r\n` yollar. Atılmasa saat mesajı 10 karakter olur ve geçersiz sayılır, metinde de anlamsız bir işaret görünürdü.

**1000 karakterlik bir satır gelirse?** İlk 16'sı saklanır, kalanı `\n`'e kadar atılır. Dizi taşmaz.

**234. satırda kesmeyi neden kapatmadınız?** Eski değer okunmuyor, doğrudan yenisi yazılıyor ve bu tek adımda oluyor. `Saati_Ayarla` ise eski değeri okuyup topladığı için kapatıyor.

**Ayarladıktan sonra ilk saniye tam mı sürer?** Hayır, timer'a dokunulmuyor. Saniye değişimi ayardan sonraki 1 saniye içinde herhangi bir anda gelir. Hata 1 saniyeden azdır. Tam istenirse `TimerLoadSet` yeniden çağrılıp sayaç baştan başlatılabilir.

**İki kesme aynı anda gelirse?** Öncelikleri eşit, biri bitince öbürü çalışır. İkisi de çok kısa.

**Kart PC'ye bir şey yolluyor mu?** Hayır. TX hazır ama bu ödevde kullanılmıyor.

**Türkçe karakter yollarsam?** LCD'nin tablosunda yok, başka işaretler görünür.

Saat, timer ve butonlarla ilgili sorular için Ödev 3'ün, UART ve baud için Ödev 4'ün `ACIKLAMA.md` dosyasına da bak.

## 4. CCS'de açma ve yükleme

Bağlantılar Ödev 1 ile aynı, yeni tel yok.

> **Dikkat:** Yükleme karttaki önceki ödevin üzerine yazar. Geri dönmek için o projeyi yeniden yüklemen yeter.

1. **File > Import Project(s)** ile `Odev5_SAAT_UART` klasörünü seç.
2. Listeden `Odev5_SAAT_UART` projesini seç, **Build** de. 0 hata olmalı; `wchar_t`, `.rodata`, `.stack` uyarıları zararsız.
3. Kartı DEBUG girişinden bağla, **Run > Debug** de.
4. Program yüklenir ve `main` başında **durur**. **Continue (F5)** de ya da kartın RESET tuşuna bas.

## 5. Seri terminalle deneme

**COM numarasını bul:** Başlat'a sağ tıkla > **Aygıt Yöneticisi** > **Bağlantı noktaları (COM ve LPT)** > `Stellaris Virtual Serial Port (COMx)`. Bu dosya hazırlanırken **COM7** görünüyordu; başka USB girişinde değişebilir.

**Yol 1, PowerShell ile (önerilen):** `WriteLine` satır sonuna `\n`'i kendisi ekler. COM numarasını kendine göre değiştir.

Portu aç:

```powershell
$p = New-Object System.IO.Ports.SerialPort 'COM7', 9600, 'None', 8, 'One'; $p.Open()
```

Saati ayarla:

```powershell
$p.WriteLine('#12:34:56')
```

Bilgisayarın saatini yolla:

```powershell
$p.WriteLine('#' + (Get-Date -Format 'HH\:mm\:ss'))
```

2. satıra yaz:

```powershell
$p.WriteLine('Merhaba')
```

İki satırı peş peşe yolla:

```powershell
$p.Write("#08:00:00`nGunaydin`n")
```

İşin bitince portu kapat:

```powershell
$p.Close()
```

Hepsini aynı pencerede çalıştır; `$p` başka pencerede tanımlı olmaz.

**Yol 2, PuTTY ile:** Serial, `COM7`, 9600; **Connection > Serial** altında 8 / 1 / None / Flow control None. Yazdığın görünmez, çünkü kart geri yollamıyor. **Enter yalnız `\r` yollar, satırı bitirmez; satır sonu için Ctrl+J bas.**

**Başka terminallerde** satır sonu ayarını `LF` ya da `CR+LF` seç. Yalnız `CR` çalışmaz.

Bir COM portunu aynı anda tek program açabilir. "Erişim engellendi" hatası alırsan öbür terminali kapat.

### Kartta denenecekler

- [ ] Açılışta `00:00:00`, saniye artıyor, 2. satır boş
- [ ] `#12:34:56` → saat 12:34:56'dan devam ediyor
- [ ] `#23:59:55` → 5 saniye sonra `00:00:00`
- [ ] `Merhaba` → 2. satırda; saat ilerlemeye devam ediyor
- [ ] 16'dan uzun bir yazı → ilk 16 karakter; ardından `ab` → eski yazıdan iz kalmıyor
- [ ] Boş satır (`$p.WriteLine('')`) → 2. satır temizleniyor
- [ ] `#25:00:00` → saat değişmiyor, 2. satırda `#25:00:00` görünüyor
- [ ] İki satırı peş peşe yolla → saat 08:00:00, 2. satırda `Gunaydin`
- [ ] SW1 ve SW2 hâlâ ±15 dk; butona basarken metin yolla: ikisi de çalışıyor

Hiç tepki yoksa sırayla bak: program `main` başında mı duruyor (F5), COM numarası doğru mu, hız 9600 mü, satır sonunda `\n` gidiyor mu. Yalnız ilk mesaj yanlış çıktıysa önceden yarım kalmış karakterler vardır, yeniden yolla.
