#ifndef MOCK_HWCONFIG_H
#define MOCK_HWCONFIG_H
#include <avr/io.h>
#include "pinmap.h"
#define LED_TIMER_vect mock_pwm_isr
static inline void led_timer_init(void){TIMSK0|=_BV(OCIE0A);}
static inline void ADC_setmux(uint8_t mux){(void)mux;}
#endif
