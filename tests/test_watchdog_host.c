

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "watchdog.h"

static uint32_t reload_value;
static uint32_t feed_count;
static uint32_t config_calls;

void SysCtlPeripheralEnable(uint32_t n) { (void)n; }
bool SysCtlPeripheralReady(uint32_t n) { (void)n; return true; }
uint32_t SysCtlClockGet(void) { return 16000000U; }
void WatchdogUnlock(uint32_t n) { (void)n; config_calls++; }
void WatchdogReloadSet(uint32_t n,uint32_t r) { (void)n; reload_value=r; config_calls++; }
void WatchdogResetEnable(uint32_t n) { (void)n; config_calls++; }
void WatchdogStallEnable(uint32_t n) { (void)n; config_calls++; }
void WatchdogEnable(uint32_t n) { (void)n; config_calls++; }
void WatchdogIntClear(uint32_t n) { (void)n; feed_count++; }

int main(void)
{
    SecurityWatchdog_Init();
    assert(config_calls==5U);
    assert(reload_value == 32000000U);
    SecurityWatchdog_Feed();
    assert(feed_count==1U);
    puts("PASS: watchdog API setup and service called (HOST MOCK, NOT RESET)");
    return 0;
}
