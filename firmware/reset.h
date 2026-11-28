#ifndef LWC_RESET_H
#define LWC_RESET_H
#include <avr/io.h>
#include <avr/wdt.h>
/* Included by one main translation unit per MCU. Capture before C init;
   reset WDRF and disable watchdog inherited from watchdog reset. */
uint8_t reset_cause __attribute__((section(".noinit")));
void capture_reset(void) __attribute__((naked,used,section(".init3")));
void capture_reset(void){reset_cause=MCUSR;MCUSR=0;wdt_disable();}
#endif
