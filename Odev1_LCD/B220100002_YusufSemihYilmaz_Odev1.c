/*
 * Ileri Mikroislemciler - Odev 1
 * TM4C123GH6PM ile 16x2 LCD (HD44780 uyumlu), 4-bit mod
 *
 * Baglanti: RS -> PB0, E -> PB1, D4-D7 -> PB4-PB7, RW -> GND
 */

#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "inc/hw_memmap.h"
#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"

/* ====== Ekrana yazilacak bilgiler (en cok 16 karakter) ====== */
#define AD_SOYAD        "Y. SEMIH YILMAZ"
#define OGRENCI_NO      "B220100002"
/* ================================================================= */

#define KAYAN_YAZI      "MIKROISLEMCI"

/* LCD'nin bagli oldugu pinler */
#define LCD_PORT        GPIO_PORTB_BASE
#define LCD_RS          GPIO_PIN_0
#define LCD_E           GPIO_PIN_1
#define LCD_DATA        (GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7)

/* LCD komutlari (datasheet komut tablosundan) */
#define KOMUT_TEMIZLE        0x01
#define KOMUT_YAZINCA_SAGA   0x06   /* her karakterden sonra imlec saga gider */
#define KOMUT_IMLEC_KAPALI   0x0C   /* ekran acik, imlec kapali */
#define KOMUT_IMLEC_ACIK     0x0F   /* ekran acik, imlec acik ve yanip soner */
#define KOMUT_EKRAN_SOLA     0x18   /* goruntuyu 1 sutun sola kaydir */
#define KOMUT_EKRAN_SAGA     0x1C   /* goruntuyu 1 sutun saga kaydir */
#define KOMUT_4BIT_2SATIR    0x28   /* 4-bit, 2 satir, 5x8 nokta */

#define LCD_SUTUN       16          /* ekranda gorunen sutun sayisi */
#define ADIM_MS         300         /* kayan yazida iki adim arasi sure */

/* Verilen milisaniye kadar bekler. SysCtlDelay(1) = 3 saat cevrimi. */
void bekle_ms(uint32_t ms)
{
    SysCtlDelay((SysCtlClockGet() / 3000) * ms);
}

/* veri'nin ust 4 bitini PB4-PB7'ye koyar, E'ye 1-0 darbesi verir. */
void LCD_Yarim(uint8_t veri)
{
    GPIOPinWrite(LCD_PORT, LCD_DATA, veri & 0xF0);
    GPIOPinWrite(LCD_PORT, LCD_E, LCD_E);
    SysCtlDelay(40);                            /* 40 MHz'de yaklasik 3 us */
    GPIOPinWrite(LCD_PORT, LCD_E, 0);           /* LCD veriyi bu anda alir */
    SysCtlDelay(40);
}

/* Bir bayti iki parcada yollar: once ust 4 bit, sonra alt 4 bit. */
void LCD_Bayt(uint8_t bayt)
{
    LCD_Yarim(bayt);                            /* ust 4 bit */
    LCD_Yarim(bayt << 4);                       /* alt 4 bit yukari tasinir */
    bekle_ms(2);                                /* mesgul bayragi yerine bekle */
}

/* RS = 0: gonderilen bayt komuttur. */
void LCD_Komut(uint8_t komut)
{
    GPIOPinWrite(LCD_PORT, LCD_RS, 0);
    LCD_Bayt(komut);
}

/* RS = 1: gonderilen bayt ekrana yazilacak karakterin ASCII kodudur. */
void LCD_Karakter(char c)
{
    GPIOPinWrite(LCD_PORT, LCD_RS, LCD_RS);
    LCD_Bayt((uint8_t)c);
}

/* Ekrani siler, imleci basa alir, kaydirilmis goruntuyu eski yerine getirir. */
void LCD_Temizle(void)
{
    LCD_Komut(KOMUT_TEMIZLE);
}

