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

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/wdt.h>
#include <avr/sleep.h>

#include <hwconfig.h>
#include "comm.h"
#include "led.h"
#include "panel.h"


#include "runtime.h"
#include "input_report.h"
#include "reset.h"
int main(void){
    clock_init();comm_init();runtime_init();led_init();
    set_sleep_mode(SLEEP_MODE_IDLE);sei();wdt_enable(WDTO_2S);
    uint8_t reply[CFG_FRAME],pending_reply=0,report[REPORT_WIRE_MAX];
    for(;;){
        wdt_reset();runtime_tick();
        if(pending_reply){msg_t *m=msg_prepare();if(m){m->nlen=CFG_FRAME;memcpy(m->data,reply,CFG_FRAME);msg_send();pending_reply=0;}}
        if(!pending_reply){msg_t *m=msg_recv();if(m){if(m->nlen==2&&m->data[0]==REPORT_ACK)runtime_report_ack(m->data[1]);else if(m->nlen==8&&runtime_outputs_allowed())led_update(m->data);else if(m->nlen==CFG_FRAME&&m->data[0]==CFG_MAGIC){if(m->data[2]==C_LINK){runtime_heartbeat(m->data,reply);pending_reply=1;}else if(m->data[2]!=C_HEARTBEAT){runtime_request(m->data,reply);pending_reply=1;}}msg_release();}}
        if(!pending_reply){msg_t *m=msg_prepare();if(m){uint8_t n=runtime_report(report);if(n){m->nlen=n;memcpy(m->data,report,n);msg_send();}}}
        sleep_ms(0);
    }
}
