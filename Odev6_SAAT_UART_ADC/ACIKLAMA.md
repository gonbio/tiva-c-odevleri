# Ödev 6: Saat, seri port ve iç sıcaklık sensörü. Kod açıklaması, sorular ve karta yükleme

Bu dosya sana çalışma notu; teslim edilecekler `.c` dosyası ve `baglanti_semasi.png`.

**Durum:** Kod derlendi, kesme tablosu doğru yerde. Mantığı bilgisayarda sahte LCD, timer, buton, UART ve ADC ile sınandı. **Gerçek kartta henüz denenmedi.**

**Tanım hakkında:** Hocanın 2026 tanımı elimizde yok. İstenen davranış, bu dönem yapılmış bir örnek projeden çıkarıldı. Tanımı bulursan önce bununla karşılaştır.

## 1. Program ne yapıyor?

```
12:34:56 Merhaba      <- saat ve PC'den gelen metnin ilk 7 karakteri
T:26C ADC:2010        <- yonga sıcaklığı ve ham ADC değeri
```

- Saniyede bir sıcaklık ölçülür, LCD'nin 2. satırına yazılır ve PC'ye `ADC:2010,T:26` satırı gider.
- `#12:34:56` satırı saati ayarlar, SW1 +15 dk, SW2 -15 dk. Ödev 5 ile aynı.
- Başka bir satır gelince ilk 7 karakteri saatin sağında görünür. Boş satır orayı temizler.
- Hatalı saat (ör. `#25:00:00`) saati değiştirmez, metin gibi görünür: `#25:00:`.

**Neden 7 karakter?** LCD satırı 16: saat 8, boşluk 1, geriye 7 kalır.

**Ölçümün yolu:**

`timer kesmesi → olcum_zamani → main ölçümü başlatır → ADC 4 örnek alır → main sonraki turda sonucu alır → LCD ve PC`

**Döngü süresi hesabı:** LCD'ye bir bayt yaklaşık 2 ms sürer.

| İş | Süre |
|---|---|
| Saat (1 komut + 8 karakter) | 18 ms |
| Metin (1 + 7) | 16 ms |
| 2. satır (1 + 16) | 34 ms |
| Ark beklemesi | 20 ms |
| Tur sonu beklemesi | 10 ms |

Hepsi aynı tura denk gelseydi 98 ms olurdu. İlk yazışta böyleydi ve sınamada çok kısa (yaklaşık 80 ms) iki basış kaçtı. Şimdi bir turda en çok bir LCD yazımı var; en uzun tur 34 + 20 + 10 = 64 ms. Aralıksız 400 bin karakterlik sınamada kuyrukta en çok 64 karakter birikti (sınır 127), kayıp olmadı.

**PC'ye gönderim döngüyü bekletiyor mu?** Hayır. `UARTCharPut` yalnız TX FIFO doluysa bekler. En uzun mesaj `ADC:4095,T:-99\n` 15 karakter, FIFO 16. Önceki mesaj 1 saniye önce gittiği için FIFO boştur.

## 2. Satır satır kod

Ödev 5'ten gelen kısımlar kısa geçiliyor, yeni kısımlar kalın başlıklı.

### Başlık kısmı (16-86)

