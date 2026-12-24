# İleri Mikroişlemciler ödevleri

İleri Mikroişlemciler dersi için TM4C123GH6PM (Tiva C) üzerinde yazılmış C programları.

- **Kart:** EK-TM4C123GXL LaunchPad
- **Ortam:** Code Composer Studio 21.1, TI Arm Clang 5.1.1, TivaWare 2.2.0.295
- **LCD:** 16x2, HD44780 uyumlu, 4-bit mod. LCD fonksiyonları ödevlerin içinde yazıldı, hazır LCD kütüphanesi kullanılmadı.

## Ödevler

| Ödev | Ne yapıyor? | Kartta denendi mi? | Açıklama |
|---|---|---|---|
| [1: LCD](Odev1_LCD) | Ad ve numarayı ortalı yazar, sonra ekranda yazı kaydırır | Evet, 24 Aralık 2026 | [ACIKLAMA](Odev1_LCD/ACIKLAMA.md) |
| [2: LED](Odev2_LED) | İki butonla kırmızı LED'in yanma ve sönme süresini 100-2000 ms arasında ayarlar | **Hayır** | [ACIKLAMA](Odev2_LED/ACIKLAMA.md) |
| [3: Saat](Odev3_SAAT) | Timer kesmesiyle LCD'de `SS:DD:sn` saat; butonlar 15 dakika ileri ve geri alır | **Hayır** | [ACIKLAMA](Odev3_SAAT/ACIKLAMA.md) |
| [4: Seri port](Odev4_SERIPORT) | Bilgisayardan gelen karakterin ASCII tablosunda bir sonrakini geri yollar | **Hayır** | [ACIKLAMA](Odev4_SERIPORT/ACIKLAMA.md) |
| [5: Saat ve seri port](Odev5_SAAT_UART) | Ödev 3'teki saat; bilgisayardan `#SS:DD:SN` ile ayarlanır, diğer metinler LCD'nin 2. satırına yazılır | **Hayır** | [ACIKLAMA](Odev5_SAAT_UART/ACIKLAMA.md) |
| [6: Saat, seri port ve ADC](Odev6_SAAT_UART_ADC) | Ödev 5'e iç sıcaklık sensörü eklenir; sıcaklık ve ADC değeri LCD'ye ve bilgisayara gider | **Hayır** | [ACIKLAMA](Odev6_SAAT_UART_ADC/ACIKLAMA.md) |

"Hayır" yazan ödevler derlendi ve mantıkları bilgisayarda sahte donanımla sınandı, ama gerçek kartta henüz çalıştırılmadı.

Her klasörde kaynak kod (`..._OdevN.c`), bağlantı şeması (`baglanti_semasi.png`), açıklama (`ACIKLAMA.md`) ve CCS proje dosyaları bulunur. `tm4c123gh6pm_startup_ccs.c` ve `tm4c123gh6pm.cmd` Texas Instruments'ın hazır başlangıç ve bağlayıcı dosyalarıdır, ödev kodu değildir; ilkinde kesme tablosunun yerleşim satırı bu derleyiciye göre düzenlendi.

## LCD bağlantısı

Ödev 1, 3, 5 ve 6 aynı bağlantıyı kullanır. Ödev 2 ve 4 için ek tel gerekmez.

| LCD ucu | Bağlandığı yer |
|---|---|
| VSS | GND |
| VDD | +5 V (VBUS) |
| V0 | 10 kΩ potansiyometrenin orta ucu |
| RS | PB0 |
| RW | GND |
| E | PB1 |
| D0-D3 | Boş |
| D4 | PB4 |
| D5 | PB5 |
| D6 | PB6 |
| D7 | PB7 |
| A | 220 Ω dirençle +5 V |
| K | GND |

Potansiyometrenin diğer iki ucu +5 V ve GND'ye bağlanır. Devreyi USB kablosu takılı değilken kur.

Kart üstündeki parçalar: kırmızı LED PF1, SW1 PF4, SW2 PF0, UART0 PA0 (RX) ve PA1 (TX).

## CCS'de açma ve derleme

1. TivaWare 2.2.0.295'i `C:\ti\TivaWare_C_Series-2.2.0.295` klasörüne kur. Başka bir yerdeyse projenin include ve `driverlib.lib` yollarını değiştir.
2. CCS'de **File > Import Project(s)** ile istediğin ödevin klasörünü seç.
3. **Build** ile derle. `incompatible wchar_t types` uyarıları zararsızdır.
4. Kartı **DEBUG** yazan USB girişinden bağla, **Run > Debug** ile yükle, **Continue** (F5) ile çalıştır.

Ödev 4, 5 ve 6 için bilgisayarda bir seri port terminali gerekir: 9600 baud, 8 veri biti, eşlik yok, 1 stop biti. Kart, Aygıt Yöneticisi'nde "Stellaris Virtual Serial Port" olarak görünür.
