/*
 * Ileri Mikroislemciler - Odev 6
 * TM4C123GH6PM ile saat, seri port ve ic sicaklik sensoru, 16x2 LCD
 *
 * LCD 1. satir: saat ve bilgisayardan gelen metnin ilk 7 karakteri
 * LCD 2. satir: yonga sicakligi ve ADC degeri. Ornek: T:26C ADC:2010
 * Bilgisayara saniyede bir "ADC:2010,T:26" satiri gider.
 * Bilgisayardan "#SS:DD:SN" satiri gelince saat ayarlanir.
 *
 * LCD: RS -> PB0, E -> PB1, D4-D7 -> PB4-PB7, RW -> GND
 * UART0: PA0 -> RX, PA1 -> TX (USB uzerinden sanal COM, 9600 baud, 8N1)
 * ADC0: yonganin icindeki sicaklik sensoru, pin kullanmaz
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
#include "driverlib/pin_map.h"
#include "driverlib/uart.h"
#include "driverlib/adc.h"

/* LCD'nin bagli oldugu pinler */
#define LCD_PORT        GPIO_PORTB_BASE
#define LCD_RS          GPIO_PIN_0
#define LCD_E           GPIO_PIN_1
#define LCD_DATA        (GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7)

/* Butonlar (Port F) */
#define SW1             GPIO_PIN_4
#define SW2             GPIO_PIN_0
#define BUTONLAR        (SW1 | SW2)

/* Seri port (Port A). Bilgisayardaki terminal de ayni ayarda olmali */
#define UART_RX         GPIO_PIN_0
#define UART_TX         GPIO_PIN_1
#define BAUD            9600
#define CERCEVE         (UART_CONFIG_WLEN_8 | UART_CONFIG_PAR_NONE | UART_CONFIG_STOP_ONE)  /* 8N1 */

/* ADC: 1 numarali ornek dizisi (SS1) en cok 4 ornek alir */
#define ADC_DIZI        1
#define ORNEK_SAYISI    4

/* Dizi boylari ve LCD'deki yerler */
#define KUYRUK_BOY      128         /* LCD yazilirken gelen karakterler burada bekler */
#define SATIR_BOY       16          /* LCD'nin bir satiri */
#define METIN_BOY       7           /* 16 - 8 (saat) - 1 (bosluk) */
#define METIN_SUTUN     9           /* metin 1. satirda 9. sutundan baslar */
#define SAAT_MESAJ_BOY  9           /* "#SS:DD:SN" 9 karakter */
#define GECERSIZ        99          /* Iki_Rakam: rakam olmayan karakter bulundu */

/* Zaman sabitleri */
#define BIR_GUN         86400       /* 24 * 60 * 60 saniye */
#define ADIM_SN         900         /* bir basista 15 dakika = 900 saniye */
#define PARCA_MS        10          /* butonlara bakma araligi */
#define ARK_MS          20          /* buton titresiminin bitmesi icin bekleme */

/* Kesme ile main'in ortak kullandigi degiskenler, bu yuzden volatile */
volatile uint32_t zaman = 0;            /* 00:00:00'dan beri gecen saniye */
volatile bool ekran_yenile = true;      /* true: saat degisti, LCD'ye yazilacak */
volatile bool olcum_zamani = true;      /* true: 1 saniye doldu, yeni olcum baslatilacak */

/* Kuyruk: UART kesmesi yazar, main okur. yazma == okuma ise kuyruk bos. */
volatile char kuyruk[KUYRUK_BOY];
volatile uint32_t yazma = 0;            /* kesmenin yazacagi siradaki yer */
volatile uint32_t okuma = 0;            /* main'in okuyacagi siradaki yer */

/* Bunlari yalniz main kullanir */
char mesaj[SATIR_BOY];                  /* gelmekte olan satir */
uint32_t mesaj_boy = 0;                 /* mesaj'daki karakter sayisi */
char metin[METIN_BOY];                  /* LCD 1. satirinin sagina yazilacak 7 karakter */
bool metin_yenile = false;              /* true: metin degisti, LCD'ye yazilacak */
int32_t adc_degeri = 0;                 /* 4 ornegin ortalamasi, 0-4095 */
int32_t sicaklik = 0;                   /* derece C, eksi olabilir: isaretli tur */
char cikti[SATIR_BOY];                  /* LCD'ye ya da PC'ye gidecek satir burada kurulur */
uint32_t cikti_boy = 0;                 /* cikti'daki karakter sayisi */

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

/* metin dizisindeki 7 karakteri 1. satirda saatin sagina yazar. */
void Metni_Yaz(void)
{
    uint32_t i;

    LCD_Git(1, METIN_SUTUN);
    for (i = 0; i < METIN_BOY; i++)
    {
        LCD_Karakter(metin[i]);
    }
}

/* cikti dizisinin sonuna bir karakter ekler. */
void Karakter_Ekle(char c)
{
    if (cikti_boy < SATIR_BOY)
    {
        cikti[cikti_boy] = c;
        cikti_boy++;
    }
}

