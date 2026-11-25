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
#include <string.h>
#include <avr/io.h>
#include <avr/sleep.h>
#include <avr/interrupt.h>
#include <avr/wdt.h>
#include <avr/power.h>
#include <avr/eeprom.h>
#include <util/atomic.h>
#include <util/delay.h>

#include <LUFA/Drivers/USB/USB.h>
#include "descriptors.h"

#include <hwconfig.h>
#include "comm.h"
#include "led.h"
#include "panel.h"
#include "runtime.h"
#include "clock.h"


#define LWCCONFIG_CMD_SETID 65
#define LWCCONFIG_CMD_DFU   66

#define LWC_CONFIG_IDENTIFIER 0xA62817B2   // some magic number(s)
#define RESETSTATE_BOOTLOADER 0x42B8217C

#define OFFSET_OF(_struct_, _member_) (((uint8_t*)&(((_struct_*)NULL)->_member_)) - (uint8_t*)NULL)


uint32_t g_resetstate __attribute__ ((section (".noinit")));

typedef struct {
	uint32_t id; 
	uint8_t ledwiz_id;
	uint8_t reserved[7];
} lwc_config_t;

static struct {
	uint8_t reserved[16];
	uint8_t configdata[sizeof(lwc_config_t)];
    uint8_t fallback[7];
    uint8_t fallback_marker;
} g_eeprom_table EEMEM;


static void hardware_init(void);
static void main_task(void);
static void configure_device(void);
static uint8_t cfg_reply[CFG_FRAME],saved_id,enumerated_id;
static uint8_t saved_mask,enumerated_mask;
static uint8_t waiting_seq,waiting_cmd,waiting;
static uint8_t panel_pending[12], panel_length;
static uint16_t identify_started;
static uint8_t identifying;
/* Mega R3 USB MCU RX indicator: PD4, active low; never touch Mega GPIO. */
static void identify_off(void){PORTD|=_BV(PD4);identifying=0;}



// Main program entry point. This routine configures the hardware required by the application, then
// enters a loop to run the application tasks in sequence.

int main(void)
{
	hardware_init();
	USB_Init();

	sei();

	DbgOut(DBGINFO, "enter main loop");

	do {
		USB_USBTask();
	} while (USB_DeviceState != DEVICE_STATE_Configured);

	for (;;)
	{
		USB_USBTask();
		if(USB_DeviceState==DEVICE_STATE_Configured)main_task();
		sleep_ms(0);
	}
}


static void hardware_init(void)
{
	uint8_t const mcusr = MCUSR; // save status register

	// Disable watchdog if enabled by bootloader/fuses
	MCUSR &= ~(1 << WDRF);
	wdt_disable();

	#if defined(BOOTLOADER_START_ADDR)
	// if that was a reset due to watchdog timeout that we issued, call the bootloader
	if ((mcusr & (1 << WDRF)) && 
	    (g_resetstate == RESETSTATE_BOOTLOADER))
	{
		g_resetstate = 0;
		void (*bootloader)(void) = (void*)(BOOTLOADER_START_ADDR);
		bootloader();
	}
	#endif

	// Disable clock division
	clock_prescale_set(clock_div_1);

	set_sleep_mode(SLEEP_MODE_IDLE);

	// initialize LED driver and UART and panel
	clock_init();
	comm_init();
	led_init();


	// config
	configure_device();
}


// load current configuration from eeprom and set USB product ID

static void configure_device(void)
{
	lwc_config_t cfg;
	eeprom_read_block((void*)&cfg, g_eeprom_table.configdata, sizeof(cfg));

	if (cfg.id != LWC_CONFIG_IDENTIFIER)
	{
		memset(&cfg, 0x00, sizeof(cfg));
		cfg.id = LWC_CONFIG_IDENTIFIER;
		cfg.ledwiz_id = USB_PRODUCT_ID & 0x0F;
        cfg.reserved[0]=0x40|63;

		eeprom_write_block((void*)&cfg, g_eeprom_table.configdata, sizeof(cfg));
	}

	// set USB product ID
	uint16_t const product_id = (USB_PRODUCT_ID & ~0x000F) | (cfg.ledwiz_id & 0x0F);
	saved_id=enumerated_id=(cfg.ledwiz_id&15)+1;
    saved_mask=enumerated_mask=(cfg.reserved[0]&0x40)?cfg.reserved[0]&63:(cfg.reserved[0]&0x80)?(cfg.reserved[0]&31)|LED_ENABLED:63;
    SetPanelMask(enumerated_mask);
    SetLedEnabled(enumerated_mask&LED_ENABLED);
    SetProductID((enumerated_mask&LED_ENABLED)?product_id:0x0147);
    uint8_t fallback[7];
    eeprom_read_block(fallback,g_eeprom_table.fallback,7);
    InitBoardIdentity(eeprom_read_byte(&g_eeprom_table.fallback_marker)==0xA7?fallback:NULL);
    identify_off();DDRD|=_BV(PD4);
}


