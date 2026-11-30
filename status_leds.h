#ifndef STATUS_LEDS_H_
#define STATUS_LEDS_H_

void StatusLEDs_Init(void);

void DriverDoor_Locked(void);
void DriverDoor_Unlocked(void);

void PassengerDoor_Locked(void);
void PassengerDoor_Unlocked(void);

void AllDoors_Locked(void);
void AllDoors_Unlocked(void);

#endif