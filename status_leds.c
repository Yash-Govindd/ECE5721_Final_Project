/*
 * Door Status LEDs
 *
 * PD0 -> Driver Green
 * PD1 -> Driver Red
 * PD2 -> Passenger Green
 * PD3 -> Passenger Red
 */

#include "status_leds.h"
#include "header.h"

#define DRIVER_GREEN  GPIO_PIN_0
#define DRIVER_RED    GPIO_PIN_1
#define PASS_GREEN    GPIO_PIN_2
#define PASS_RED      GPIO_PIN_3

void StatusLEDs_Init(void)
{
    ROM_SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOD);

    while(!ROM_SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOD))
    {
    }

    ROM_GPIOPinTypeGPIOOutput(
        GPIO_PORTD_BASE,
        DRIVER_GREEN |
        DRIVER_RED   |
        PASS_GREEN   |
        PASS_RED);

    ROM_GPIOPinWrite(
        GPIO_PORTD_BASE,
        DRIVER_GREEN |
        DRIVER_RED   |
        PASS_GREEN   |
        PASS_RED,
        0);
}

void DriverDoor_Locked(void)
{
    ROM_GPIOPinWrite(
        GPIO_PORTD_BASE,
        DRIVER_GREEN | DRIVER_RED,
        DRIVER_RED);
}

void DriverDoor_Unlocked(void)
{
    ROM_GPIOPinWrite(
        GPIO_PORTD_BASE,
        DRIVER_GREEN | DRIVER_RED,
        DRIVER_GREEN);
}

void PassengerDoor_Locked(void)
{
    ROM_GPIOPinWrite(
        GPIO_PORTD_BASE,
        PASS_GREEN | PASS_RED,
        PASS_RED);
}

void PassengerDoor_Unlocked(void)
{
    ROM_GPIOPinWrite(
        GPIO_PORTD_BASE,
        PASS_GREEN | PASS_RED,
        PASS_GREEN);
}

void AllDoors_Locked(void)
{
    DriverDoor_Locked();
    PassengerDoor_Locked();
}

void AllDoors_Unlocked(void)
{
    DriverDoor_Unlocked();
    PassengerDoor_Unlocked();
}