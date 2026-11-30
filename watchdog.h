
#ifndef SECURITY_WATCHDOG_H
#define SECURITY_WATCHDOG_H

#include <stdint.h>
#include <stdbool.h>

void SecurityWatchdog_Init(void);
void SecurityWatchdog_Feed(void);

#endif