- **16-28** Kütüphaneler. Yeni olan `adc.h`.
- **31-45** LCD, buton ve seri port ayarları.
- **48** Kullanılan ADC örnek dizisi (SS1). **49** Örnek sayısı.
- **52-57** Boylar. `METIN_BOY` 7, `METIN_SUTUN` 9 (0'dan sayınca; 8. sütun boşluk).
- **60-63** Zaman sabitleri. **66-68** Kesme ile `main`'in ortak bayrakları; `olcum_zamani` yeni. Başta `true`, böylece ilk ölçüm hemen yapılır.
- **71-73** Kuyruk. **76-79** Gelen satır ve ekrana yazılacak metin.
- **80-81** Ölçüm sonuçları. `int32_t` işaretli türdür, eksi değer tutabilir.
- **82-83** `cikti`: LCD'ye ya da PC'ye gidecek satırın kurulduğu dizi ve uzunluğu.

### LCD ve saat (88-174)

- **89-92** `bekle_ms`. **95-124** Baytı iki yarıda yollama, komut ve karakter. **127-137** `LCD_Git`. **140-144** `LCD_Iki_Hane`. **147-161** `LCD_Baslat`. **164-174** `Saati_Yaz`.
- **177-186** `Metni_Yaz`: artık 1. satır 9. sütundan başlayıp 7 karakter yazar.

### **Satır kurma: `Karakter_Ekle`, `Yazi_Ekle`, `Sayi_Ekle` (189-230)**

- **191-195** Yer varsa karakteri `cikti`'nın sonuna koyar, uzunluğu artırır. Dizi taşmaz.
- **203-206** Yazının karakterlerini sırayla ekler. C'de `"T:"` gibi yazıların sonunda gizli bir 0 vardır, döngü orada durur.
- **212-216** Sayı eksiyse `-` koyar, sonra artıya çevirir.
- **217-228** Binler, yüzler, onlar basamağı yalnız sayı o kadar büyükse yazılır; başta gereksiz sıfır çıkmaz.
- **229** Birler basamağı hep yazılır, sayı 0 olsa bile `0` görünür.
- Örnek 2010: 2010/1000 = 2, (2010/100) % 10 = 0, (2010/10) % 10 = 1, 2010 % 10 = 0.

### **`Olcumu_Yaz` (233-252)**

- **237** Satırı baştan kur. **238-241** `T:`, sıcaklık, `C ADC:`, ADC değeri.
- **242-245** 16 karaktere kadar boşluk. Sayı kısalınca eski rakam bu yüzden ekranda kalmaz.
- **247-251** 2. satıra yaz.

### **`Olcumu_Yolla` (255-270)**

- **259-264** `ADC:2010,T:26` ve satır sonu. **266-269** Karakterleri tek tek UART'a ver.

### Kesmeler ve mesajlar (272-384)

- **273-280** `Timer_Kesmesi`: saniyeyi artırır, iki bayrağı kaldırır (**279** yeni).
- **283-301** `UART_Kesmesi`: karakterleri kuyruğa koyar.
- **304-314** `Iki_Rakam`. **317-337** `Saat_Mesajini_Dene`. **340-361** `Mesaji_Isle`: saat değilse ilk 7 karakteri `metin`'e alır. **364-384** `Seri_Portu_Kontrol_Et`.

### **`Olcumu_Al` (387-401)**

- **389** 4 örnek için yerel dizi.
- **391** "Ölçüm bitti" bayrağını indir. Unutulursa `main` her turda ölçüm bitmiş sanır.
- **392** 4 örneği ADC'nin FIFO'sundan diziye al.
- **394** Ortalama. Tam sayı bölmesi küsuratı atar.
- **397** Sıcaklık. ADC 2010 için: 2475 · 2010 / 4096 = 1214, 1475 - 1214 = 261, 261 / 10 = 26 °C.
- **399-400** LCD'ye yaz, PC'ye yolla.

### Butonlar, timer, UART (404-477)

- **404-410** `Saati_Ayarla`. **413-435** `Butonlari_Kontrol_Et`. **438-454** `Timer_Baslat`. **457-477** `UART_Baslat`.

### **`ADC_Baslat` (480-497)**

- **482-485** ADC0'a saat ver, hazır olmasını bekle.
- **488** SS1'i program tetiklesin (`ADC_TRIGGER_PROCESSOR`), öncelik 0 (en yüksek).
- **491-493** İlk üç adım: iç sıcaklık sensöründen (`TS`) örnek al.
- **494** 4. adım: örnek al, bitince bayrağı kaldır (`IE`), dizi burada biter (`END`).
- **496** Diziyi çalışır hâle getir. Ayarlar bundan önce yapılır.

### `main` (499-556)

- **502-520** Saat, portlar, PF0 kilidi, butonlar. **522-525** LCD, UART, ADC, timer.
- **529** Gelen karakterleri işle.
- **531-535** 1 saniye dolduysa ölçümü başlat. Bitmesi beklenmez.
- **538-551** `if / else if`: önce saat, sonra biten ölçüm, sonra metin. Bir turda yalnız biri yazılır. Bayrağı kalkık kalan iş sonraki turda yapılır, kaybolmaz.
- **543** `ADCIntStatus`: ölçüm bitti mi diye bakar, bitmediyse geçer.
- **553-554** Butonlar ve 10 ms bekleme.

## 3. Sorulabilecek sorular

**Sıcaklık formülü nereden geliyor?** İşlemcinin veri kitabından (TM4C123GH6PM datasheet, ADC bölümü): `T = 147,5 - 75 · (VREFP - VREFN) · ADC / 4096`. Kartta referans 3,3 V, 75 · 3,3 = 247,5. Ondalıklı sayı kullanmamak için hepsi 10 ile çarpılıp en sonda 10'a bölündü.

**ADC artınca sıcaklık neden düşüyor?** Bu sensörün gerilimi sıcaklık arttıkça azalır; formüldeki eksi işareti ondan.

**Gösterilen sıcaklık odanın sıcaklığı mı?** Hayır, işlemci yongasının içi. Çalışan yonga ısındığı için genelde odadan sıcaktır. Sensör de kaba bir sensördür, birkaç derece sapabilir. Oda için LM35 gibi harici sensör gerekir.

**12 bit ne demek?** Sonuç 0-4095 arası, 2¹² = 4096 basamak. 3,3 V / 4096 ≈ 0,8 mV'luk adımlar. Sıcaklıkta 1 adım ≈ 0,06 °C.

**Sensör hangi pinde?** Hiçbirinde, yonganın içinde. `ADC_CTL_TS` onu seçer. Dışarıdan ölçseydik bir ADC pini ve `ADC_CTL_CHx` gerekirdi.

**Neden SS1?** ADC'de dört örnek dizisi var: SS0 8, SS1 ve SS2 4, SS3 1 örnek alır. 4 örnek için SS1 tam uyuyor; SS2 de olurdu.

**Neden 4 örnek?** Tek ölçüm gürültüyle oynar, ortalama bunu azaltır. 4'e bölmek de kolay.

**Ölçümü neden `while` ile beklemediniz?** ADC bir nedenle bitirmezse program sonsuza kadar takılırdı. Şimdi saat ve butonlar çalışmaya devam eder.

**Neden ADC kesmesi kullanmadınız?** Saniyede bir ölçüm var, sonuç bekleyebilir. Bayrağa bakmak yeterli ve daha sade. UART'ta kesme şart, çünkü orada karakterler kaybolur.

**`ADCIntStatus`'taki `false` nedir?** Ham bayrağı oku demek. ADC kesmesini açmadığımız için `true` hep 0 verirdi.

**`ADC_CTL_IE` kesme demek değil mi?** Yalnız "bitti" bayrağını kaldırır. İşlemciye kesme gitmesi için ayrıca `ADCIntEnable` ve `IntEnable` gerekirdi.

**`ADCIntClear` unutulursa?** Bayrak hep kalkık kalır; aynı sonuç durmadan yazılır ve gönderilir, metne sıra gelmez.

**`adc_degeri` neden `uint32_t` değil?** ADC 2442'yi geçince 1475 - ... eksiye düşer (0 °C altı). İşaretsiz türde eksi yerine 4 milyar civarı bir sayı çıkardı. `int32_t` ile doğru hesaplanır.

**2475 · 4095 taşar mı?** 10 135 125 eder, `int32_t` 2 milyarı aşar. Taşmaz.

**25,9 neden 25 görünüyor?** Tam sayı bölmesi yuvarlamaz, küsuratı atar.

**Neden `sprintf` yok?** Yığını (stack) çok kullanır, programı büyütür. Burada rakamları kendimiz ayırıyoruz.

**`'0' + rakam` ne yapıyor?** Rakamın ASCII kodunu bulur: `'0'` = 48, 48 + 5 = 53 = `'5'`.

**Neden aynı `cikti` dizisi iki işte kullanılıyor?** Önce LCD satırı kurulup yazılıyor, sonra PC satırı kuruluyor. İkisini de yalnız `main` sırayla kullandığı için karışmaz.

**Saat neden önce, metin en son?** Saat ve ölçüm saniyede bir gelir, işi biter. PC'den durmadan metin gelseydi ve metin önce olsaydı ölçüme sıra gelmeyebilirdi.

**PC'ye giden veri LCD'dekiyle aynı mı?** Evet, aynı ölçümün sonucu.

Saat, timer ve butonlar için Ödev 3'ün, UART ve baud için Ödev 4'ün, kuyruk ve mesajlar için Ödev 5'in `ACIKLAMA.md` dosyasına da bak.

## 4. CCS'de açma ve yükleme

Bağlantılar Ödev 1 ile aynı, yeni tel yok.

> **Dikkat:** Yükleme karttaki önceki ödevin üzerine yazar. Geri dönmek için o projeyi yeniden yüklemen yeter.

1. **File > Import Project(s)** ile `Odev6_SAAT_UART_ADC` klasörünü seç.
2. Listeden `Odev6_SAAT_UART_ADC` projesini seç, **Build** de. 0 hata olmalı; `wchar_t`, `.rodata`, `.stack` uyarıları zararsız.
3. Kartı DEBUG girişinden bağla, **Run > Debug** de.
4. Program yüklenir ve `main` başında **durur**. **Continue (F5)** de ya da kartın RESET tuşuna bas.

## 5. Seri terminalle deneme

**COM numarasını bul:** Başlat'a sağ tıkla > **Aygıt Yöneticisi** > **Bağlantı noktaları (COM ve LPT)** > `Stellaris Virtual Serial Port (COMx)`. Bu dosya hazırlanırken **COM7** idi; başka USB girişinde değişebilir.

**Yol 1, PowerShell ile (önerilen).** Hepsini aynı pencerede çalıştır.

Portu aç (3 saniye veri gelmezse okuma hata versin, takılmasın):

```powershell
$p = New-Object System.IO.Ports.SerialPort 'COM7', 9600, 'None', 8, 'One'; $p.ReadTimeout = 3000; $p.Open()
```

Karttan 5 ölçüm oku. İlk satır yarım gelebilir:

```powershell
$p.DiscardInBuffer(); 1..5 | ForEach-Object { $p.ReadLine() }
```

Şuna benzer satırlar saniyede bir gelmeli (sayılar farklı olabilir): `ADC:2010,T:26`

Saati ayarla:

```powershell
$p.WriteLine('#12:34:56')
```

Bilgisayarın saatini yolla:

```powershell
$p.WriteLine('#' + (Get-Date -Format 'HH\:mm\:ss'))
```

Saatin sağına yaz:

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

**Yol 2, PuTTY ile:** Serial, `COM7`, 9600; **Connection > Serial** altında 8 / 1 / None / Flow control None. Ölçümler kendiliğinden akar. Kart yalnız `\n` yolladığı için satırlar merdiven gibi kayarsa **Terminal > Implicit CR in every LF** seçeneğini işaretle. Yazarken **Enter satırı bitirmez, Ctrl+J bas.** Yazdığın görünmez, kart geri yollamıyor.

Bir COM portunu aynı anda tek program açabilir. "Erişim engellendi" hatası alırsan öbür terminali kapat.

### Kartta denenecekler

- [ ] Açılışta saat `00:00:00`'dan başlıyor, 2. satırda hemen `T:..C ADC:....` çıkıyor
- [ ] Sıcaklık akla yatkın (oda sıcaklığı ya da biraz üstü) ve ADC değeri az oynuyor
- [ ] İşlemciye parmağınla bir süre dokun: sıcaklık değişiyor, **artınca ADC azalıyor**
- [ ] PC'de saniyede bir `ADC:x,T:y` satırı, LCD'deki değerle aynı
- [ ] `#12:34:56` → saat oradan devam ediyor, ölçüm sürüyor
- [ ] `#23:59:55` → 5 saniye sonra `00:00:00`
- [ ] `Merhaba` → saatin sağında; ardından `ab` → eski yazıdan iz kalmıyor
- [ ] `Gunaydin` → `Gunaydi` (7 karakter); boş satır → temizleniyor
- [ ] `#25:00:00` → saat değişmiyor, sağda `#25:00:`
- [ ] SW1 ve SW2 ±15 dk; hızlı kısa basışlar da sayılıyor

Hiç tepki yoksa sırayla bak: program `main` başında mı duruyor (F5), COM numarası doğru mu, hız 9600 mü, satır sonunda `\n` gidiyor mu.
