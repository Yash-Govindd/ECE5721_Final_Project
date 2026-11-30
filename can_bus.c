/*
 * Filename: can_bus.c
 *
 * Description: CAN0 on PB4 (Rx) / PB5 (Tx), through the CAN transceiver to
 *              the USB-CAN adapter on the PC (Cangaroo)
 */

#include "can_bus.h"
#include "header.h"

//*****************************************************************************
/* CAN code */
// CAN, adapted from the professor's can_simple_example (which is based on
// TI's simple_tx and simple_rx CAN examples in TivaWare).
//
// CAN0 is at PB4 (Rx) and PB5 (Tx).  CAN0_Handler is the CAN0 entry of the
// vector table in startup_TM4C123.s.
//
// The CAN controller has 32 "message objects": slots that each hold one frame
// to send or one kind of frame to receive.  Sending hands a frame to the
// controller and returns right away; the controller sends it, retrying until
// another node acknowledges it.
//*****************************************************************************

// Set by the interrupt, read by CAN_Poll() and CAN_Receive().
static volatile uint32_t tx_done_count = 0;    // frames sent and acknowledged
static volatile bool rx_waiting = false;       // a received frame is waiting in CAN_OBJ_RX
static volatile uint32_t bus_error = CAN_STATUS_LEC_NONE;  // last error seen on the bus
static volatile bool bus_off = false;          // too many errors: controller stopped

// What CAN_Poll() has already reported.
static uint32_t tx_done_seen = 0;
static uint32_t error_seen = CAN_STATUS_LEC_NONE;

// Set up CAN_OBJ_RX to receive every frame: a received ID is accepted when
// (ID & mask) == (ui32MsgID & mask), and a mask of 0 matches everything.
static void CAN_SetupReceive(void)
{
    tCANMsgObject rx_object;

    rx_object.ui32MsgID = 0;
    rx_object.ui32MsgIDMask = 0;
    rx_object.ui32Flags = MSG_OBJ_RX_INT_ENABLE | MSG_OBJ_USE_ID_FILTER;
    rx_object.ui32MsgLen = 8;
    rx_object.pui8MsgData = 0;
    ROM_CANMessageSet(CAN0_BASE, CAN_OBJ_RX, &rx_object, MSG_OBJ_TYPE_RX);
}

// Set up CAN0 on PB4/PB5 at CAN_BIT_RATE, and its interrupt.
void CAN_Init(void)
{
    tCANBitClkParms bit_timing;

    // Set GPIO B4 and B5 as CAN0 Rx and Tx.
    ROM_SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOB);
    GPIOPinConfigure(GPIO_PB4_CAN0RX);
    GPIOPinConfigure(GPIO_PB5_CAN0TX);
    ROM_GPIOPinTypeCAN(GPIO_PORTB_BASE, GPIO_PIN_4 | GPIO_PIN_5);

    ROM_SysCtlPeripheralEnable(SYSCTL_PERIPH_CAN0);
    while(!ROM_SysCtlPeripheralReady(SYSCTL_PERIPH_CAN0))
    {
    }
    ROM_CANInit(CAN0_BASE);

    // Set the bit rate and sample point (assumes the 16 MHz system clock).
    // Each bit is 16 time quanta (TQ) of 2 clocks: 16 MHz / 2 / 16 = 500 kbit/s.
    // The bus is read after 1 + 13 TQ, 87.5% of the way through the bit: the
    // usual sample point for 500 kbit/s, and Cangaroo's default.
    bit_timing.ui32SyncPropPhase1Seg = 13;  // TQ before the sample point (plus 1 sync TQ)
    bit_timing.ui32Phase2Seg = 2;           // TQ after the sample point
    bit_timing.ui32SJW = 2;                 // max TQ a bit can stretch/shrink to stay in sync
    bit_timing.ui32QuantumPrescaler = 2;    // system clocks per TQ
    ROM_CANBitTimingSet(CAN0_BASE, &bit_timing);

    // Interrupt when a message object sends or receives a frame, and when the
    // controller's status changes (errors, or a frame went by OK).
    ROM_CANIntEnable(CAN0_BASE, CAN_INT_MASTER | CAN_INT_ERROR | CAN_INT_STATUS);
    ROM_IntEnable(INT_CAN0);

    // Start taking part in the bus.
    ROM_CANEnable(CAN0_BASE);

    CAN_SetupReceive();
}

// Send a frame with an 11-bit ID and 0-8 data bytes, using message object
// "object".  Returns right away; the interrupt adds one to tx_done_count when
// another node has acknowledged the frame.
void CAN_Send(uint32_t object, uint32_t id, uint8_t *data, uint32_t length)
{
    tCANMsgObject tx_object;

    tx_object.ui32MsgID = id;
    tx_object.ui32MsgIDMask = 0;
    tx_object.ui32Flags = MSG_OBJ_TX_INT_ENABLE;
    tx_object.ui32MsgLen = length;
    tx_object.pui8MsgData = data;
    ROM_CANMessageSet(CAN0_BASE, object, &tx_object, MSG_OBJ_TYPE_TX);
}

// Send the system state (STATE_...) as a 1-byte frame.
void CAN_SendState(uint8_t state)
{
    CAN_Send(CAN_OBJ_STATE, CAN_ID_STATE, &state, 1);
}

// If a received frame is waiting, copy it into frame (its data bytes go into
// data, which must hold 8 bytes) and return true.  Otherwise return false.
bool CAN_Receive(tCANMsgObject *frame, uint8_t *data)
{
    if(!rx_waiting)
    {
        return false;
    }

    // Clear the flag first, so a frame arriving during the read isn't missed.
    rx_waiting = false;

    frame->pui8MsgData = data;
    ROM_CANMessageGet(CAN0_BASE, CAN_OBJ_RX, frame, false);

    // CANMessageGet() reports the "frames lost" flag but doesn't clear it, so
    // it would show on every frame from now on.  Setting up the message
    // object again clears it.
    if(frame->ui32Flags & MSG_OBJ_DATA_LOST)
    {
        CAN_SetupReceive();
    }

    return true;
}

