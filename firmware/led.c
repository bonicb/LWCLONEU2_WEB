/*
 * LWCloneU2
 * Copyright (C) 2013 Andreas Dittrich <lwcloneu2@cithraidt.de>
 *
 * This program is free software; you can redistribute it and/or modify it under the terms of the
 * GNU General Public License as published by the Free Software Foundation;
 * either version 2 of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY;
 * without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along with this program;
 * if not, write to the Free Software Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */
 
#include <stdint.h>
#include <avr/interrupt.h>
#include <avr/io.h>

#include <hwconfig.h>
#include "led.h"
#if defined(__AVR_ATmega2560__)
#include "runtime.h"
#include "gpio_map.h"
#include <avr/pgmspace.h>
#include <util/atomic.h>
#include <string.h>
#endif


#if !defined(LED_TIMER_vect)
	void led_init(void) {}
	void led_update(uint8_t *p8bytes) {}
#else


#define MAP(X, pin, inv) X##pin##_index,
enum { LED_MAPPING_TABLE(MAP) NUMBER_OF_LEDS };
#undef MAP

#define NUMBER_OF_BANKS   ((NUMBER_OF_LEDS + 7) / 8)
#define MAX_PWM 49


#if (NUMBER_OF_LEDS > 32)
	#error "number of led pins is bigger than 32!"
#endif


struct {
	volatile uint8_t enable;
	volatile uint8_t mode;
} g_LED[NUMBER_OF_BANKS * 8];

volatile uint16_t g_dt = 256;  // access is not atomic, but the read in the pwm loop is not critical


static void update_state(uint8_t * p5bytes);
static void update_profile(int8_t k, uint8_t * p8bytes);
static uint8_t profile_duty(uint8_t i, uint16_t t);
static void led_ports_init(void);
static volatile uint8_t policy[32], limits[32], testlevel[32];
static volatile uint16_t testticks[32], elapsed[32];
static volatile uint8_t blocked[32];
static volatile uint32_t actual_mask, local_mask, suppressed;
static volatile uint8_t duty[32];
static volatile uint8_t quiet, stopped=1;
static volatile uint8_t owned[32];
static uint8_t any_owned,nbank,legacy_mapping;
/* Flash-resident physical pin descriptors. Use explicit DDR and PORT addresses
 * (extended AVR ports are not ordinary low I/O registers). */
typedef struct {volatile uint8_t *port,*ddr;uint8_t bit;} gpio_t;
#define GPIO(p,b) {&PORT##p,&DDR##p,1u<<(b)},
#define GPIO_EXT(p,b,inv) GPIO(p,b)
static const gpio_t gpio[PIN_COUNT] PROGMEM={GPIO_INPUT_PINS(GPIO) LED_MAPPING_TABLE(GPIO_EXT)};
#undef GPIO_EXT
#undef GPIO
static volatile uint8_t *out_port[OUT_COUNT];
static uint8_t out_bit[OUT_COUNT];
static void cache_mapping(void){legacy_mapping=1;for(uint8_t i=0;i<OUT_COUNT;i++){gpio_t p;memcpy_P(&p,&gpio[active_cfg.output_pin[i]],sizeof p);out_port[i]=p.port;out_bit[i]=p.bit;if(active_cfg.output_pin[i]!=EXTRA_START+i)legacy_mapping=0;}}

void outputs_apply(void){ATOMIC_BLOCK(ATOMIC_RESTORESTATE){stopped=1;nbank=0;any_owned=0;quiet=0;local_mask=0;suppressed=0;actual_mask=0;cache_mapping();for(uint8_t i=0;i<32;i++){owned[i]=cfg_output(&active_cfg,i);any_owned|=owned[i];policy[i]=active_cfg.out[i].flags;limits[i]=active_cfg.out[i].timeout;g_LED[i].enable=0;g_LED[i].mode=0;duty[i]=0;testticks[i]=elapsed[i]=blocked[i]=0;}led_ports_init();if(any_owned)led_timer_init();else TIMSK0&=~_BV(OCIE0A);}}
void outputs_stop(void){ATOMIC_BLOCK(ATOMIC_RESTORESTATE){stopped=1;nbank=0;actual_mask=0;suppressed|=local_mask;local_mask=0;for(uint8_t i=0;i<32;i++){g_LED[i].enable=0;g_LED[i].mode=0;duty[i]=0;testticks[i]=0;blocked[i]=0;elapsed[i]=0;}led_ports_init();}}
void outputs_test(uint8_t channel,uint8_t level,uint16_t duration){if(channel>=32||!owned[channel])return;ATOMIC_BLOCK(ATOMIC_RESTORESTATE){for(uint8_t i=0;i<32;i++){if(testticks[i])duty[i]=0;testticks[i]=0;}testlevel[channel]=level;testticks[channel]=(duration+9)/10;}}
void outputs_tick(void){ATOMIC_BLOCK(ATOMIC_RESTORESTATE){suppressed&=input_outputs;if(!runtime_outputs_allowed()){suppressed|=input_outputs;local_mask=0;}else local_mask=input_outputs&~suppressed;quiet=night_active;}}
uint32_t outputs_status(void){uint32_t m;ATOMIC_BLOCK(ATOMIC_RESTORESTATE){m=actual_mask;}return m;}




