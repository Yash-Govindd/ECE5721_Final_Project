/*
 * Filename: door.c
 *
 * Description: Driver door and passenger door (lock state, servo, status
 *              LEDs, and the door status frames sent on CAN)
 */

#include "door.h"
#include "can_bus.h"
#include "bluetooth.h"
#include "servo.h"
#include "header.h"

//*****************************************************************************
// Door status LEDs: one green (unlocked) and one red (locked) LED per door,
// each on a GPIO pin with a resistor (about 330 ohm) to GND.
//   Driver door:    green PA2, red PA3
//   Passenger door: green PD2, red PD3
// (Not PD0/PD1: on the LaunchPad they are tied to PB6/PB7, the servo outputs.)
// Nothing breaks if the LEDs are not wired up.
//*****************************************************************************

static const uint32_t led_port[DOOR_COUNT] = { GPIO_PORTA_BASE, GPIO_PORTD_BASE };
static const uint8_t green_pin[DOOR_COUNT] = { GPIO_PIN_2, GPIO_PIN_2 };
static const uint8_t red_pin[DOOR_COUNT]   = { GPIO_PIN_3, GPIO_PIN_3 };

// The door status frame each door sends on CAN.
static const uint32_t status_object[DOOR_COUNT] = { CAN_OBJ_DOOR1, CAN_OBJ_DOOR2 };
static const uint32_t status_id[DOOR_COUNT]     = { CAN_ID_DOOR1_STATUS, CAN_ID_DOOR2_STATUS };
static const char *door_name[DOOR_COUNT]        = { "Driver", "Passenger" };

static bool unlocked[DOOR_COUNT];
static uint32_t lock_ticks[DOOR_COUNT];     // counts down while a door is unlocked

// Move the servo and light the right LED for this door's current state.
static void Door_Apply(uint8_t door)
{
    /* Update door status LEDs */

    ROM_GPIOPinWrite(
        led_port[door],
        green_pin[door] | red_pin[door],
        unlocked[door] ? green_pin[door] : red_pin[door]);

    /* Driver Door -> Servo1 (PB6) */

    if(door == DOOR_DRIVER)
    {
        if(unlocked[door])
        {
            Servo1_Unlock();
        }
        else
        {
            Servo1_Lock();
        }
    }

    /* Passenger Door -> Servo2 (PB7) */

    else if(door == DOOR_PASSENGER)
    {
        if(unlocked[door])
        {
            Servo2_Unlock();
        }
        else
        {
            Servo2_Lock();
        }
    }
}
// Set up the door LEDs and the servo.  Both doors start locked.
void Door_Init(void)
{
    uint8_t door;

    ROM_SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOA);
    ROM_SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOD);
    while(!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOA))
    {
    }
    while(!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOD))
    {
    }
    ROM_GPIOPinTypeGPIOOutput(GPIO_PORTA_BASE, GPIO_PIN_2 | GPIO_PIN_3);
    ROM_GPIOPinTypeGPIOOutput(GPIO_PORTD_BASE, GPIO_PIN_2 | GPIO_PIN_3);

    Servo_Init();

    for(door = 0; door < DOOR_COUNT; door++)
    {
        unlocked[door] = false;
        Door_Apply(door);
    }
}

bool Door_IsUnlocked(uint8_t door)
{
    return unlocked[door];
}

// Lock or unlock one door: servo, LED, debug console, and a status frame on
// CAN (1 data byte: 1 = unlocked, 0 = locked).
void Door_Set(uint8_t door, bool state)
{
    uint8_t data[1];

    if(unlocked[door] == state)
    {
        return;
    }

    unlocked[door] = state;
    lock_ticks[door] = state ? DOOR_AUTOLOCK_TICKS : 0;   // start the 30 s auto-lock
    Door_Apply(door);

    data[0] = state ? 1 : 0;
    CAN_Send(status_object[door], status_id[door], data, 1);

    UARTprintf("%s door %s\n", door_name[door], state ? "unlocked" : "locked");
}

// Call once every 10 ms.  An unlocked door locks itself after DOOR_AUTOLOCK_TICKS
// (30 s); pressing its switch before that locks it early.
void Door_Tick(void)
{
    uint8_t door;

    for(door = 0; door < DOOR_COUNT; door++)
    {
        if(unlocked[door] && lock_ticks[door] > 0)
        {
            lock_ticks[door]--;
            if(lock_ticks[door] == 0)
            {
                Door_Set(door, false);
                BT_TX_String(door_name[door]);
                BT_TX_String(" door auto-locked\n");
            }
        }
    }
}

void Door_LockAll(void)
{
    uint8_t door;

    for(door = 0; door < DOOR_COUNT; door++)
    {
        Door_Set(door, false);
    }
}

// A door switch was pressed (switch 1 = driver, switch 2 = passenger).
//   - A locked door unlocks only while the system is unlocked (inside the timer
//     window after a correct PIN).
//   - An unlocked door locks itself after 30 s (Door_Tick), or when its switch
//     is pressed again; locking never needs the PIN.
// The result is sent to the phone.
void Door_Request(uint8_t door, bool allowed)
{
    /* Door currently unlocked -> always allow locking */

    if(Door_IsUnlocked(door))
    {
        Door_Set(door, false);

        BT_TX_String(door_name[door]);
        BT_TX_String(" door locked\n");

        return;
    }

    /* Door currently locked -> authentication required */

    if(allowed)
    {
        Door_Set(door, true);

        BT_TX_String(door_name[door]);
        BT_TX_String(" door unlocked\n");
    }
    else
    {
        BT_TX_String("Door denied: send PIN first\n");

        UARTprintf("%s door unlock denied\n",
                   door_name[door]);
    }
}


// A door command from the PC: ID CAN_ID_DOOR1_CMD or CAN_ID_DOOR2_CMD, one
// data byte (1 = unlock, 0 = lock).  Locking is always allowed; unlocking only
// when may_unlock is true (the system is unlocked).  Returns true if the
// frame was a door command.
bool Door_HandleCommand(uint32_t id, const uint8_t *data, uint32_t length,
                        bool may_unlock)
{
    uint8_t door;

    if(id == CAN_ID_DOOR1_CMD)
    {
        door = DOOR_DRIVER;
    }
    else if(id == CAN_ID_DOOR2_CMD)
    {
        door = DOOR_PASSENGER;
    }
    else
    {
        return false;
    }

    if(length < 1)
    {
        return true;
    }

    if(data[0] == 0)
    {
        Door_Set(door, false);
    }
    else if(data[0] == 1 && may_unlock)
    {
        Door_Set(door, true);
    }
    else if(data[0] == 1)
    {
        UARTprintf("%s door unlock command ignored: system is locked\n",
                   door_name[door]);
    }

    return true;
}
