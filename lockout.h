/*
 * Filename: lockout.h
 *
 * Description: Lockout after 3 wrong PINs in a row
 */

#ifndef LOCKOUT_H
#define LOCKOUT_H

#include <stdint.h>
#include <stdbool.h>

#define LOCKOUT_MAX_FAILED  3       // wrong PINs in a row before the lockout
#define LOCKOUT_TICKS       3000    // 30 s (the main loop runs every 10 ms)

bool Lockout_Check(void);           // call after a wrong PIN; true if a lockout started
bool Lockout_Active(void);          // true while locked out
void Lockout_Tick(void);            // call once every 10 ms from the main loop

#endif
