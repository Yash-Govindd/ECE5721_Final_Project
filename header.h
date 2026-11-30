/*
 * Filename: header.h
 * 
 *
 * Description: headder file
 * 
 */

#ifndef HEADER_H
#define HEADER_H
#include <stdint.h>
#include <stdbool.h>
#include "inc/hw_gpio.h"
#include "inc/hw_ints.h"
#include "inc/hw_memmap.h"
#include "inc/hw_types.h"
#include "driverlib/gpio.h"
#include "driverlib/interrupt.h"
#include "driverlib/pin_map.h"
#include "driverlib/pwm.h"
#include "driverlib/rom.h"
#include "driverlib/sysctl.h"
#include "driverlib/uart.h"
#include "utils/uartstdio.h"
#include "driverlib/watchdog.h"

/* Function decleration */
void blink(void);
void count_func(void);

#endif

