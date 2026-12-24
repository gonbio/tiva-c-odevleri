/*
 * Ileri Mikroislemciler - Odev 2
 * TM4C123GH6PM ile iki butondan kirmizi LED'in suresini ayarlama
 *
 * Kart ustunde: kirmizi LED -> PF1, SW1 -> PF4, SW2 -> PF0
 * SW1: sure 100 ms artar (en cok 2000), SW2: sure 100 ms azalir (en az 100)
 */

#include <stdint.h>
#include <stdbool.h>
#include "inc/hw_memmap.h"
#include "inc/hw_types.h"
#include "inc/hw_gpio.h"
#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"

/* Kullanilan pinler (hepsi Port F) */
#define KIRMIZI_LED     GPIO_PIN_1
#define SW1             GPIO_PIN_4
#define SW2             GPIO_PIN_0
#define BUTONLAR        (SW1 | SW2)

/* Sureler (milisaniye) */
#define ADIM_MS         100         /* bir basista degisen sure */
#define MIN_MS          100
#define MAX_MS          2000
#define PARCA_MS        10          /* butonlara bakma araligi */
#define ARK_MS          20          /* buton titresiminin bitmesi icin bekleme */

/* LED'in yanik kalma ve sonuk kalma suresi */
volatile uint32_t sure_ms = 500;

/* Verilen milisaniye kadar bekler. SysCtlDelay(1) = 3 saat cevrimi. */
void bekle_ms(uint32_t ms)
{
    SysCtlDelay((SysCtlClockGet() / 3000) * ms);
}

/* Basilan butona gore sureyi bir adim degistirir, buton birakilana kadar bekler. */
void Butonlari_Kontrol_Et(void)
{
    /* Iki pin de 1 ise basilan buton yok, hemen don */
    if (GPIOPinRead(GPIO_PORTF_BASE, BUTONLAR) == BUTONLAR)
    {
        return;
    }

    bekle_ms(ARK_MS);                           /* basma arki bitsin, sonra tekrar oku */

    if (GPIOPinRead(GPIO_PORTF_BASE, SW1) == 0)
    {
        if (sure_ms < MAX_MS)                   /* ust sinirda artirma */
        {
            sure_ms += ADIM_MS;
        }
    }
    else if (GPIOPinRead(GPIO_PORTF_BASE, SW2) == 0)
    {
        if (sure_ms > MIN_MS)                   /* alt sinirda azaltma */
        {
            sure_ms -= ADIM_MS;
        }
    }

    /* Butonlar birakilana kadar burada kal: bir basis = bir adim */
    while (GPIOPinRead(GPIO_PORTF_BASE, BUTONLAR) != BUTONLAR)
    {
    }
    bekle_ms(ARK_MS);                           /* birakma arki bitsin */
}

/* ms kadar bekler, beklerken her 10 ms'de bir butonlara bakar. */
void Bekle_ve_Dinle(uint32_t ms)
{
    uint32_t gecen;

    for (gecen = 0; gecen < ms; gecen += PARCA_MS)
    {
        bekle_ms(PARCA_MS);
        Butonlari_Kontrol_Et();
    }
}

int main(void)
{
    /* Islemci saati: 200 MHz / 5 = 40 MHz */
    SysCtlClockSet(SYSCTL_SYSDIV_5 | SYSCTL_USE_PLL | SYSCTL_XTAL_16MHZ | SYSCTL_OSC_MAIN);

    /* Port F'yi ac, hazir olana kadar bekle */
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOF);
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOF))
    {
    }

    /* PF0 kilitli: kilidi ac, PF0'in ayarina izin ver, tekrar kilitle */
    HWREG(GPIO_PORTF_BASE + GPIO_O_LOCK) = GPIO_LOCK_KEY;
    HWREG(GPIO_PORTF_BASE + GPIO_O_CR) |= SW2;
    HWREG(GPIO_PORTF_BASE + GPIO_O_LOCK) = 0;

    /* LED cikis; butonlar giris ve ic pull-up acik */
    GPIOPinTypeGPIOOutput(GPIO_PORTF_BASE, KIRMIZI_LED);
    GPIOPinTypeGPIOInput(GPIO_PORTF_BASE, BUTONLAR);
    GPIOPadConfigSet(GPIO_PORTF_BASE, BUTONLAR, GPIO_STRENGTH_2MA, GPIO_PIN_TYPE_STD_WPU);

    while (1)
    {
        GPIOPinWrite(GPIO_PORTF_BASE, KIRMIZI_LED, KIRMIZI_LED);    /* yak */
        Bekle_ve_Dinle(sure_ms);
        GPIOPinWrite(GPIO_PORTF_BASE, KIRMIZI_LED, 0);              /* sondur */
        Bekle_ve_Dinle(sure_ms);
    }
}
