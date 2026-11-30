/*
 * Filename: door.h
 *
 * Description: Driver door and passenger door (lock state, servo, status
 *              LEDs, and the door status frames sent on CAN)
 */

#ifndef DOOR_H
#define DOOR_H

#include <stdint.h>
#include <stdbool.h>

#define DOOR_DRIVER     0       // door switch 1 (PA2)
#define DOOR_PASSENGER  1       // door switch 2 (PA3)
#define DOOR_COUNT      2

// A door locks itself this long after it was unlocked (Door_Tick() runs every 10 ms).
#define DOOR_AUTOLOCK_TICKS  3000   // 30 s

void Door_Init(void);
bool Door_IsUnlocked(uint8_t door);
void Door_Set(uint8_t door, bool unlocked);
void Door_LockAll(void);
void Door_Tick(void);               // call once every 10 ms from the main loop
void Door_Request(uint8_t door, bool allowed);
bool Door_HandleCommand(uint32_t id, const uint8_t *data, uint32_t length,
                        bool may_unlock);

#endif
