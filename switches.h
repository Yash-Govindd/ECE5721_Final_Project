/*
 * Filename: switches.h
 *
 * Description: External door switches (push buttons wired to GND)
 */

#ifndef SWITCHES_H
#define SWITCHES_H

#include <stdbool.h>
#include <stdint.h>

#define SWITCH_DRIVER     0     // door switch 1: PF4
#define SWITCH_PASSENGER  1     // door switch 2: PF0

void Switches_Init(void);
bool Switch_IsDown(uint8_t which);

#endif
