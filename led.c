/*
 * RGB LED
 * PF1 = Red
 * PF2 = Blue
 * PF3 = Green
 */

#include "led.h"
#include "header.h"

#define RGB_PERIOD 2000

static void RGB_SetChannel(uint32_t output,
                           uint32_t output_bit,
                           uint8_t level)
{
    if(level == 0)
    {
        ROM_PWMOutputState(PWM1_BASE, output_bit, false);
    }
    else
    {
        ROM_PWMPulseWidthSet(
            PWM1_BASE,
            output,
            (level * RGB_PERIOD) / 255);

        ROM_PWMOutputState(
            PWM1_BASE,
            output_bit,
            true);
    }
}

void RGB_Set(uint8_t red, uint8_t green, uint8_t blue)
{
    RGB_SetChannel(PWM_OUT_5, PWM_OUT_5_BIT, red);
    RGB_SetChannel(PWM_OUT_6, PWM_OUT_6_BIT, blue);
    RGB_SetChannel(PWM_OUT_7, PWM_OUT_7_BIT, green);
}

void RGB_Init(void)
{
    ROM_SysCtlPWMClockSet(SYSCTL_PWMDIV_8);

    ROM_SysCtlPeripheralEnable(SYSCTL_PERIPH_PWM1);
    ROM_SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOF);

    while(!ROM_SysCtlPeripheralReady(SYSCTL_PERIPH_PWM1))
    {
    }

    while(!ROM_SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOF))
    {
    }

    GPIOPinConfigure(GPIO_PF1_M1PWM5);
    GPIOPinConfigure(GPIO_PF2_M1PWM6);
    GPIOPinConfigure(GPIO_PF3_M1PWM7);

    ROM_GPIOPinTypePWM(
        GPIO_PORTF_BASE,
        GPIO_PIN_1 |
        GPIO_PIN_2 |
        GPIO_PIN_3);

    ROM_PWMGenConfigure(
        PWM1_BASE,
        PWM_GEN_2,
        PWM_GEN_MODE_DOWN |
        PWM_GEN_MODE_NO_SYNC);

    ROM_PWMGenConfigure(
        PWM1_BASE,
        PWM_GEN_3,
        PWM_GEN_MODE_DOWN |
        PWM_GEN_MODE_NO_SYNC);

    ROM_PWMGenPeriodSet(
        PWM1_BASE,
        PWM_GEN_2,
        RGB_PERIOD);

    ROM_PWMGenPeriodSet(
        PWM1_BASE,
        PWM_GEN_3,
        RGB_PERIOD);

    ROM_PWMGenEnable(PWM1_BASE, PWM_GEN_2);
    ROM_PWMGenEnable(PWM1_BASE, PWM_GEN_3);

    RGB_Set(0,0,0);
}