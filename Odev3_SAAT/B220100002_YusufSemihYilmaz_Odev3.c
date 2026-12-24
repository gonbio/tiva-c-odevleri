/*
 * Ileri Mikroislemciler - Odev 3
 * TM4C123GH6PM ile timer kesmeli saat, 16x2 LCD'de SS:DD:sn
 *
 * LCD: RS -> PB0, E -> PB1, D4-D7 -> PB4-PB7, RW -> GND
 * Kart ustunde: SW1 (PF4) saati 15 dk ileri, SW2 (PF0) 15 dk geri alir
 */

#include <stdint.h>
#include <stdbool.h>
#include "inc/hw_memmap.h"
#include "inc/hw_types.h"
#include "inc/hw_gpio.h"
#include "inc/hw_ints.h"
#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"
#include "driverlib/timer.h"
#include "driverlib/interrupt.h"

/* LCD'nin bagli oldugu pinler */
#define LCD_PORT        GPIO_PORTB_BASE
#define LCD_RS          GPIO_PIN_0
#define LCD_E           GPIO_PIN_1
#define LCD_DATA        (GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7)

/* Butonlar (Port F) */
#define SW1             GPIO_PIN_4
#define SW2             GPIO_PIN_0
#define BUTONLAR        (SW1 | SW2)

/* Zaman sabitleri */
#define BIR_GUN         86400       /* 24 * 60 * 60 saniye */
#define ADIM_SN         900         /* bir basista 15 dakika = 900 saniye */
#define PARCA_MS        10          /* butonlara bakma araligi */
#define ARK_MS          20          /* buton titresiminin bitmesi icin bekleme */

/* Kesme ile main'in ortak kullandigi degiskenler, bu yuzden volatile */
volatile uint32_t zaman = 0;            /* 00:00:00'dan beri gecen saniye */
volatile bool ekran_yenile = true;      /* true: saat degisti, LCD'ye yazilacak */

/* Butonlarin en son bilinen durumu (1 = birakilmis) */
uint32_t onceki_durum = BUTONLAR;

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
    LCD_Yarim(bayt);
    LCD_Yarim(bayt << 4);
    bekle_ms(2);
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

/* 0-99 arasi sayiyi iki hane yazar. Ornek: 7 -> "07" */
void LCD_Iki_Hane(uint32_t sayi)
{
    LCD_Karakter('0' + sayi / 10);              /* onlar basamagi */
    LCD_Karakter('0' + sayi % 10);              /* birler basamagi */
}

/* LCD'yi 4-bit modda baslatir. */
void LCD_Baslat(void)
{
    bekle_ms(50);                               /* LCD'nin beslemesi otursun */
    GPIOPinWrite(LCD_PORT, LCD_RS, 0);

    LCD_Yarim(0x30);  bekle_ms(5);              /* 3 kez 0x30: LCD hangi durumda */
    LCD_Yarim(0x30);  bekle_ms(5);              /* olursa olsun 8-bit moda gelir */
    LCD_Yarim(0x30);  bekle_ms(5);
    LCD_Yarim(0x20);  bekle_ms(5);              /* 4-bit moda gec */

    LCD_Komut(0x28);                            /* 4-bit, 2 satir, 5x8 nokta */
    LCD_Komut(0x0C);                            /* ekran acik, imlec kapali */
    LCD_Komut(0x06);                            /* yazdikca imlec saga gider */
    LCD_Komut(0x01);                            /* ekrani temizle */
}

/* Saniye sayisini saat, dakika, saniyeye ayirip 1. satira SS:DD:sn yazar. */
void Saati_Yaz(void)
{
    uint32_t t = zaman;                         /* tek okuma: yazarken degismesin */

    LCD_Git(1, 0);
    LCD_Iki_Hane(t / 3600);                     /* saat */
    LCD_Karakter(':');
    LCD_Iki_Hane((t / 60) % 60);                /* dakika */
    LCD_Karakter(':');
    LCD_Iki_Hane(t % 60);                       /* saniye */
}

