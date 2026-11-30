/*
 * Filename: can_bus.h
 *
 * Description: CAN0 on PB4 (Rx) / PB5 (Tx), through the CAN transceiver to
 *              the USB-CAN adapter on the PC (Cangaroo)
 */

/* CAN code */
#ifndef CAN_BUS_H
#define CAN_BUS_H

#include <stdint.h>
#include <stdbool.h>
#include "inc/hw_can.h"
#include "driverlib/can.h"

// Classical CAN (not FD), 500 kbit/s.  Set the adapter in Cangaroo to match.
#define CAN_BIT_RATE 500000

// Message objects: slots inside the CAN controller (numbers 1-32, not CAN IDs).
// Each frame we send has its own object so one frame can't replace another
// that is still waiting to go out; one more object receives every ID.
#define CAN_OBJ_STATE   1       // sends the system state
#define CAN_OBJ_RX      2       // receives
#define CAN_OBJ_DOOR1   3       // sends the driver door status
#define CAN_OBJ_DOOR2   4       // sends the passenger door status
#define CAN_OBJ_HEART   5       // sends the heartbeat

// CAN IDs.  LaunchPad -> bus (1 data byte each):
#define CAN_ID_STATE         0x001   // 0 locked, 1 unlocked, 2 auth failed, 3 lockout
#define CAN_ID_HEARTBEAT     0x002   // once a second, 4-byte counter (CAN is alive)
#define CAN_ID_DOOR1_STATUS  0x101   // driver door:    1 unlocked, 0 locked
#define CAN_ID_DOOR2_STATUS  0x102   // passenger door: 1 unlocked, 0 locked
// PC (Cangaroo) -> LaunchPad (1 data byte each):
#define CAN_ID_DOOR1_CMD     0x201   // driver door:    1 unlock, 0 lock
#define CAN_ID_DOOR2_CMD     0x202   // passenger door: 1 unlock, 0 lock

// System state sent in the CAN_ID_STATE frame.
#define STATE_LOCKED    0
#define STATE_UNLOCKED  1
#define STATE_FAILED    2
#define STATE_LOCKOUT   3

void        CAN_Init(void);
void        CAN_SendState(uint8_t state);
void        CAN_Send(uint32_t object, uint32_t id, uint8_t *data, uint32_t length);
bool        CAN_Receive(tCANMsgObject *frame, uint8_t *data);
void        CAN_PrintFrame(const tCANMsgObject *frame, const uint8_t *data);
void        CAN_Poll(void);
const char *CAN_ErrorName(uint32_t error);

#endif
/* end CAN code */
