
#ifndef EEPROM_STORAGE_H
#define EEPROM_STORAGE_H

#include <stdbool.h>
#include <stdint.h>


typedef struct
{
    char pin[8];               /* Six digits, NUL, reserved NUL. */
    uint32_t failed_attempts;  
    uint32_t locked_out;       /* 0 or 1; retained across resets. */
} SecurityData;

/* returns false on corruption or unavailable EEPROM: fail closed. */
bool EEPROMStorage_Load(SecurityData *data);
bool EEPROMStorage_Save(const SecurityData *data);

#endif
