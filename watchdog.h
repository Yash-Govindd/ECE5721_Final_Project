
#ifndef SECURITY_WATCHDOG_H
#define SECURITY_WATCHDOG_H

void SecurityWatchdog_Init(void);
/* call only after the main loop has completed normal work. */
void SecurityWatchdog_Feed(void);

#endif
