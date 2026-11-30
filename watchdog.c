

// interrupts at timeout, resets mcu on second timeout
#include "watchdog.h"
#include "driverlib/watchdog.h"
#include "driverlib/sysctl.h"
#include "inc/hw_memmap.h"

#define WDOG_FIRST_TIMEOUT_SECONDS 2U

void SecurityWatchdog_Init(void)
{
    SysCtlPeripheralEnable(SYSCTL_PERIPH_WDOG0);
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_WDOG0)) { }

    WatchdogUnlock(WATCHDOG0_BASE);
    WatchdogReloadSet(WATCHDOG0_BASE,
                      SysCtlClockGet() * WDOG_FIRST_TIMEOUT_SECONDS);
    WatchdogResetEnable(WATCHDOG0_BASE);
    // allows normal singlestepping while debugging
    //disable for a deliberate stall test performed under a halted debugger
    WatchdogStallEnable(WATCHDOG0_BASE);
    WatchdogEnable(WATCHDOG0_BASE);
}

void SecurityWatchdog_Feed(void)
{
    WatchdogIntClear(WATCHDOG0_BASE);
}