/* cikti dizisinin sonuna bir yazi ekler. Yazinin sonunda 0 vardir. */
void Yazi_Ekle(const char *yazi)
{
    uint32_t i;

    for (i = 0; yazi[i] != 0; i++)
    {
        Karakter_Ekle(yazi[i]);
    }
}

/* cikti dizisinin sonuna -9999 ile 9999 arasi sayiyi, basta sifir olmadan ekler. */
void Sayi_Ekle(int32_t sayi)
{
    if (sayi < 0)
    {
        Karakter_Ekle('-');
        sayi = -sayi;
    }
    if (sayi >= 1000)
    {
        Karakter_Ekle('0' + sayi / 1000);       /* binler basamagi */
    }
    if (sayi >= 100)
    {
        Karakter_Ekle('0' + (sayi / 100) % 10); /* yuzler basamagi */
    }
    if (sayi >= 10)
    {
        Karakter_Ekle('0' + (sayi / 10) % 10);  /* onlar basamagi */
    }
    Karakter_Ekle('0' + sayi % 10);             /* birler basamagi, hep yazilir */
}

/* Olcumu LCD'nin 2. satirina yazar. Ornek: "T:26C ADC:2010  " */
void Olcumu_Yaz(void)
{
    uint32_t i;

    cikti_boy = 0;
    Yazi_Ekle("T:");
    Sayi_Ekle(sicaklik);
    Yazi_Ekle("C ADC:");
    Sayi_Ekle(adc_degeri);
    while (cikti_boy < SATIR_BOY)               /* kalan yer bosluk: eski rakam silinir */
    {
        Karakter_Ekle(' ');
    }

    LCD_Git(2, 0);
    for (i = 0; i < SATIR_BOY; i++)
    {
        LCD_Karakter(cikti[i]);
    }
}

/* Olcumu bilgisayara yollar. En uzunu 15 karakter, 16'lik TX FIFO'ya sigar. */
void Olcumu_Yolla(void)
{
    uint32_t i;

    cikti_boy = 0;
    Yazi_Ekle("ADC:");
    Sayi_Ekle(adc_degeri);
    Yazi_Ekle(",T:");
    Sayi_Ekle(sicaklik);
    Karakter_Ekle('\n');

    for (i = 0; i < cikti_boy; i++)
    {
        UARTCharPut(UART0_BASE, cikti[i]);
    }
}

/* Timer0 kesmesi: saniyede bir saati ilerletir ve olcum zamanini bildirir. */
void Timer_Kesmesi(void)
{
    TimerIntClear(TIMER0_BASE, TIMER_TIMA_TIMEOUT);

    zaman = (zaman + 1) % BIR_GUN;              /* 23:59:59'dan sonra 00:00:00 */
    ekran_yenile = true;
    olcum_zamani = true;
}

/* UART0 kesmesi: gelen karakterleri kuyruga koyar, baska is yapmaz. */
void UART_Kesmesi(void)
{
    char gelen;
    uint32_t sonraki;

    UARTIntClear(UART0_BASE, UARTIntStatus(UART0_BASE, true));

    while (UARTCharsAvail(UART0_BASE))
    {
        gelen = (char)UARTCharGet(UART0_BASE);
        sonraki = (yazma + 1) % KUYRUK_BOY;     /* dizinin sonundan basa doner */

        if (sonraki != okuma)                   /* kuyruk doluysa karakter atilir */
        {
            kuyruk[yazma] = gelen;
            yazma = sonraki;
        }
    }
}

/* mesaj'in 'yer' ve 'yer + 1' karakterlerini sayiya cevirir: '3','4' -> 34 */
uint32_t Iki_Rakam(uint32_t yer)
{
    char onlar = mesaj[yer];
    char birler = mesaj[yer + 1];

    if (onlar < '0' || onlar > '9' || birler < '0' || birler > '9')
    {
        return GECERSIZ;                        /* 99: saat, dakika, saniye olamaz */
    }
    return (onlar - '0') * 10 + (birler - '0');
}

/* Mesaj gecerli bir "#SS:DD:SN" ise saati ayarlar ve true dondurur. */
bool Saat_Mesajini_Dene(void)
{
    uint32_t sa, dk, sn;

    if (mesaj_boy != SAAT_MESAJ_BOY || mesaj[0] != '#' || mesaj[3] != ':' || mesaj[6] != ':')
    {
        return false;
    }

    sa = Iki_Rakam(1);
    dk = Iki_Rakam(4);
    sn = Iki_Rakam(7);
    if (sa > 23 || dk > 59 || sn > 59)
    {
        return false;
    }

    zaman = sa * 3600 + dk * 60 + sn;
    ekran_yenile = true;
    return true;
}

/* Satir bitince calisir: saat mesaji degilse ilk 7 karakteri metin'e kopyalar. */
void Mesaji_Isle(void)
{
    uint32_t i;

    if (Saat_Mesajini_Dene())
    {
        return;
    }

    for (i = 0; i < METIN_BOY; i++)
    {
        if (i < mesaj_boy)
        {
            metin[i] = mesaj[i];
        }
        else
        {
            metin[i] = ' ';                     /* kalan yer bosluk: eski yazi silinir */
        }
    }
    metin_yenile = true;
}