// Show a received frame on the debug console.
void CAN_PrintFrame(const tCANMsgObject *frame, const uint8_t *data)
{
    uint32_t i;

    // The controller holds only one received frame; if another arrived before
    // we read this one, the older one was lost.
    if(frame->ui32Flags & MSG_OBJ_DATA_LOST)
    {
        UARTprintf("(frames lost: they came faster than we read them)\n");
    }

    if(frame->ui32Flags & MSG_OBJ_EXTENDED_ID)
    {
        UARTprintf("Received ID 0x%08x:", frame->ui32MsgID);
    }
    else
    {
        UARTprintf("Received ID 0x%03x:", frame->ui32MsgID);
    }
    for(i = 0; i < frame->ui32MsgLen && i < 8; i++)
    {
        UARTprintf(" %02x", data[i]);
    }
    UARTprintf("\n");
}

// A short description of a CAN error code, with the likely cause.
const char *CAN_ErrorName(uint32_t error)
{
    switch(error)
    {
        case CAN_STATUS_LEC_STUFF:
            return "stuff error (adapter at a different bit rate?)";
        case CAN_STATUS_LEC_FORM:
            return "form error (adapter at a different bit rate, or in FD mode?)";
        case CAN_STATUS_LEC_ACK:
            return "no ACK: no other node acknowledged the frame "
                   "(adapter not connected/opened? CANH/CANL wiring?)";
        case CAN_STATUS_LEC_BIT1:
            return "bit 1 error: sent recessive but the bus was dominant "
                   "(CANH/CANL shorted?)";
        case CAN_STATUS_LEC_BIT0:
            return "bit 0 error: sent dominant but the bus stayed recessive "
                   "(TX/RX swapped? transceiver unpowered?)";
        case CAN_STATUS_LEC_CRC:
            return "CRC error (noise, or bit rate mismatch)";
        default:
            return "none";
    }
}

// Call this from the main loop.  Reports on the debug console when a frame
// was acknowledged or the bus error changed, and restarts CAN after "bus off".
void CAN_Poll(void)
{
    static uint32_t heartbeat_ticks = 0;    // main loop runs every 10 ms
    static uint32_t heartbeat_count = 0;
    uint8_t beat[4];
    uint32_t error;

    // Once a second: send a heartbeat (a 4-byte counter, most significant byte
    // first).  If it shows up in Cangaroo, the wiring and the setup work.
    heartbeat_ticks++;
    if(heartbeat_ticks >= 100)
    {
        heartbeat_ticks = 0;
        beat[0] = (uint8_t)(heartbeat_count >> 24);
        beat[1] = (uint8_t)(heartbeat_count >> 16);
        beat[2] = (uint8_t)(heartbeat_count >> 8);
        beat[3] = (uint8_t)heartbeat_count;
        heartbeat_count++;
        CAN_Send(CAN_OBJ_HEART, CAN_ID_HEARTBEAT, beat, 4);
    }

    // A sent frame was acknowledged.
    if(tx_done_count != tx_done_seen)
    {
        tx_done_seen = tx_done_count;
        UARTprintf("  CAN frame acknowledged (%u so far)\n", tx_done_seen);
    }

    // The error state changed: show it.
    error = bus_error;
    if(error != error_seen)
    {
        error_seen = error;
        if(error == CAN_STATUS_LEC_NONE)
        {
            UARTprintf("CAN bus OK\n");
        }
        else
        {
            UARTprintf("CAN error: %s\n", CAN_ErrorName(error));
        }
    }

    // Too many errors made the controller shut itself off: start it again.
    if(bus_off)
    {
        bus_off = false;
        UARTprintf("CAN bus off (too many errors), restarting CAN\n");
        ROM_CANEnable(CAN0_BASE);
    }
}

// CAN0 interrupt.  The controller reports one cause at a time: either a
// status change or the number of the message object that needs attention.
static void CAN_IntHandler(void)
{
    uint32_t cause = ROM_CANIntStatus(CAN0_BASE, CAN_INT_STS_CAUSE);
    uint32_t status;
    uint32_t error;

    if(cause == CAN_INT_INTID_STATUS)
    {
        // Reading the status also clears this interrupt.
        status = ROM_CANStatusGet(CAN0_BASE, CAN_STS_CONTROL);

        // This interrupt also comes after every good frame, so only record
        // real errors (codes 1-6).
        error = status & CAN_STATUS_LEC_MSK;
        if(error >= CAN_STATUS_LEC_STUFF && error <= CAN_STATUS_LEC_CRC)
        {
            bus_error = error;
        }

        if(status & CAN_STATUS_BUS_OFF)
        {
            bus_off = true;
        }
    }
    else if(cause == CAN_OBJ_STATE || cause == CAN_OBJ_DOOR1 ||
            cause == CAN_OBJ_DOOR2 || cause == CAN_OBJ_HEART)
    {
        // One of our frames was sent and acknowledged, so the bus is working.
        ROM_CANIntClear(CAN0_BASE, cause);
        tx_done_count++;
        bus_error = CAN_STATUS_LEC_NONE;
    }
    else if(cause == CAN_OBJ_RX)
    {
        // A frame arrived.  main() reads it with CAN_Receive().
        ROM_CANIntClear(CAN0_BASE, CAN_OBJ_RX);
        rx_waiting = true;
    }
}

void CAN0_Handler(void) {
    CAN_IntHandler();
}
/* end CAN code */
