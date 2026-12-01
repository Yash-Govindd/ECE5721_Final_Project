# Smartphone Based Automotive Keyless Entry System

ECE 4721/5721 group project by Yashvardhan Govind, Meher Teja Godavarti and Nicholas Brunsden.

The idea is a phone acting as a car key. You type a 6 digit PIN into a Bluetooth terminal app on an Android phone, and the LaunchPad (TM4C123G) checks it. If it's right, you get 5 seconds to unlock the driver door and/or passenger door with the two onboard buttons. Each door is a small servo with a green and a red LED. Whenever a door changes, the board also sends a CAN message so we can see it on a PC with Cangaroo, and we can send lock/unlock commands back.

## How it works

- Phone sends the PIN + Enter over Bluetooth (HC-01 module on UART1). Default PIN is 123456 and it's stored in EEPROM.
- Right PIN: RGB LED goes green for 5 seconds. During that time SW1 unlocks the driver door and SW2 unlocks the passenger door.
- Press the same button again to lock the door. Locking doesn't need a PIN.
- If a door is left unlocked it locks itself after 30 seconds.
- Wrong PIN: yellow LED for 2 seconds. 3 wrong PINs in a row and it ignores PINs for 30 seconds (yellow blinks). The lockout is saved, so resetting the board doesn't clear it.
- To change the PIN, send `CHANGEPIN 123456 654321` (old PIN, then new PIN).
- RGB LED is red when everything is locked.

## CAN messages

Classical CAN at 500 kbit/s with 11 bit IDs.

From the LaunchPad:
- `0x001` system state: 0 locked, 1 unlocked, 2 failed PIN, 3 lockout
- `0x002` heartbeat, a counter sent once a second (handy to check the bus is working)
- `0x101` driver door status: 0 locked, 1 unlocked
- `0x102` passenger door status: 0 locked, 1 unlocked

From the PC:
- `0x201` driver door command: 0 lock, 1 unlock
- `0x202` passenger door command: 0 lock, 1 unlock

Lock commands always work. Unlock commands only work during the 5 second window after a correct PIN, otherwise anyone on the bus could open the doors. The `PaaK.dbc` file gives these names in Cangaroo. Set Cangaroo to 500000 bit/s and turn CAN FD off.

## Pins

- Bluetooth: PB0 (RX), PB1 (TX)
- CAN: PB4 (RX), PB5 (TX), through the CAN transceiver
- Servos: PB6 (driver), PB7 (passenger)
- Door LEDs: driver PA2 green / PA3 red, passenger PD2 green / PD3 red
- Buttons: SW1 = PF4, SW2 = PF0 (the onboard ones)
- RGB LED: PF1 red, PF2 blue, PF3 green
- LCD: RS = PC4, E = PC5, D4-D7 = PE0-PE3
- Debug console: UART0 (PA0/PA1) over the USB cable, 115200 baud

Don't put the driver LEDs on PD0/PD1. Those two are connected to PB6/PB7 on the LaunchPad board, which is the servo signal. We did that at first and the LEDs were dim.

## Code

main.c runs a loop every 10 ms and calls the other modules: bluetooth.c, auth.c (with eeprom_storage.c and security_commands.c for the PIN stuff), lockout.c, switches.c, door.c, servo.c, led.c, can_bus.c, lcd.c and watchdog.c. The Bluetooth and CAN code is based on the professor's example projects.

## Building

Open the project in Keil uVision 5 and add all the .c files plus uartstdio.c and driverlib.lib. Leave out test_auth.c, test_servo.c and test_bluetooth.c since they each have their own main(). Build, flash, then pair the phone with the HC-01 (pairing PIN 1234) and connect with Serial Bluetooth Terminal using the Bluetooth Classic tab. PuTTY on the board's COM port at 115200 shows the debug output.

## Limits

It's a class demo. The PIN goes over Bluetooth in plain text and CAN has no authentication.
