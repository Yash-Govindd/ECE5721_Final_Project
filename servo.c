
/*
 * Filename: servo.c
 *
 * Description: PWM control for the simulated door locks (dual servo).
 *
 *  PB6 -> M0PWM0 (driver door servo,    Servo1_...)
 *  PB7 -> M0PWM1 (passenger door servo, Servo2_...)
 *  PWM module 0, generator 0 makes the 50 Hz signal for both, set up like the
 *  PWM generator in Lab 4 Part D.  A pulse of SERVO_LOCK_PULSE_US holds the lock
 *  position and SERVO_UNLOCK_PULSE_US the unlock position.
 *
 *  WHY IT BUZZED: a servo hums or buzzes while it is sent pulses and is held
 *  in a position (or is pushed against its end stop).  So after each move a
 *  one-shot timer (TIMER0A for servo 1, TIMER1A for servo 2, set up like the
 *  periodic timer demo) stops that servo's pulses.  The servo has already
 *  arrived by then, and the buzzing stops.
 *  Set SERVO_RELEASE_AFTER_MOVE to 0 to keep sending pulses all the time.
 *
 *  If it STILL buzzes while the pulses are on (during the move), the lock pulse
 *  is probably past the servo's end stop: try 1100 instead of 1000 (and 1900
 *  instead of 2000).
 *
 *  CLOCK NOTE: no PLL, so f_clk = 16 MHz.  The PWM clock is 16 MHz / 8 = 2 MHz,
 *  so the 50 Hz period is 2,000,000 / 50 = 40,000 counts (fits the 16-bit PWM
 *  counter).  RCC PWMDIV is shared with the RGB LED (led.c), which also uses /8.
 *
 *  Handler names TIMER0A_Handler and TIMER1A_Handler must match the vector table
 *  in the startup file (startup_TM4C123.s).
 */

#include "servo.h"

//---TIMING (change these and the compare / reload values follow)---//
#define F_CLK                  16000000UL
#define PWM_CLOCK              2000000UL        // F_CLK / 8
#define SERVO_FREQUENCY_HZ     50UL
#define SERVO_PERIOD           (PWM_CLOCK / SERVO_FREQUENCY_HZ)   // = 40,000 counts

#define SERVO_LOCK_PULSE_US    1100UL           // 1 ms = locked position
#define SERVO_UNLOCK_PULSE_US  1900UL           // 2 ms = unlocked position

#define SERVO_RELEASE_AFTER_MOVE  1             // 1 = stop the pulses after a move
#define SERVO_MOVE_MS             800UL         // time the servo gets to arrive
#define RELOAD                    ((F_CLK/1000UL)*SERVO_MOVE_MS)

//---SYSTEM CONTROL (clock gating)---//
#define SYS_RCGCGPIO    (*((volatile unsigned long *)0x400FE608))
#define SYS_RCGCPWM     (*((volatile unsigned long *)0x400FE640))
#define SYS_RCGCTIMER   (*((volatile unsigned long *)0x400FE604))
#define SYS_PRGPIO      (*((volatile unsigned long *)0x400FEA08))
#define SYS_PRPWM       (*((volatile unsigned long *)0x400FEA40))
#define SYS_PRTIMER     (*((volatile unsigned long *)0x400FEA04))
#define SYS_RCC         (*((volatile unsigned long *)0x400FE060))

//---GPIO PORT B (PB6 = M0PWM0, PB7 = M0PWM1)---//
#define PORTB_AFSEL     (*((volatile unsigned long *)0x40005420))
#define PORTB_DEN       (*((volatile unsigned long *)0x4000551C))
#define PORTB_PCTL      (*((volatile unsigned long *)0x4000552C))

//---PWM MODULE 0, GENERATOR 0---//
#define PWM0_ENABLE     (*((volatile unsigned long *)0x40028008))
#define PWM0_0_CTL      (*((volatile unsigned long *)0x40028040))
#define PWM0_0_LOAD     (*((volatile unsigned long *)0x40028050))
#define PWM0_0_CMPA     (*((volatile unsigned long *)0x40028058))
#define PWM0_0_CMPB     (*((volatile unsigned long *)0x4002805C))
#define PWM0_0_GENA     (*((volatile unsigned long *)0x40028060))
#define PWM0_0_GENB     (*((volatile unsigned long *)0x40028064))

//---TIMER0A / TIMER1A (32-bit, one-shot)---//
#define TIMER0_CFG      (*((volatile unsigned long *)0x40030000))
#define TIMER0_TAMR     (*((volatile unsigned long *)0x40030004))
#define TIMER0_CTL      (*((volatile unsigned long *)0x4003000C))
#define TIMER0_IMR      (*((volatile unsigned long *)0x40030018))
#define TIMER0_ICR      (*((volatile unsigned long *)0x40030024))
#define TIMER0_TAILR    (*((volatile unsigned long *)0x40030028))

#define TIMER1_CFG      (*((volatile unsigned long *)0x40031000))
#define TIMER1_TAMR     (*((volatile unsigned long *)0x40031004))
#define TIMER1_CTL      (*((volatile unsigned long *)0x4003100C))
#define TIMER1_IMR      (*((volatile unsigned long *)0x40031018))
#define TIMER1_ICR      (*((volatile unsigned long *)0x40031024))
#define TIMER1_TAILR    (*((volatile unsigned long *)0x40031028))

#define TAMR_ONE_SHOT   0x00000001UL   // TAMR = 0x1 -> one-shot mode
#define TATOIM          0x00000001UL   // time-out interrupt enable
#define TATOCINT        0x00000001UL   // clear the time-out interrupt flag
#define TAEN            0x00000001UL   // enable Timer A

