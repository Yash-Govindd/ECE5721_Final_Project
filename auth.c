
#include "auth.h"
#include "eeprom_storage.h"
#include <string.h>

#define AUTH_MAX_FAILURES 3U
#define AUTH_LOCKOUT_MS  30000U

static SecurityData security;
static bool storage_ready = false;
static uint32_t lockout_ms_remaining = 0U;

static bool Auth_ValidPIN(const char *pin)
{
    uint32_t i;
    if (pin == NULL) return false;
    for (i = 0U; i < 6U; i++)
    {
        if (pin[i] < '0' || pin[i] > '9') return false;
    }
    return (pin[6] == '\0');
}

static bool Auth_Save(void)
{
    if (!EEPROMStorage_Save(&security))
    {
        storage_ready = false; 
     return false;
    }
    return true;
}
void Auth_Init(void)
{
    storage_ready = EEPROMStorage_Load(&security);
    lockout_ms_remaining = (storage_ready && security.locked_out != 0U) ?
                           AUTH_LOCKOUT_MS : 0U;
}
bool Auth_IsReady(void)
{
  return storage_ready;
}

bool Auth_IsLockedOut(void)
{
    return !storage_ready || security.locked_out != 0U;
}
bool Auth_CheckPIN(const char *received_pin)
{
    if (Auth_IsLockedOut()) return false;
    if (Auth_ValidPIN(received_pin) &&
        strcmp(received_pin, security.pin) == 0)
    {
        if (security.failed_attempts != 0U)
   {
        security.failed_attempts = 0U;
         if (!Auth_Save()) return false;
        }
       return true;
    }
   if (security.failed_attempts < AUTH_MAX_FAILURES)
        security.failed_attempts++;

    if (security.failed_attempts >= AUTH_MAX_FAILURES)
    {
      security.failed_attempts = AUTH_MAX_FAILURES;
        security.locked_out = 1U;
        lockout_ms_remaining = AUTH_LOCKOUT_MS;
    }
    (void)Auth_Save();
 return false;
}
bool Auth_ChangePIN(const char *old_pin, const char *new_pin)
{
 if (Auth_IsLockedOut() || !Auth_ValidPIN(new_pin)) return false;
    if (!Auth_CheckPIN(old_pin)) return false;

    memcpy(security.pin, new_pin, 7U);
    return Auth_Save();
}
uint32_t Auth_GetFailedAttempts(void)
{
 return storage_ready ? security.failed_attempts : AUTH_MAX_FAILURES;
}
void Auth_Tick(uint32_t elapsed_ms)
{
 if (!storage_ready || security.locked_out == 0U) return;
  if (elapsed_ms >= lockout_ms_remaining)
    {
        lockout_ms_remaining = 0U;
        security.locked_out = 0U;
        security.failed_attempts = 0U;
        (void)Auth_Save();  }
    else
    {
  lockout_ms_remaining -= elapsed_ms;
    }
}
