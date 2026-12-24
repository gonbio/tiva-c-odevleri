/*
 * Ileri Mikroislemciler - Odev 4
 * TM4C123GH6PM ile seri port: bilgisayardan gelen her karakterin
 * ASCII tablosunda bir sonrakini geri yollar ('A' gelince 'B')
 *
 * UART0: PA0 -> RX (alma), PA1 -> TX (gonderme)
 * Kartta USB uzerinden sanal COM portuna baglidir, ek tel gerekmez.
 */

#include <stdint.h>
#include <stdbool.h>
#include "inc/hw_memmap.h"
#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"
#include "driverlib/pin_map.h"
#include "driverlib/uart.h"

/* Seri port pinleri (Port A) */
#define UART_RX         GPIO_PIN_0
#define UART_TX         GPIO_PIN_1

/* Seri port ayarlari: bilgisayardaki terminal de ayni olmali */
#define BAUD            9600        /* saniyede 9600 bit */
#define CERCEVE         (UART_CONFIG_WLEN_8 | UART_CONFIG_PAR_NONE | UART_CONFIG_STOP_ONE)  /* 8N1 */

/* UART0'i ve pinlerini 9600 baud, 8N1 olarak hazirlar. */
void UART_Baslat(void)
{
    /* Port A ve UART0 acilir, hazir olmalari beklenir */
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
}

/* Karakter geldiyse okur, bir sonrakini geri yollar; gelmediyse hemen cikar. */
void Seri_Portu_Kontrol_Et(void)
{
    uint8_t gelen;

    if (!UARTCharsAvail(UART0_BASE))            /* yeni karakter yok */
    {
        return;
    }

    gelen = (uint8_t)UARTCharGet(UART0_BASE);   /* gelen karakterin ASCII kodu */
    UARTCharPut(UART0_BASE, gelen + 1);         /* 'A' = 65 geldi, 66 = 'B' gider */
}

int main(void)
{
    /* Islemci saati: 200 MHz / 5 = 40 MHz */
    SysCtlClockSet(SYSCTL_SYSDIV_5 | SYSCTL_USE_PLL | SYSCTL_XTAL_16MHZ | SYSCTL_OSC_MAIN);

    UART_Baslat();

    while (1)
    {
        Seri_Portu_Kontrol_Et();
    }
}
