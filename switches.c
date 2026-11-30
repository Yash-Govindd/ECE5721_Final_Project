/*
 * Filename: switches.c
 *
 * Description:
 * SW1 -> PF4 (active low)
 * SW2 -> PF0 (active low)
 *
 * Internal pull-up resistors enabled.
 */

#include "switches.h"
#include "header.h"

static const uint8_t switch_pin[2] =
{
    GPIO_PIN_4,     // SW1
    GPIO_PIN_0      // SW2
};

void Switches_Init(void)
{
    ROM_SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOF);

    while(!ROM_SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOF))
    {
    }

    /* Unlock PF0 */
    HWREG(GPIO_PORTF_BASE + GPIO_O_LOCK) = GPIO_LOCK_KEY;
    HWREG(GPIO_PORTF_BASE + GPIO_O_CR) |= GPIO_PIN_0;
    HWREG(GPIO_PORTF_BASE + GPIO_O_LOCK) = 0;

    /* Configure PF4 and PF0 as inputs */
    ROM_GPIOPinTypeGPIOInput(
        GPIO_PORTF_BASE,
        GPIO_PIN_4 | GPIO_PIN_0
    );

    /* Enable internal pull-ups */
    ROM_GPIOPadConfigSet(
        GPIO_PORTF_BASE,
        GPIO_PIN_4 | GPIO_PIN_0,
        GPIO_STRENGTH_2MA,
        GPIO_PIN_TYPE_STD_WPU
    );
}

/* Returns true while switch is pressed */
bool Switch_IsDown(uint8_t which)
{
    return (ROM_GPIOPinRead(
                GPIO_PORTF_BASE,
                switch_pin[which]) == 0);
}