/* Timer0 kesmesi: saniyede bir calisir, saati 1 saniye ilerletir. */
void Timer_Kesmesi(void)
{
    TimerIntClear(TIMER0_BASE, TIMER_TIMA_TIMEOUT);

    zaman = (zaman + 1) % BIR_GUN;              /* 23:59:59'dan sonra 00:00:00 */
    ekran_yenile = true;
}

/* Saate 'eklenecek' saniye ekler. Bu sirada kesme gelip araya girmesin. */
void Saati_Ayarla(uint32_t eklenecek)
{
    IntMasterDisable();
    zaman = (zaman + eklenecek) % BIR_GUN;
    ekran_yenile = true;
    IntMasterEnable();
}

/* Butona yeni basildiysa saati bir adim ayarlar; basili tutmak etkisizdir. */
void Butonlari_Kontrol_Et(void)
{
    uint32_t durum = GPIOPinRead(GPIO_PORTF_BASE, BUTONLAR);

    if (durum == onceki_durum)                  /* degisiklik yok */
    {
        return;
    }

    bekle_ms(ARK_MS);                           /* ark bitsin, sonra tekrar oku */
    durum = GPIOPinRead(GPIO_PORTF_BASE, BUTONLAR);

    if ((onceki_durum & SW1) != 0 && (durum & SW1) == 0)    /* SW1: 1'den 0'a indi */
    {
        Saati_Ayarla(ADIM_SN);
    }
    if ((onceki_durum & SW2) != 0 && (durum & SW2) == 0)    /* SW2: 1'den 0'a indi */
    {
        Saati_Ayarla(BIR_GUN - ADIM_SN);        /* 15 dk geri = 23 sa 45 dk ileri */
    }

    onceki_durum = durum;
}

/* Timer0'i saniyede bir kesme uretecek sekilde kurar ve baslatir. */
void Timer_Baslat(void)
{
    SysCtlPeripheralEnable(SYSCTL_PERIPH_TIMER0);
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_TIMER0))
    {
    }

    TimerConfigure(TIMER0_BASE, TIMER_CFG_PERIODIC);            /* 32 bit, surekli */
    TimerLoadSet(TIMER0_BASE, TIMER_A, SysCtlClockGet() - 1);   /* 1 saniye */

    TimerIntRegister(TIMER0_BASE, TIMER_A, Timer_Kesmesi);
    TimerIntEnable(TIMER0_BASE, TIMER_TIMA_TIMEOUT);
    IntEnable(INT_TIMER0A);
    IntMasterEnable();

    TimerEnable(TIMER0_BASE, TIMER_A);
}

int main(void)
{
    /* Islemci saati: 200 MHz / 5 = 40 MHz */
    SysCtlClockSet(SYSCTL_SYSDIV_5 | SYSCTL_USE_PLL | SYSCTL_XTAL_16MHZ | SYSCTL_OSC_MAIN);

    /* Port B (LCD) ve Port F (butonlar) acilir */
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOB);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOF);
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOB) || !SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOF))
    {
    }

    GPIOPinTypeGPIOOutput(LCD_PORT, LCD_RS | LCD_E | LCD_DATA);

    /* PF0 kilitli: kilidi ac, PF0'in ayarina izin ver, tekrar kilitle */
    HWREG(GPIO_PORTF_BASE + GPIO_O_LOCK) = GPIO_LOCK_KEY;
    HWREG(GPIO_PORTF_BASE + GPIO_O_CR) |= SW2;
    HWREG(GPIO_PORTF_BASE + GPIO_O_LOCK) = 0;

    /* Butonlar giris, ic pull-up acik */
    GPIOPinTypeGPIOInput(GPIO_PORTF_BASE, BUTONLAR);
    GPIOPadConfigSet(GPIO_PORTF_BASE, BUTONLAR, GPIO_STRENGTH_2MA, GPIO_PIN_TYPE_STD_WPU);

    LCD_Baslat();
    Timer_Baslat();

    while (1)
    {
        if (ekran_yenile)
        {
            ekran_yenile = false;               /* once indir: yeni kesme kaybolmasin */
            Saati_Yaz();
        }

        Butonlari_Kontrol_Et();
        bekle_ms(PARCA_MS);
    }
}
