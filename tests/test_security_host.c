

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "auth.h"
#include "security_commands.h"

static uint8_t eeprom[2048];
static unsigned int eeprom_writes;
static int fail_after_words = -1;

uint32_t EEPROMInit(void) { return 0U; }
uint32_t EEPROMSizeGet(void) { return sizeof(eeprom); }
void SysCtlPeripheralEnable(uint32_t n) { (void)n; }
bool SysCtlPeripheralReady(uint32_t n) { (void)n; return true; }
uint32_t SysCtlClockGet(void) { return 16000000U; }

void EEPROMRead(uint32_t *dst, uint32_t a, uint32_t n)
{
    assert((a % 4U) == 0 && (n % 4U) == 0 && a + n <= sizeof(eeprom));
    memcpy(dst, eeprom + a, n);
}

uint32_t EEPROMProgram(uint32_t *src, uint32_t a, uint32_t n)
{
    uint32_t i;
    assert((a % 4U) == 0 && (n % 4U) == 0 && a + n <= sizeof(eeprom));
    for (i = 0U; i < n; i += 4U)
    {
        if (fail_after_words == 0) return 1U;
        if (fail_after_words > 0) fail_after_words--;
        memcpy(eeprom + a + i, (const uint8_t *)src + i, 4U);
        eeprom_writes++;
    }
    return 0U;
}

static void new_board(void)
{
    memset(eeprom, 0xFF, sizeof(eeprom));
    fail_after_words = -1;
    eeprom_writes = 0U;
    Auth_Init();
    assert(Auth_IsReady());
    assert(!Auth_IsLockedOut());
}

static void test_pin_and_change(void)
{
    new_board();
    assert(Security_ExecuteLine("123456") == SEC_ACCESS_GRANTED);
    assert(Security_ExecuteLine("1234567") == SEC_ACCESS_DENIED);
    assert(Auth_GetFailedAttempts() == 1U);
    assert(Security_ExecuteLine("123456") == SEC_ACCESS_GRANTED);
    assert(Auth_GetFailedAttempts() == 0U);
    assert(Security_ExecuteLine("CHANGEPIN 123456 654321") == SEC_PIN_CHANGED);
    Auth_Init(); /* Simulate power cycle with EEPROM retained. */
    assert(Auth_IsReady());
    assert(Security_ExecuteLine("654321") == SEC_ACCESS_GRANTED);
    assert(Security_ExecuteLine("123456") == SEC_ACCESS_DENIED);
    assert(Auth_GetFailedAttempts() == 1U);
    assert(Security_ExecuteLine("CHANGEPIN 654321 65432x") == SEC_ACCESS_DENIED);
    assert(Security_ExecuteLine("654321") == SEC_ACCESS_GRANTED);
}

static void test_failed_count_and_lockout(void)
{
    int i;
    new_board();
    assert(Security_ExecuteLine("000000") == SEC_ACCESS_DENIED);
    Auth_Init();
    assert(Auth_GetFailedAttempts() == 1U);
    assert(Security_ExecuteLine("999999") == SEC_ACCESS_DENIED);
    Auth_Init();
    assert(Auth_GetFailedAttempts() == 2U);
    assert(Security_ExecuteLine("111111") == SEC_LOCKED_OUT);
    assert(Auth_IsLockedOut());
    assert(Auth_GetFailedAttempts() == 3U);

    /* lockout survives 10 simulated power cycles. */
    for (i = 0; i < 10; ++i)
    {
        Auth_Init();
        assert(Auth_IsReady());
        assert(Auth_IsLockedOut());
        assert(Security_ExecuteLine("123456") == SEC_LOCKED_OUT);
        Auth_Tick(10000U);
        assert(Auth_IsLockedOut());
    }
    Auth_Tick(20000U);
    assert(!Auth_IsLockedOut());
    Auth_Init();
    assert(!Auth_IsLockedOut());
    assert(Auth_GetFailedAttempts() == 0U);
    assert(Security_ExecuteLine("123456") == SEC_ACCESS_GRANTED);
}

static void test_incomplete_write_fails_closed(void)
{
    new_board();
    fail_after_words = 1; // writes the inprogress marker then fails
    assert(Security_ExecuteLine("000000") == SEC_STORAGE_ERROR);
    assert(!Auth_IsReady());
    fail_after_words = -1;
    Auth_Init();
    assert(!Auth_IsReady()); // no rollback of security counters 
    assert(Auth_IsLockedOut());
}

static void test_corrupted_storage_fails_closed(void)
{
    new_board();
    eeprom[20] ^= 0x01;
    Auth_Init();
    assert(!Auth_IsReady());
    assert(Auth_IsLockedOut());
}

int main(void)
{
    test_pin_and_change();
    test_failed_count_and_lockout();
    test_incomplete_write_fails_closed();
    test_corrupted_storage_fails_closed();
    printf("PASS: PIN changes, persistent attempts, 10 reboot lockouts, ");
    printf("write interruption, corruption handling (SIMULATED EEPROM)\n");
    return 0;
}
