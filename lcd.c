
/*
 * lcd.c
 * 16x2 LCD Driver for TM4C123G LaunchPad
 *
 * ECE 4721 - Smartphone-Based Automotive
 * Keyless Entry System
 *
 * LCD interface: HD44780-compatible, 4-bit mode
 *
 * Pin connections:
 *   RS -> PC4
 *   E  -> PC5
 *   RW -> GND
 *   D4 -> PE0
 *   D5 -> PE1
 *   D6 -> PE2
 *   D7 -> PE3
 *
 * The main application configures the system clock
 * before calling LCD_Init().
 */

#include <stdint.h>
#include <stdbool.h>

#include "inc/hw_memmap.h"
#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"

#include "lcd.h"

#define LCD_RS   GPIO_PIN_4
#define LCD_E    GPIO_PIN_5
#define LCD_DATA (GPIO_PIN_0 | GPIO_PIN_1 | \
                  GPIO_PIN_2 | GPIO_PIN_3)

/* Millisecond-scale delay */
static void LCD_Delay(uint32_t ms)
{
    while (ms--)
    {
        SysCtlDelay(SysCtlClockGet() / 3000);
    }
}

/* Transfer a 4-bit value on PE0-PE3 */
static void LCD_SendNibble(uint8_t value)
{
    GPIOPinWrite(GPIO_PORTE_BASE,
                 LCD_DATA, value & 0x0F);

    GPIOPinWrite(GPIO_PORTC_BASE, LCD_E, LCD_E);
    LCD_Delay(1);

    GPIOPinWrite(GPIO_PORTC_BASE, LCD_E, 0);
    LCD_Delay(1);
}

/* Transfer an LCD command or character */
static void LCD_SendByte(uint8_t value, bool data)
{
    GPIOPinWrite(GPIO_PORTC_BASE,
                 LCD_RS, data ? LCD_RS : 0);

    LCD_SendNibble(value >> 4);
    LCD_SendNibble(value & 0x0F);
}

static void LCD_Command(uint8_t cmd)
{
    LCD_SendByte(cmd, false);
    LCD_Delay(2);
}

/* Clear both display rows */
void LCD_Clear(void)
{
    LCD_Command(0x01);
}

/* Move cursor to row 0-1, column 0-15 */
void LCD_SetCursor(uint8_t row, uint8_t col)
{
    if (row > 1 || col > 15)
    {
        return;
    }

    LCD_Command((row == 0 ? 0x80 : 0xC0) + col);
}

/* Print a null-terminated string */
void LCD_Print(const char *text)
{
    if (text == 0)
    {
        return;
    }

    while (*text)
    {
        LCD_SendByte((uint8_t)*text++, true);
    }
}

/* Replace both lines with new status messages */
void LCD_ShowStatus(const char *line1,
                    const char *line2)
{
    LCD_Clear();

    LCD_SetCursor(0, 0);
    LCD_Print(line1);

    LCD_SetCursor(1, 0);
    LCD_Print(line2);
}

/* Initialize the display in 4-bit mode */
void LCD_Init(void)
{
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOC);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOE);

    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOC));
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOE));

    GPIOPinTypeGPIOOutput(GPIO_PORTC_BASE,
                          LCD_RS | LCD_E);

    GPIOPinTypeGPIOOutput(GPIO_PORTE_BASE,
                          LCD_DATA);

    GPIOPinWrite(GPIO_PORTC_BASE,
                 LCD_RS | LCD_E, 0);

    GPIOPinWrite(GPIO_PORTE_BASE, LCD_DATA, 0);

    LCD_Delay(50);

    LCD_SendNibble(0x03);
    LCD_Delay(5);

    LCD_SendNibble(0x03);
    LCD_Delay(5);

    LCD_SendNibble(0x03);
    LCD_Delay(2);

    LCD_SendNibble(0x02);

    LCD_Command(0x28);  /* 4-bit, two lines */
    LCD_Command(0x0C);  /* Display on, cursor off */
    LCD_Command(0x06);  /* Auto-increment cursor */
    LCD_Clear();
}