static void main_task(void){
    static uint16_t heartbeat=(uint16_t)-100;
    uint16_t now=clock_ms();
    if(identifying){uint16_t elapsed=(uint16_t)(now-identify_started);if(elapsed>=2000)identify_off();else if((elapsed/150)&1)PORTD|=_BV(PD4);else PORTD&=~_BV(PD4);}
    if((uint16_t)(now-heartbeat)>=100){msg_t *h=msg_prepare();if(h){memset(h->data,0,CFG_FRAME);h->data[0]=CFG_MAGIC;h->data[2]=C_HEARTBEAT;h->nlen=CFG_FRAME;msg_send();heartbeat=now;}}
    msg_t *m=msg_recv();
    if(m){
        if(m->nlen==CFG_FRAME&&m->data[0]==CFG_MAGIC){
            if(waiting&&m->data[1]==waiting_seq&&m->data[2]==waiting_cmd){memcpy(cfg_reply,m->data,CFG_FRAME);waiting=0;}
        }else if(m->nlen==3||m->nlen==8||m->nlen==12){
            /* The Mega sends periodic full state, so dropping a congested report is recoverable. */
            if(!panel_length&&m->data[0]>=1&&m->data[0]<=6&&(enumerated_mask&(1<<(m->data[0]<=2?4:m->data[0]-3)))){panel_length=m->nlen;memcpy(panel_pending,m->data,panel_length);}
        }
        msg_release();
    }
    Endpoint_SelectEndpoint(PANEL_EPADDR);
    if(panel_length&&Endpoint_IsINReady()){
        Endpoint_Write_Stream_LE(panel_pending,panel_length,NULL);Endpoint_ClearIN();panel_length=0;
    }
}

// Event handler for the USB_Connect event. This indicates that the device is enumerating via the status LEDs and
// starts the library USB task to begin the enumeration and USB management process.
 
void EVENT_USB_Device_Connect(void)
{
}

// Event handler for the USB_Disconnect event. This indicates that the device is no longer connected to a host via
// the status LEDs and stops the USB management and joystick reporting tasks.
 
void EVENT_USB_Device_Disconnect(void)
{
    waiting=0;panel_length=0;identify_off();
    /* Do not enqueue from a USB event that may run in interrupt context.
       The Mega link watchdog drops output requests when heartbeats cease. */
}

// Event handler for the library USB Configuration Changed event.

void EVENT_USB_Device_ConfigurationChanged(void)
{
	// Setup HID Report Endpoint

	Endpoint_ConfigureEndpoint(MISC_EPADDR, EP_TYPE_INTERRUPT, MISC_EPSIZE, 1);
	#if defined(ENABLE_PANEL_DEVICE)
	Endpoint_ConfigureEndpoint(PANEL_EPADDR, EP_TYPE_INTERRUPT, PANEL_EPSIZE, 1);
	#endif
	#if defined(ENABLE_LED_DEVICE)
	if(enumerated_mask&LED_ENABLED)Endpoint_ConfigureEndpoint(LED_EPADDR, EP_TYPE_INTERRUPT, LED_EPSIZE, 1);
	#endif
}

// Event handler for the USB_ControlRequest event. This is used to catch and process control requests sent to
// the device from the USB host before passing along unhandled control requests to the library for processing
// internally.
 
