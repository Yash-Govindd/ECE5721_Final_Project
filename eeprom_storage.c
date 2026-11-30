
// launchpad EEPROM security storage.


#include "eeprom_storage.h"
#include "driverlib/eeprom.h"
#include "driverlib/sysctl.h"
#include <stddef.h>
#include <string.h>

#define STORE_MAGIC          0x4B594C4BU
#define STORE_VERSION        1U
#define STORE_COMMITTED      0x434F4D54U
#define STORE_WRITING        0x57524954U
#define STORE_SLOT_BYTES     64U
#define STORE_SLOT_COUNT     2U

/* keep each record entirely inside a 64bite EEPROM block */
typedef struct
{
    uint32_t magic;
    uint32_t version;
    uint32_t sequence;
    char pin[8];
    uint32_t failed_attempts;
    uint32_t locked_out;
    uint32_t checksum;
    uint32_t commit;
} StoredRecord;

typedef char StoreRecordFits[(sizeof(StoredRecord) <= STORE_SLOT_BYTES) ? 1 : -1];
typedef char StoreRecordAligned[(sizeof(StoredRecord) % 4U == 0U) ? 1 : -1];

static bool g_store_ready = false;
static uint32_t g_sequence = 0U;
static uint32_t g_active_slot = 0U;
static bool g_has_record = false;

static uint32_t Store_Checksum(const StoredRecord *record)
{
    const uint8_t *bytes = (const uint8_t *)record;
    uint32_t hash = 2166136261U;
    uint32_t i;

    for (i = 0U; i < (uint32_t)offsetof(StoredRecord, checksum); i++)
    {
        hash ^= bytes[i];
        hash *= 16777619U;
    }
    return hash;
}

static bool Store_ValidPIN(const char pin[8])
{
    uint32_t i;
    for (i = 0U; i < 6U; i++)
    {
        if (pin[i] < '0' || pin[i] > '9') return false;
    }
    return (pin[6] == '\0' && pin[7] == '\0');
}

static bool Store_ValidRecord(const StoredRecord *record)
{
    if (record->magic != STORE_MAGIC || record->version != STORE_VERSION ||
        record->commit != STORE_COMMITTED || record->sequence == 0U ||
        !Store_ValidPIN(record->pin) || record->failed_attempts > 3U ||
        record->locked_out > 1U)
        return false;

    if ((record->locked_out != 0U && record->failed_attempts != 3U) ||
        (record->locked_out == 0U && record->failed_attempts >= 3U))
        return false;

    return (record->checksum == Store_Checksum(record));
}

static bool Store_IsErased(const StoredRecord *record)
{
    const uint32_t *words = (const uint32_t *)record;
    uint32_t i;
    for (i = 0U; i < sizeof(*record) / sizeof(uint32_t); i++)
    {
        if (words[i] != 0xFFFFFFFFU) return false;
    }
    return true;
}

static void Store_CopyOut(const StoredRecord *src, SecurityData *dst)
{
    memcpy(dst->pin, src->pin, sizeof(dst->pin));
    dst->failed_attempts = src->failed_attempts;
    dst->locked_out = src->locked_out;
}

bool EEPROMStorage_Save(const SecurityData *data)
{
    StoredRecord record;
    StoredRecord verify;
    uint32_t target_slot;
    uint32_t address;
    uint32_t writing = STORE_WRITING;
    uint32_t committed = STORE_COMMITTED;

    if (!g_store_ready || data == NULL || !Store_ValidPIN(data->pin) ||
        data->failed_attempts > 3U || data->locked_out > 1U ||
        (data->locked_out != 0U && data->failed_attempts != 3U) ||
        (data->locked_out == 0U && data->failed_attempts >= 3U) ||
        g_sequence == 0xFFFFFFFFU)
        return false;

    target_slot = g_has_record ? (1U - g_active_slot) : 0U;
    address = target_slot * STORE_SLOT_BYTES;
    memset(&record, 0, sizeof(record));
    record.magic = STORE_MAGIC;
    record.version = STORE_VERSION;
    record.sequence = g_sequence + 1U;
    memcpy(record.pin, data->pin, sizeof(record.pin));
    record.failed_attempts = data->failed_attempts;
    record.locked_out = data->locked_out;
    record.checksum = Store_Checksum(&record);
    record.commit = STORE_COMMITTED;

    /* marks slot unfinished before overwriting it.  if power fails initialization refuses to unlock from an older snapshot. */
    if (EEPROMProgram(&writing,
                      address + (uint32_t)offsetof(StoredRecord, commit), 4U) != 0U)
        return false;
    if (EEPROMProgram((uint32_t *)&record, address,
                      (uint32_t)offsetof(StoredRecord, commit)) != 0U)
        return false;
    if (EEPROMProgram(&committed,
                      address + (uint32_t)offsetof(StoredRecord, commit), 4U) != 0U)
        return false;

    EEPROMRead((uint32_t *)&verify, address, sizeof(verify));
    if (!Store_ValidRecord(&verify) || memcmp(&verify, &record, sizeof(record)) != 0)
        return false;

    g_active_slot = target_slot;
    g_sequence = record.sequence;
    g_has_record = true;
    return true;
}

bool EEPROMStorage_Load(SecurityData *data)
{
    StoredRecord first;
    StoredRecord second;
    bool first_valid;
    bool second_valid;
    bool first_erased;
    bool second_erased;
    const StoredRecord *selected;

    g_store_ready = false;
    g_sequence = 0U;
    g_has_record = false;
    g_active_slot = 0U;

    if (data == NULL) return false;

    SysCtlPeripheralEnable(SYSCTL_PERIPH_EEPROM0);
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_EEPROM0)) { }


    if (EEPROMInit() != EEPROM_INIT_OK ||
        EEPROMSizeGet() < (STORE_SLOT_BYTES * STORE_SLOT_COUNT))
        return false;
    g_store_ready = true;

    EEPROMRead((uint32_t *)&first, 0U, sizeof(first));
    EEPROMRead((uint32_t *)&second, STORE_SLOT_BYTES, sizeof(second));
    first_valid = Store_ValidRecord(&first);
    second_valid = Store_ValidRecord(&second);
    first_erased = Store_IsErased(&first);
    second_erased = Store_IsErased(&second);

  
    if ((!first_valid && !first_erased) || (!second_valid && !second_erased))
        return false;

    if (!first_valid && !second_valid)
    {

        memset(data, 0, sizeof(*data));
        memcpy(data->pin, "123456", 7U);
        return EEPROMStorage_Save(data);
    }
    if (first_valid && second_valid)
    {
        if (first.sequence == second.sequence) return false;
        selected = (first.sequence > second.sequence) ? &first : &second;
        g_active_slot = (first.sequence > second.sequence) ? 0U : 1U;
    }
    else
    {
        selected = first_valid ? &first : &second;
        g_active_slot = first_valid ? 0U : 1U;
    }
    g_has_record = true;
    g_sequence = selected->sequence;
    Store_CopyOut(selected, data);
    return true;
}
