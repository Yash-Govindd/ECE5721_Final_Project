
#ifndef AUTH_H
#define AUTH_H

#include <stdbool.h>
#include <stdint.h>



void Auth_Init(void);
bool Auth_IsReady(void);
bool Auth_CheckPIN(const char *received_pin);
bool Auth_ChangePIN(const char *old_pin, const char *new_pin);
uint32_t Auth_GetFailedAttempts(void);
bool Auth_IsLockedOut(void);

void Auth_Tick(uint32_t elapsed_ms);

#endif
