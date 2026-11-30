#ifndef LED_H_
#define LED_H_

#include <stdint.h>

/* RGB color macros */

#define LED_OFF     0,0,0
#define LED_RED     255,0,0
#define LED_GREEN   0,255,0
#define LED_BLUE    0,0,255
#define LED_YELLOW  255,255,0

void RGB_Init(void);
void RGB_Set(uint8_t red, uint8_t green, uint8_t blue);

#endif