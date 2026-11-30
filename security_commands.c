
#include "security_commands.h"
#include "auth.h"
#include <string.h>

/* accepted command formats:
      123456
      CHANGEPIN 123456 654321 
      */
SecurityCommandResult Security_ExecuteLine(const char *line)
{
    if (!Auth_IsReady()) return SEC_STORAGE_ERROR;
    if (Auth_IsLockedOut()) return SEC_LOCKED_OUT;
    if (line == NULL) return SEC_ACCESS_DENIED;

    if (strncmp(line, "CHANGEPIN ", 10U) == 0)
    {
        char old_pin[7];
        const char *new_pin;
        if (strlen(line) != 23U || line[16] != ' ')
            goto invalid;

        memcpy(old_pin, line + 10, 6U);
        old_pin[6] = '\0';
        new_pin = line + 17;
        if (Auth_ChangePIN(old_pin, new_pin)) return SEC_PIN_CHANGED;
    }
    else if (Auth_CheckPIN(line))
    {
        return SEC_ACCESS_GRANTED;
    }

    if (!Auth_IsReady()) return SEC_STORAGE_ERROR;
    if (Auth_IsLockedOut()) return SEC_LOCKED_OUT;
    return SEC_ACCESS_DENIED;

invalid:
    (void)Auth_CheckPIN("");
    if (!Auth_IsReady()) return SEC_STORAGE_ERROR;
    return Auth_IsLockedOut() ? SEC_LOCKED_OUT : SEC_ACCESS_DENIED;
}
