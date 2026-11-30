
/*
 * Filename: lockout.c
 *
 * Description: EEPROM-backed lockout after 3 wrong PINs. The yellow LED blinks
 *              for 30 s, the phone's input is ignored (main.c checks
 *              Lockout_Active()), then the system returns to LOCKED.
 */

#include "lockout.h"
#include "auth.h"
#include "bluetooth.h"
#include "can_bus.h"
#include "led.h"
#include "header.h"

static uint32_t lockout_ticks = 0;     // LED blink counter (auth.c owns the timer)

// Call after a wrong PIN. Announces the lockout when Auth_IsLockedOut()
// reports that authentication is blocked.
bool Lockout_Check(void)
{
    if(!Auth_IsReady() || !Auth_IsLockedOut())
    {
        return false;
    }
    if(lockout_ticks > 0)
    {
        return true;   // already reported this lockout
    }

    lockout_ticks = 1;
    BT_TX_String("Locked out for 30 s\n");
    UARTprintf("Locked out for 30 s\n");
    CAN_SendState(STATE_LOCKOUT);
    return true;
}

bool Lockout_Active(void)
{
    return Auth_IsLockedOut();
}

// Call once every 10 ms. Blinks the yellow LED while auth.c's EEPROM-backed
// lockout is active, then returns to LOCKED (red).
void Lockout_Tick(void)
{
    if(!Auth_IsReady())
    {
        return;        // corrupted EEPROM fails closed, without a timer
    }

    if(!Auth_IsLockedOut())
    {
        if(lockout_ticks > 0)
        {
            lockout_ticks = 0;
            // (auth.c clears the failed-attempt count itself in Auth_Tick)
            RGB_Set(LED_RED);
            BT_TX_String("Lockout over\n");
            UARTprintf("Lockout over\n");
            CAN_SendState(STATE_LOCKED);
        }
        return;
    }

    if(lockout_ticks == 0)
    {
        (void)Lockout_Check();  // handle a lockout restored from EEPROM
    }
    lockout_ticks++;
    if(lockout_ticks >= LOCKOUT_TICKS) lockout_ticks = 1;

    // Blink: on for 0.5 s, off for 0.5 s.
    if((lockout_ticks % 100) >= 50)
    {
        RGB_Set(LED_YELLOW);
    }
    else
    {
        RGB_Set(0, 0, 0);
    }

}