//---NVIC (TIMER0A is interrupt number 19, TIMER1A is 21)---//
#define NVIC_EN0        (*((volatile unsigned long *)0xE000E100))
#define IRQ_TIMER0A     19
#define IRQ_TIMER1A     21

//---Servo outputs on/off (PWMENABLE bits)---//
#define OUT_M0PWM0      0x01UL         // PB6, servo 1
#define OUT_M0PWM1      0x02UL         // PB7, servo 2

static void Servo1_SetPulseUs(unsigned long pulse_us);
static void Servo2_SetPulseUs(unsigned long pulse_us);

//=== THE TIMER INTERRUPTS: the servo has arrived, stop its pulses ===//
void TIMER0A_Handler(void)
{
    TIMER0_ICR = TATOCINT;              // REQUIRED: clear the time-out flag
    PWM0_ENABLE &= ~OUT_M0PWM0;         // servo 1 stops buzzing
}

void TIMER1A_Handler(void)
{
    TIMER1_ICR = TATOCINT;              // REQUIRED: clear the time-out flag
    PWM0_ENABLE &= ~OUT_M0PWM1;         // servo 2 stops buzzing
}

// Set up PB6/PB7 as M0PWM0/M0PWM1 with a 50 Hz period, and TIMER0A / TIMER1A
// as the one-shot timers.  Both servos start in the locked position.
void Servo_Init(void)
{
    SYS_RCGCPWM   |= 0x01;              // PWM module 0 clock
    SYS_RCGCGPIO  |= 0x02;              // Port B clock
    SYS_RCGCTIMER |= 0x03;              // TIMER0 and TIMER1 clocks
    while((SYS_PRPWM   & 0x01) == 0) { }
    while((SYS_PRGPIO  & 0x02) == 0) { }
    while((SYS_PRTIMER & 0x03) != 0x03) { }

    // PWM clock = 16 MHz / 8 = 2 MHz (USEPWMDIV = 1, PWMDIV = 0b010)
    SYS_RCC |= 0x00100000;
    SYS_RCC &= ~0x000E0000;
    SYS_RCC |= (2 << 17);

    // PB6 = M0PWM0, PB7 = M0PWM1
    PORTB_AFSEL |= 0xC0;
    PORTB_DEN   |= 0xC0;
    PORTB_PCTL   = (PORTB_PCTL & ~0xFF000000) | 0x44000000;

    // Down-count mode: low on load, high on CMP down -> high time = CMP counts
    PWM0_0_CTL  = 0;
    PWM0_0_GENA = 0x000000C8;
    PWM0_0_GENB = 0x00000C08;
    PWM0_0_LOAD = SERVO_PERIOD - 1;     // period = (LOAD+1) PWM clocks
    PWM0_0_CMPA = (SERVO_LOCK_PULSE_US * (PWM_CLOCK / 1000000UL));
    PWM0_0_CMPB = (SERVO_LOCK_PULSE_US * (PWM_CLOCK / 1000000UL));
    PWM0_0_CTL  = 0x01;

    // TIMER0A and TIMER1A: 32-bit one-shot, interrupt at time-out
    TIMER0_CTL  &= ~TAEN;
    TIMER0_CFG   = 0x00000000;
    TIMER0_TAMR  = TAMR_ONE_SHOT;
    TIMER0_ICR   = TATOCINT;
    TIMER0_IMR  |= TATOIM;
    TIMER1_CTL  &= ~TAEN;
    TIMER1_CFG   = 0x00000000;
    TIMER1_TAMR  = TAMR_ONE_SHOT;
    TIMER1_ICR   = TATOCINT;
    TIMER1_IMR  |= TATOIM;
    NVIC_EN0    |= (1UL << IRQ_TIMER0A) | (1UL << IRQ_TIMER1A);

    Servo1_SetPulseUs(SERVO_LOCK_PULSE_US);   // start in the locked position
    Servo2_SetPulseUs(SERVO_LOCK_PULSE_US);
}

// Move servo 1: set the pulse width, send pulses, and (if enabled) start the
// one-shot timer that stops them once the servo has arrived.
static void Servo1_SetPulseUs(unsigned long pulse_us)
{
    PWM0_0_CMPA = pulse_us * (PWM_CLOCK / 1000000UL);
    PWM0_ENABLE |= OUT_M0PWM0;

#if SERVO_RELEASE_AFTER_MOVE
    TIMER0_CTL  &= ~TAEN;               // restart the timer if it was running
    TIMER0_TAILR = RELOAD - 1;          // period = (TAILR+1)/f_clk  -> N+1 rule
    TIMER0_ICR   = TATOCINT;
    TIMER0_CTL  |= TAEN;
#endif
}

// Same for servo 2.
static void Servo2_SetPulseUs(unsigned long pulse_us)
{
    PWM0_0_CMPB = pulse_us * (PWM_CLOCK / 1000000UL);
    PWM0_ENABLE |= OUT_M0PWM1;

#if SERVO_RELEASE_AFTER_MOVE
    TIMER1_CTL  &= ~TAEN;
    TIMER1_TAILR = RELOAD - 1;
    TIMER1_ICR   = TATOCINT;
    TIMER1_CTL  |= TAEN;
#endif
}

void Servo1_Lock(void)   { Servo1_SetPulseUs(SERVO_LOCK_PULSE_US); }
void Servo1_Unlock(void) { Servo1_SetPulseUs(SERVO_UNLOCK_PULSE_US); }
void Servo2_Lock(void)   { Servo2_SetPulseUs(SERVO_LOCK_PULSE_US); }
void Servo2_Unlock(void) { Servo2_SetPulseUs(SERVO_UNLOCK_PULSE_US); }
