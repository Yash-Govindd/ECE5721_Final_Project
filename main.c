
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
//   correct PIN      -> green LED for 5 s: a door switch press can unlock a door
//   wrong PIN        -> yellow LED for 2 s
//   3 wrong in a row -> EEPROM-backed lockout for 30 s (auth.c)
// Door switch 1 (SW1, PF4) = driver door, door switch 2 (SW2, PF0) = passenger
// door (switches.c, door.c).  A press locks or unlocks that door and sends its
// status on CAN (can_bus.c).  An unlocked door locks itself after 30 s (door.c).
// CAN0 on PB4 (Rx) / PB5 (Tx) goes through the CAN transceiver to the USB-CAN
// adapter and Cangaroo on the PC.

#include "header.h"
#include "auth.h"
#include "bluetooth.h"
#include "led.h"
#include "servo.h"
#include "security_commands.h"
#include "watchdog.h"
#include <string.h>
#include "switches.h"
#include "can_bus.h"
#include "door.h"
#include "lockout.h"
#include "status_leds.h"
#include "lcd.h"
#include <stdio.h>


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
// Program
//*****************************************************************************

// The main loop runs every 10 ms, so these are counts of 10 ms steps.
#define UNLOCK_TICKS  500    // green for 5 s: the time to press a door switch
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

    SecurityWatchdog_Init();  // reset the board if the main loop hangs
    BT_Init();
    Switches_Init();   // door switches: the onboard SW1 (PF4) / SW2 (PF0)
    RGB_Init();
    Door_Init();       // door LEDs and the servos (Servo_Init), both locked
    CAN_Init();

    ROM_IntMasterEnable();
}

