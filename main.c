
/*
 * Filename: main.c
 * 
 *
 * Description: main source file
 * 
 */
 
// Wiring:  module TXD -> PB0 (U1RX)   module RXD -> PB1 (U1TX)
//          module GND -> GND          module VCC -> 5 V (VBUS) 
//
// UART0 is the debug console on the USB
// UART1_Handler is the UART1 entry of the vector table in startup_keil.s.
//
// Phone sends a six-digit PIN or CHANGEPIN oldPIN newPIN, ending in Enter.
// PIN bytes are never echoed to Bluetooth or the debug terminal.
// Pressing SW1 or SW2 sends a message to the phone.

#include "header.h"
#include "auth.h"
#include "bluetooth.h"
#include "led.h"
#include "servo.h"
#include "security_commands.h"
#include "watchdog.h"
#include <string.h>

// Wait about the given number of milliseconds.
// Each SysCtlDelay loop is 3 clocks.
void delay_ms(uint32_t ms)
{
    while(ms--)
    {
        ROM_SysCtlDelay(ROM_SysCtlClockGet() / 3000);
    }
}

//*****************************************************************************
// Buttons: SW1 (PF4) and SW2 (PF0).  Each reads 0 while pressed.
//*****************************************************************************

void Buttons_Init(void)
{
    ROM_SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOF);

    // PF0 is locked at reset (it can also be the NMI input), so unlock it
    // before it can be set up as a normal input.
    HWREG(GPIO_PORTF_BASE + GPIO_O_LOCK) = GPIO_LOCK_KEY;
    HWREG(GPIO_PORTF_BASE + GPIO_O_CR) |= GPIO_PIN_0;
    HWREG(GPIO_PORTF_BASE + GPIO_O_LOCK) = 0;

    ROM_GPIOPinTypeGPIOInput(GPIO_PORTF_BASE, GPIO_PIN_0 | GPIO_PIN_4);
    ROM_GPIOPadConfigSet(GPIO_PORTF_BASE, GPIO_PIN_0 | GPIO_PIN_4,
                         GPIO_STRENGTH_2MA, GPIO_PIN_TYPE_STD_WPU);
}

//*****************************************************************************
// Program
//*****************************************************************************

// The main loop runs every 10 ms, so these are counts of 10 ms steps.
#define UNLOCK_TICKS  500    // stay green for 5 s, then lock again
#define FAIL_TICKS    200    // stay yellow for 2 s, then back to locked

void init(void)
{
    // Run directly from the 16 MHz crystal.
    ROM_SysCtlClockSet(SYSCTL_SYSDIV_1 | SYSCTL_USE_OSC | SYSCTL_OSC_MAIN |
                       SYSCTL_XTAL_16MHZ);

    // Debug console: UART0 on GPIO A0/A1, 115,200 8-N-1, used by UARTprintf().
    ROM_SysCtlPeripheralEnable(SYSCTL_PERIPH_UART0);
    ROM_SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOA);
    GPIOPinConfigure(GPIO_PA0_U0RX);
    GPIOPinConfigure(GPIO_PA1_U0TX);
    ROM_GPIOPinTypeUART(GPIO_PORTA_BASE, GPIO_PIN_0 | GPIO_PIN_1);
    UARTStdioConfig(0, 115200, ROM_SysCtlClockGet());

    BT_Init();
    Buttons_Init();
    RGB_Init();
    Servo_Init();      // Start the physical lock in its locked position.
    Servo_Lock();

    ROM_IntMasterEnable();
}