/* Imleci tasir. satir: 1 veya 2, sutun: 0'dan baslar. */
void LCD_Git(uint8_t satir, uint8_t sutun)
{
    if (satir == 1)
    {
        LCD_Komut(0x80 + sutun);
    }
    else
    {
        LCD_Komut(0xC0 + sutun);
    }
}

/* Metni, sonundaki 0 karakterine gelene kadar tek tek yazar. */
void LCD_Yazi(const char *s)
{
    while (*s != '\0')
    {
        LCD_Karakter(*s);
        s++;
    }
}

/* Metni istenen satirin ortasina yazar. */
void LCD_Ortala(uint8_t satir, const char *s)
{
    uint8_t uzunluk = strlen(s);
    uint8_t sutun = 0;

    if (uzunluk < LCD_SUTUN)
    {
        sutun = (LCD_SUTUN - uzunluk) / 2;
    }
    LCD_Git(satir, sutun);
    LCD_Yazi(s);
}

/* Kaydirma komutunu 'adim' kez, aralarda bekleyerek yollar. */
void LCD_Kaydir(uint8_t komut, uint8_t adim)
{
    uint8_t i;

    for (i = 0; i < adim; i++)
    {
        LCD_Komut(komut);
        bekle_ms(ADIM_MS);
    }
}

/* LCD'yi 4-bit modda baslatir. */
void LCD_Baslat(void)
{
    bekle_ms(50);                               /* LCD'nin beslemesi otursun (en az 15 ms) */
    GPIOPinWrite(LCD_PORT, LCD_RS, 0);          /* asagidakiler komut */

    LCD_Yarim(0x30);  bekle_ms(5);              /* 3 kez 0x30: LCD hangi durumda */
    LCD_Yarim(0x30);  bekle_ms(5);              /* olursa olsun 8-bit moda gelir */
    LCD_Yarim(0x30);  bekle_ms(5);
    LCD_Yarim(0x20);  bekle_ms(5);              /* 4-bit moda gec */

    LCD_Komut(KOMUT_4BIT_2SATIR);
    LCD_Komut(KOMUT_IMLEC_KAPALI);
    LCD_Komut(KOMUT_YAZINCA_SAGA);
    LCD_Temizle();
}

int main(void)
{
    uint8_t gecis = LCD_SUTUN + strlen(KAYAN_YAZI);     /* yazinin ekrani tam gecmesi icin adim */

    /* Islemci saati: 200 MHz / 5 = 40 MHz */
    SysCtlClockSet(SYSCTL_SYSDIV_5 | SYSCTL_USE_PLL | SYSCTL_XTAL_16MHZ | SYSCTL_OSC_MAIN);

    /* Port B'yi ac, hazir olunca LCD pinlerini cikis yap */
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOB);
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOB))
    {
    }
    GPIOPinTypeGPIOOutput(LCD_PORT, LCD_RS | LCD_E | LCD_DATA);

    LCD_Baslat();

    /* 1) Ad soyad ve numara: toplam 3 saniye ekranda kalir */
    LCD_Ortala(1, AD_SOYAD);
    LCD_Ortala(2, OGRENCI_NO);
    LCD_Komut(KOMUT_IMLEC_ACIK);                /* ilk 1.5 s imlec gorunur */
    bekle_ms(1500);
    LCD_Komut(KOMUT_IMLEC_KAPALI);              /* son 1.5 s imlec gizli */
    bekle_ms(1500);

    /* 2) Yaziyi 2. satirda ekranin hemen sagina, gorunmeyen sutunlara yaz */
    LCD_Temizle();
    LCD_Git(2, LCD_SUTUN);
    LCD_Yazi(KAYAN_YAZI);

    /* 3) Sagdan sola gecir, sonra bir kez geri getir */
    LCD_Kaydir(KOMUT_EKRAN_SOLA, gecis);
    LCD_Kaydir(KOMUT_EKRAN_SAGA, gecis);

    /* 4) Surekli sagdan sola: satir bellegi 40 karakterlik halka oldugu icin
          soldan cikan yazi sagdan yeniden girer */
    while (1)
    {
        LCD_Kaydir(KOMUT_EKRAN_SOLA, 1);
    }
}