int main(void)
{
    bool sw1, sw2;
    bool sw1_was = false;
    bool sw2_was = false;
    char received_line[40];  // PIN or CHANGEPIN command (no dynamic allocation).
	  char lcd_line[17];  // 16 LCD characters + null terminator
    uint8_t line_length = 0;
    uint32_t hold_ticks = 0;  // counts down while green or yellow is shown
    bool line_invalid = false;
    bool unlocked = false;     // PIN accepted, inside the 5 s window to unlock a door?
		bool lcd_was_locked_out = false;
    tCANMsgObject frame;       // a received CAN frame...
    uint8_t data[8];           // ...and its data bytes
	
    init();
    RGB_Set(LED_RED);         // Locked even if EEPROM initialization fails.
    Auth_Init();             // Restores PIN, failure count and lockout from EEPROM.
	  LCD_Init();
		lcd_was_locked_out = Auth_IsLockedOut();

    if (!Auth_IsReady())
    {
       LCD_ShowStatus("STORAGE ERROR", "SYSTEM LOCKED");
    }
    else if (Auth_IsLockedOut())
    {
       LCD_ShowStatus("SYSTEM LOCKED", "PLEASE WAIT");
    }
    else
    {
       LCD_ShowStatus("DOOR LOCKED", "ENTER PIN");
    }
    BT_Flush();                // discard anything received during start-up
    CAN_SendState(Auth_IsReady() && Auth_IsLockedOut() ?
                  STATE_LOCKOUT : STATE_LOCKED);

    //UARTprintf("\HC-02 bluetooth started\n");
    UARTprintf("\nBluetooth authentication demo started\n");
    UARTprintf("Pair the phone with the Bluetooth module first (module pairing PIN 1234),\n");
    UARTprintf("then connect with Serial Bluetooth Terminal on Phone.\n");
    UARTprintf("Send six digits + Enter, or CHANGEPIN oldPIN newPIN + Enter.\n");
    if (!Auth_IsReady())
        UARTprintf("EEPROM ERROR: access disabled. Do not erase automatically.\n");
    else if (Auth_IsLockedOut())
        UARTprintf("Authentication locked out after reset.\n");
    UARTprintf("Door switch 1 (SW1, PF4) = driver door, switch 2 (SW2, PF0) = passenger door.\n");
    UARTprintf("CAN: classical CAN, %d bit/s, PB4 (Rx) / PB5 (Tx).\n", CAN_BIT_RATE);

    while(1)
    {
        /* Bluetooth serial data; unlike the original demo, do not echo
           passwords or dump received PIN characters to the debug console. */
        while (BT_RX_Available())
        {
            uint8_t c = BT_RX_Read();

            // Ignore bytes that cannot be part of a PIN (e.g. 0xFF noise if the link drops)
            if(!((c >= ' ' && c <= '~') || c == '\r' || c == '\n'))
            {
                continue;
            }

            // Locked out (lockout.c): ignore everything the phone sends.
            if(Lockout_Active())
            {
                line_length = 0U;
                line_invalid = false;
                continue;
            }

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
												// LCD: PIN accepted
                            LCD_ShowStatus("ACCESS GRANTED", "PRESS DOOR SW");
                            hold_ticks = UNLOCK_TICKS;
                            unlocked = true;      // a door switch can unlock a door now
                            BT_TX_String("\r\nAccess granted\r\n");
                            UARTprintf("Authentication successful\n");
                            CAN_SendState(STATE_UNLOCKED);
                            break;

                        case SEC_PIN_CHANGED:
													  LCD_ShowStatus("PIN CHANGED", "SUCCESS");
                            BT_TX_String("\r\nPIN changed\r\n");
                            UARTprintf("PIN changed successfully\n");
                            break;

                        case SEC_LOCKED_OUT:
                        case SEC_STORAGE_ERROR:
                            RGB_Set(LED_RED);
														if (result == SEC_STORAGE_ERROR)
														{
																LCD_ShowStatus("STORAGE ERROR", "SYSTEM LOCKED");
														}
														else
														{
																LCD_ShowStatus("SYSTEM LOCKED", "WAIT 30 SECONDS");
														}
                            hold_ticks = 0U;
                            unlocked = false;
                            Door_LockAll();  // lock both doors when access is denied
                            if (result == SEC_STORAGE_ERROR)
                            {
                                BT_TX_String("\r\nSecurity storage error; locked\r\n");
                                CAN_SendState(STATE_LOCKED);
                            }
                            else
                            {
                                BT_TX_String("\r\nToo many attempts; locked\r\n");
                                Lockout_Check();   // blink yellow + CAN lockout state
                            }
                            UARTprintf("Authentication unavailable; locked\n");
                            break;

                        
													case SEC_ACCESS_DENIED:
													default:
															RGB_Set(LED_YELLOW);
															hold_ticks = FAIL_TICKS;
															unlocked = false;

															// Display number of failed PIN attempts
															snprintf(lcd_line, sizeof(lcd_line),
																			 "ATTEMPTS: %u/3",
																			 (unsigned int)Auth_GetFailedAttempts());

															LCD_ShowStatus("INVALID PIN", lcd_line);

															BT_TX_String("\r\nAccess denied\r\n");
															UARTprintf("Authentication failed (%u attempts)\n",
																				 Auth_GetFailedAttempts());
															CAN_SendState(STATE_FAILED);

															if(Lockout_Check())
															{
																	hold_ticks = 0U;

																	// Override the failed-attempt message during lockout
																	LCD_ShowStatus("SYSTEM LOCKED", "WAIT 30 SECONDS");
															}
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

        // revokes access and secure both doors if EEPROM security locks out
        if (Auth_IsLockedOut() &&
            (unlocked || Door_IsUnlocked(DOOR_DRIVER) ||
             Door_IsUnlocked(DOOR_PASSENGER)))
        {
            unlocked = false;
            hold_ticks = 0U;
            Door_LockAll();
        }

        // Door switch 1 = driver door, door switch 2 = passenger door.
        // A press toggles that door (door.c): unlocking needs the 5 s window.
        sw1 = Switch_IsDown(SWITCH_DRIVER);
        sw2 = Switch_IsDown(SWITCH_PASSENGER);

        if(sw1 && !sw1_was)
        {
            Door_Request(DOOR_DRIVER, unlocked);
        }
        if(sw2 && !sw2_was)
        {
            Door_Request(DOOR_PASSENGER, unlocked);
        }
        sw1_was = sw1;
        sw2_was = sw2;

        /* CAN code */
        // Report CAN status, and handle a door command sent from the PC
        // (ID 0x201 / 0x202, data 1 = unlock, 0 = lock).
        CAN_Poll();
        if(CAN_Receive(&frame, data))
        {
            CAN_PrintFrame(&frame, data);
            Door_HandleCommand(frame.ui32MsgID, data, frame.ui32MsgLen, unlocked);
        }
        /* end CAN code */

        // Check the buttons every 10 ms (also debounces them).
        delay_ms(10);
        Auth_Tick(10U);  // Approximate powered-on lockout countdown.

        // Lockout (3 wrong PINs): blink yellow, then back to LOCKED.
        Lockout_Tick();
				if (lcd_was_locked_out && !Auth_IsLockedOut())
					{
						LCD_ShowStatus("DOOR LOCKED", "ENTER PIN");
					}

					lcd_was_locked_out = Auth_IsLockedOut();

        // An unlocked door locks itself 30 s after it was unlocked (door.c).
        Door_Tick();

        // Return to LOCKED (red) when the green or yellow hold time is over.
        if(hold_ticks > 0)
        {
            hold_ticks--;
            
						if(hold_ticks == 0U)
						{
								RGB_Set(LED_RED);
								unlocked = false;

								if (Auth_IsLockedOut())
								{
										LCD_ShowStatus("SYSTEM LOCKED", "PLEASE WAIT");
								}
								else if (!Auth_IsReady())
								{
										LCD_ShowStatus("STORAGE ERROR", "SYSTEM LOCKED");
								}
								else if (Door_IsUnlocked(DOOR_DRIVER) ||
												 Door_IsUnlocked(DOOR_PASSENGER))
								{
										LCD_ShowStatus("DOOR UNLOCKED", "AUTO LOCK ACTIVE");
								}
								else
								{
										LCD_ShowStatus("DOOR LOCKED", "ENTER PIN");
								}

								UARTprintf("Timer expired, enter pin to unlock\n");
								CAN_SendState(STATE_LOCKED);
						}

        }
        /* never refresh a stalled main loop from an interrupt handler. */
        SecurityWatchdog_Feed();
    }
}