int main(void)
{
    bool sw1, sw2;
    bool sw1_was = false;
    bool sw2_was = false;
    char received_line[40];  // PIN or CHANGEPIN command (no dynamic allocation).
    uint8_t line_length = 0;
    uint32_t hold_ticks = 0;  // counts down while green or yellow is shown
    bool line_invalid = false;
	
    init();
    RGB_Set(LED_RED);         // Locked even if EEPROM initialization fails.
    SecurityWatchdog_Init(); // Starts before EEPROM reads (hung setup resets).
    Auth_Init();             // Restores PIN, failure count and lockout from EEPROM.
    BT_Flush();                // discard anything received during start-up

    //UARTprintf("\nHC-02 bluetooth test started\n");
    UARTprintf("\nBluetooth authentication demo started\n");
    UARTprintf("Pair the phone with the Bluetooth module first (module pairing PIN 1234),\n");
    UARTprintf("then connect with Serial Bluetooth Terminal on Phone.\n");
    UARTprintf("Send six digits + Enter, or CHANGEPIN oldPIN newPIN + Enter.\n");
    if (!Auth_IsReady())
        UARTprintf("EEPROM ERROR: access disabled. Do not erase automatically.\n");
    else if (Auth_IsLockedOut())
        UARTprintf("Authentication locked out after reset.\n");
    //UARTprintf("Send r, g, b or o from the phone to change the LED.\n");

    while(1)
    {
        /* Bluetooth serial data; unlike the original demo, do not echo
           passwords or dump received PIN characters to the debug console. */
        while (BT_RX_Available())
        {
            uint8_t c = BT_RX_Read();

            if (c == '\r' || c == '\n')
            {
                if (line_length != 0U || line_invalid)
                {
                    SecurityCommandResult result;
                    received_line[line_length] = '\0';

#if defined(ENABLE_WATCHDOG_STALL_TEST)

                    if (!line_invalid && strcmp(received_line, "TESTHANG") == 0)
                    {
                        UARTprintf("Deliberately stopping the main loop.\n");
                        while (1) { } // watchdog deliberately not serviced
                    }
#endif
                    result = Security_ExecuteLine(line_invalid ? "" : received_line);
                    switch (result)
                    {
                        case SEC_ACCESS_GRANTED:
                            RGB_Set(LED_GREEN);
                            hold_ticks = UNLOCK_TICKS;
                            Servo_Unlock();
                            BT_TX_String("\r\nAccess granted\r\n");
                            UARTprintf("Authentication successful\n");
                            break;

                        case SEC_PIN_CHANGED:
                            BT_TX_String("\r\nPIN changed\r\n");
                            UARTprintf("PIN changed successfully\n");
                            break;

                        case SEC_LOCKED_OUT:
                        case SEC_STORAGE_ERROR:
                            RGB_Set(LED_RED);
                            Servo_Lock();
                            hold_ticks = 0U;
                            if (result == SEC_STORAGE_ERROR)
                                BT_TX_String("\r\nSecurity storage error; locked\r\n");
                            else
                                BT_TX_String("\r\nToo many attempts; locked\r\n");
                            UARTprintf("Authentication unavailable; locked\n");
                            break;

                        case SEC_ACCESS_DENIED:
                        default:
                            RGB_Set(LED_YELLOW);
                            hold_ticks = FAIL_TICKS;
                            BT_TX_String("\r\nAccess denied\r\n");
                            UARTprintf("Authentication failed (%u attempts)\n",
                                       Auth_GetFailedAttempts());
                            break;
                    }
                }
                line_length = 0U;
                line_invalid = false;
            }
            else if (c >= ' ' && c <= '~')
            {
                if (line_length < sizeof(received_line) - 1U)
                    received_line[line_length++] = (char)c;
                else
                    line_invalid = true;
            }
            else
            {
                line_invalid = true;
            }
        }

        /* bluetooth Rx code */
        
				// LaunchPad -> Phone: send a message when SW1 or SW2 changes.
	
					sw1 = (ROM_GPIOPinRead(GPIO_PORTF_BASE, GPIO_PIN_4) == 0);
					sw2 = (ROM_GPIOPinRead(GPIO_PORTF_BASE, GPIO_PIN_0) == 0);

					if(sw1 && !sw1_was)
					{
							BT_TX_String("SW1 pressed\n");
							UARTprintf("Sent: SW1 pressed\n");
					}
					if(!sw1 && sw1_was)
					{
							BT_TX_String("SW1 released\n");
							UARTprintf("Sent: SW1 released\n");
					}
					if(sw2 && !sw2_was)
					{
							BT_TX_String("SW2 pressed\n");
							UARTprintf("Sent: SW2 pressed\n");
					}
					if(!sw2 && sw2_was)
					{
							BT_TX_String("SW2 released\n");
							UARTprintf("Sent: SW2 released\n");
					}
					sw1_was = sw1;
					sw2_was = sw2;
       
			 /* end bluetooth Rx code */

        // Check the buttons every 10 ms (also debounces them).
        delay_ms(10);
        Auth_Tick(10U);  // Approximate powered-on lockout countdown.

        // Return to LOCKED (red) when the green or yellow hold time is over.
        if(hold_ticks > 0)
        {
            hold_ticks--;
            if(hold_ticks == 0U)
            {
                RGB_Set(LED_RED);
                Servo_Lock();
                UARTprintf("Locked\n");
            }
        }
        /* never refresh a stalled main loop from an interrupt handler. */
        SecurityWatchdog_Feed();
    }
}