void EVENT_USB_Device_ControlRequest(void){
    if(PanelDescriptorRequest())return;
    uint16_t iface=USB_ControlRequest.wIndex;
    uint8_t led_on=!!(enumerated_mask&LED_ENABLED);
    if((USB_ControlRequest.wValue&0xff)!=0)return;

    if(USB_ControlRequest.bRequest==HID_REQ_GetReport && USB_ControlRequest.bmRequestType==(REQDIR_DEVICETOHOST|REQTYPE_CLASS|REQREC_INTERFACE)){
        if(lwc_config_report(led_on,iface,USB_ControlRequest.wValue,USB_ControlRequest.wLength)){Endpoint_ClearSETUP();Endpoint_Write_Control_Stream_LE(cfg_reply,CFG_FRAME);Endpoint_ClearOUT();}
        else if(iface==LWC_LED_INTERFACE&&led_on){uint8_t zero=0;Endpoint_ClearSETUP();Endpoint_Write_Control_Stream_LE(&zero,1);Endpoint_ClearOUT();}
        return;
    }
    if(USB_ControlRequest.bRequest!=HID_REQ_SetReport||USB_ControlRequest.bmRequestType!=(REQDIR_HOSTTODEVICE|REQTYPE_CLASS|REQREC_INTERFACE))return;
    if(lwc_config_report(led_on,iface,USB_ControlRequest.wValue,USB_ControlRequest.wLength)){
        uint8_t q[CFG_FRAME];Endpoint_ClearSETUP();if(Endpoint_Read_Control_Stream_LE(q,CFG_FRAME)!=ENDPOINT_RWCSTREAM_NoError)return;
        memset(cfg_reply,0,CFG_FRAME);cfg_reply[0]=CFG_MAGIC;cfg_reply[1]=q[1];cfg_reply[2]=q[2];cfg_reply[3]=S_BUSY;waiting=0;
        if(q[0]!=CFG_MAGIC)cfg_reply[3]=S_INVALID;
        else if(q[2]==C_ID_GET||q[2]==C_ID_SET){
            cfg_reply[3]=S_OK;
            if(q[2]==C_ID_SET){if(q[3]<1||q[3]>16)cfg_reply[3]=S_RANGE;else{uint8_t *addr=&g_eeprom_table.configdata[0]+OFFSET_OF(lwc_config_t,ledwiz_id);eeprom_update_byte(addr,q[3]-1);saved_id=(eeprom_read_byte(addr)&15)+1;if(saved_id!=q[3])cfg_reply[3]=S_STATE;}}
            cfg_reply[4]=saved_id;cfg_reply[5]=enumerated_id;
        }else if(q[2]==C_USB_STATE){cfg_reply[3]=S_OK;cfg_reply[4]=enumerated_mask;cfg_reply[5]=saved_mask;cfg_reply[6]=2;cfg_reply[7]=1;cfg_reply[8]=BoardIdentityKind();}
        else if(q[2]==C_MASK_SET){if(q[3]>63)cfg_reply[3]=S_RANGE;else{uint8_t *addr=&g_eeprom_table.configdata[0]+OFFSET_OF(lwc_config_t,reserved);eeprom_update_byte(addr,0x40|q[3]);uint8_t stored=eeprom_read_byte(addr);saved_mask=stored&63;cfg_reply[3]=stored==(0x40|q[3])?S_OK:S_STATE;cfg_reply[4]=saved_mask;}}
        else if(q[2]==C_IDENTITY){ /* identity, three read-only chunks */
            if(q[4]||(q[3]!=0&&q[3]!=8&&q[3]!=16))cfg_reply[3]=S_RANGE;
            else{cfg_reply[3]=S_OK;BoardIdentityRead(q[3],cfg_reply+4);}
        }else if(q[2]==C_PROVISION){ /* one-time fallback provisioning, only if no valid factory ID */
            if(BoardIdentityKind()||eeprom_read_byte(&g_eeprom_table.fallback_marker)==0xA7)cfg_reply[3]=S_STATE;
            else{eeprom_update_block(q+5,g_eeprom_table.fallback,7);cfg_reply[3]=S_OK;for(uint8_t i=0;i<7;i++)if(eeprom_read_byte(&g_eeprom_table.fallback[i])!=q[5+i])cfg_reply[3]=S_STATE;if(cfg_reply[3]==S_OK){eeprom_update_byte(&g_eeprom_table.fallback_marker,0xA7);if(eeprom_read_byte(&g_eeprom_table.fallback_marker)!=0xA7)cfg_reply[3]=S_STATE;}}
        }else if(q[2]==C_IDENTIFY){identify_started=clock_ms();identifying=1;cfg_reply[3]=S_OK;}
        else{
            msg_t *m=msg_prepare();if(m){memcpy(m->data,q,CFG_FRAME);m->nlen=CFG_FRAME;msg_send();waiting_seq=q[1];waiting_cmd=q[2];waiting=1;cfg_reply[3]=0xff;}
        }
        Endpoint_ClearIN();return;
    }
    if(lwc_led_output_report(led_on,iface,USB_ControlRequest.wValue,USB_ControlRequest.wLength)){
        uint8_t p[8];Endpoint_ClearSETUP();if(Endpoint_Read_Control_Stream_LE(p,8)!=ENDPOINT_RWCSTREAM_NoError)return;
        if(p[0]==LWCCONFIG_CMD_SETID&&p[2]==255&&p[3]==255&&p[4]==255&&p[5]==255&&p[6]==255&&p[7]==(uint8_t)~p[1]){
            saved_id=(p[1]&15)+1;eeprom_update_byte(&g_eeprom_table.configdata[0]+OFFSET_OF(lwc_config_t,ledwiz_id),saved_id-1);
        }else{msg_t *m=msg_prepare();if(m){m->nlen=8;memcpy(m->data,p,8);msg_send();}}
        Endpoint_ClearIN();
    }
}

