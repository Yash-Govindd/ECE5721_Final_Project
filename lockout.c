/*
 * Filename: lockout.c
 *
 * Description: Lockout after 3 wrong PINs in a row.  The yellow LED blinks
 *              for 30 s, the phone's input is ignored (main.c checks
 *              Lockout_Active()), then the system returns to LOCKED.
 */

#include "lockout.h"
#include "auth.h"
#include "bluetooth.h"
#include "can_bus.h"
#include "led.h"
#include "header.h"

static uint32_t lockout_ticks = 0;     // counts down while locked out

// Call after a wrong PIN.  Starts the lockout when Auth_GetFailedAttempts()
// has reached LOCKOUT_MAX_FAILED.
bool Lockout_Check(void)
{
    if(Auth_GetFailedAttempts() < LOCKOUT_MAX_FAILED)
    {
        return false;
    }

    lockout_ticks = LOCKOUT_TICKS;
    BT_TX_String("Locked out for 30 s\n");
    UARTprintf("Locked out for 30 s\n");
    CAN_SendState(STATE_LOCKOUT);
    return true;
}

bool Lockout_Active(void)
{
    return lockout_ticks > 0;
}

// Call once every 10 ms.  Blinks the yellow LED, and when the time is up
// clears the failed-attempt count and returns to LOCKED (red).
void Lockout_Tick(void)
{
    if(lockout_ticks == 0)
    {
        return;
    }

    lockout_ticks--;

    // Blink: on for 0.5 s, off for 0.5 s.
    if((lockout_ticks % 100) >= 50)
    {
        RGB_Set(LED_YELLOW);
    }
    else
    {
        RGB_Set(0, 0, 0);
    }

    if(lockout_ticks == 0)
    {
        // (auth.c clears the failed-attempt count itself in Auth_Tick)
        RGB_Set(LED_RED);
        BT_TX_String("Lockout over\n");
        UARTprintf("Lockout over\n");
        CAN_SendState(STATE_LOCKED);
    }
}