void led_init(void)
{
	/* LED driver */
	led_ports_init();

	// Timer for soft-PWM
	if(any_owned)led_timer_init();
}


void led_update(uint8_t *p8bytes)
{
	
    if(!any_owned||!runtime_outputs_allowed())return;

	if (p8bytes[0] == 64)
	{
		ATOMIC_BLOCK(ATOMIC_RESTORESTATE){stopped=0;update_state(p8bytes + 1);}
		nbank = 0;
	}
	else
	{
		ATOMIC_BLOCK(ATOMIC_RESTORESTATE){update_profile(nbank, p8bytes);}
		nbank = (nbank + 1) & 0x03;
	}
}


static void update_state(uint8_t * p5bytes)
{
	for (int8_t k = 0; k < NUMBER_OF_BANKS; k++)
	{
		uint8_t b = p5bytes[k];

		for (int8_t i = 0; i < 8; i++)
		{
			g_LED[k * 8 + i].enable = owned[k * 8 + i] ? (b & 0x01) : 0;
			b >>= 1;
		}
	}

	uint8_t pulse_speed = p5bytes[4];

	if (pulse_speed > 7)
	    pulse_speed = 7;

	if (pulse_speed == 0)
	    pulse_speed = 1;

	g_dt = pulse_speed * 128;
}


static void update_profile(int8_t k, uint8_t * p8bytes)
{
	if (k >= NUMBER_OF_BANKS)
		return;

	for (int8_t i = 0; i < 8; i++)
	{
		g_LED[k * 8 + i].mode = owned[k * 8 + i] ? p8bytes[i] : 0;
	}
}


/* Original LED-Wiz profile waveforms, evaluated one channel per timer tick. */
static uint8_t profile_duty(uint8_t i, uint16_t t)
{
    if (stopped || !g_LED[i].enable) return 0;
    uint8_t mode = g_LED[i].mode;
    uint16_t x = t >> 8;
    if (mode <= MAX_PWM) return mode;
    switch (mode) {
        case 129: if (x & 128) x = 255 - x; return (MAX_PWM * x) >> 7;
        case 130: return (t & 0x8000) ? MAX_PWM : 0;
        case 131: return (MAX_PWM * (255 - x)) >> 8;
        case 132: return (MAX_PWM * x) >> 8;
        default: return 0;
    }
}

ISR(LED_TIMER_vect)
{
	#if defined(ENABLE_PROFILING)
	profile_start();
	#endif

	static int8_t counter = 0;
	static uint16_t t = 0;
	

	counter--;

    if (counter < 0) {
        counter = MAX_PWM - 1;
        t += g_dt;
    }
    /* Stagger policy work across 32 of the 49 PWM phases. This avoids doing
       all timeout and profile calculations inside one 200 us interrupt. */
    if (counter < 32) {
        uint8_t i = (uint8_t)counter;
        uint32_t bit = 1UL << i;
        uint8_t local = !!(local_mask & bit);
        uint8_t requested = (!stopped && g_LED[i].enable) || local || testticks[i];
        uint8_t value = profile_duty(i, t);
        if (local) value = MAX_PWM;
        if (testticks[i]) { value = testlevel[i]; testticks[i]--; }
        if (!requested) { elapsed[i] = 0; blocked[i] = 0; }
        else if (limits[i] && !blocked[i]) {
            if (elapsed[i] >= (uint16_t)limits[i] * 100U) blocked[i] = 1;
            else elapsed[i]++;
        }
        if (!owned[i] || blocked[i] || (quiet && (policy[i] & O_NOISY))) value = 0;
        if (value && !(policy[i] & O_PWM)) value = MAX_PWM;
        duty[i] = value;
        if (value) actual_mask |= bit; else actual_mask &= ~bit;
    }

	// set or clear all defined pins

	if(legacy_mapping){
	#define MAP(X, pin, inv) if(owned[X##pin##_index]) { if ((duty[X##pin##_index] > counter) == !!(policy[X##pin##_index]&O_POSITIVE)) { PORT##X |= (1 << pin); } else { PORT##X &= ~(1 << pin); } }
	LED_MAPPING_TABLE(MAP)
	#undef MAP
    }else{
        for(uint8_t i=0;i<OUT_COUNT;i++)if(owned[i]){
            volatile uint8_t *port=out_port[i];uint8_t bit=out_bit[i];
            if((duty[i]>counter)==!!(policy[i]&O_POSITIVE))*port|=bit;else *port&=(uint8_t)~bit;
        }
    }
}


static void led_ports_init(void)
{
    for(uint8_t i=0;i<OUT_COUNT;i++)if(owned[i]){
        gpio_t p;memcpy_P(&p,&gpio[active_cfg.output_pin[i]],sizeof p);
        if(policy[i]&O_POSITIVE)*p.port&=(uint8_t)~p.bit;else *p.port|=p.bit;
        *p.ddr|=p.bit;
    }
}

#endif