/* Kuyrukta bekleyen butun karakterleri alir, satir bitince isler. */
void Seri_Portu_Kontrol_Et(void)
{
    char c;

    while (okuma != yazma)
    {
        c = kuyruk[okuma];
        okuma = (okuma + 1) % KUYRUK_BOY;

        if (c == '\n')                          /* satir bitti */
        {
            Mesaji_Isle();
            mesaj_boy = 0;
        }
        else if (c != '\r' && mesaj_boy < SATIR_BOY)    /* 16'dan sonrasi atilir */
        {
            mesaj[mesaj_boy] = c;
            mesaj_boy++;
        }
    }
}

/* Biten olcumun sonucunu alir, LCD'ye ve bilgisayara yazar. */
void Olcumu_Al(void)
{
    uint32_t ornek[ORNEK_SAYISI];

    ADCIntClear(ADC0_BASE, ADC_DIZI);           /* bitti bayragini indir */
    ADCSequenceDataGet(ADC0_BASE, ADC_DIZI, ornek);

    adc_degeri = (ornek[0] + ornek[1] + ornek[2] + ornek[3]) / ORNEK_SAYISI;

    /* T = 147.5 - 75 * 3.3 * ADC / 4096. Ondalik olmasin diye 10 katiyla hesaplanir. */
    sicaklik = (1475 - (2475 * adc_degeri) / 4096) / 10;

    Olcumu_Yaz();
    Olcumu_Yolla();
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

/* UART0'i 9600 baud, 8N1 kurar ve karakter gelince kesme uretmesini saglar. */
void UART_Baslat(void)
{
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOA);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_UART0);
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOA) || !SysCtlPeripheralReady(SYSCTL_PERIPH_UART0))
    {
    }

    /* PA0 ve PA1 normal giris/cikis degil, UART0'in pinleri olsun */
    GPIOPinConfigure(GPIO_PA0_U0RX);
    GPIOPinConfigure(GPIO_PA1_U0TX);
    GPIOPinTypeUART(GPIO_PORTA_BASE, UART_RX | UART_TX);

    /* Hiz, islemci saatinden bolunerek elde edilir. UART'i da calistirir. */
    UARTConfigSetExpClk(UART0_BASE, SysCtlClockGet(), BAUD, CERCEVE);

    /* RX: FIFO yariya geldi. RT: FIFO'da karakter var ama devami gelmiyor. */
    UARTIntRegister(UART0_BASE, UART_Kesmesi);
    UARTIntEnable(UART0_BASE, UART_INT_RX | UART_INT_RT);
    IntEnable(INT_UART0);
}

/* ADC0'in 1 numarali dizisini, ic sicaklik sensorunden 4 ornek alacak sekilde kurar. */
void ADC_Baslat(void)
{
    SysCtlPeripheralEnable(SYSCTL_PERIPH_ADC0);
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_ADC0))
    {
    }

    /* Olcumu program baslatir (ADCProcessorTrigger), oncelik 0 */
    ADCSequenceConfigure(ADC0_BASE, ADC_DIZI, ADC_TRIGGER_PROCESSOR, 0);

    /* TS: sicaklik sensoru, IE: bitince bayrak kaldir, END: son ornek */
    ADCSequenceStepConfigure(ADC0_BASE, ADC_DIZI, 0, ADC_CTL_TS);
    ADCSequenceStepConfigure(ADC0_BASE, ADC_DIZI, 1, ADC_CTL_TS);
    ADCSequenceStepConfigure(ADC0_BASE, ADC_DIZI, 2, ADC_CTL_TS);
    ADCSequenceStepConfigure(ADC0_BASE, ADC_DIZI, 3, ADC_CTL_TS | ADC_CTL_IE | ADC_CTL_END);

    ADCSequenceEnable(ADC0_BASE, ADC_DIZI);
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
    UART_Baslat();
    ADC_Baslat();
    Timer_Baslat();                             /* IntMasterEnable bunun icinde */

    while (1)
    {
        Seri_Portu_Kontrol_Et();

        if (olcum_zamani)
        {
            olcum_zamani = false;
            ADCProcessorTrigger(ADC0_BASE, ADC_DIZI);           /* olcumu baslat, bekleme */
        }

        /* Bir turda en cok bir LCD yazimi: butonlara bakmak gecikmesin */
        if (ekran_yenile)
        {
            ekran_yenile = false;               /* once indir: yeni kesme kaybolmasin */
            Saati_Yaz();
        }
        else if (ADCIntStatus(ADC0_BASE, ADC_DIZI, false) != 0) /* olcum bitti mi? */
        {
            Olcumu_Al();
        }
        else if (metin_yenile)
        {
            metin_yenile = false;
            Metni_Yaz();
        }

        Butonlari_Kontrol_Et();
        bekle_ms(PARCA_MS);
    }
}
