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
#include "input_report.h"
#include "clock.h"
#include "reset.h"
#include "usb_name.h"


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
    usb_name_slot_t names[2];
} g_eeprom_table EEMEM;


/* Name is independent from the Mega configuration and permanent identity.
 * Write the inactive EEPROM slot, publish magic only after CRC verification. */
static uint8_t name_active=2,name_sequence,name_received;
static const uint8_t PROGMEM default_name[USB_NAME_LEN]=USB_NAME_DEFAULT;
static uint8_t name_target(void){return name_active==0?1:0;}
static void name_init(void){
    usb_name_slot_t s;
    for(uint8_t i=0;i<2;i++){eeprom_read_block(&s,&g_eeprom_table.names[i],sizeof s);if(name_slot_valid(&s)&&(name_active==2||name_newer(s.sequence,name_sequence))){name_active=i;name_sequence=s.sequence;}}
    if(name_active==2)memcpy_P(s.text,default_name,USB_NAME_LEN);else eeprom_read_block(s.text,g_eeprom_table.names[name_active].text,USB_NAME_LEN);
    SetProductName(s.text);
}
static void name_read(uint8_t off,uint8_t *out){for(uint8_t i=0;i<8;i++)out[i]=off+i>=USB_NAME_LEN?0:name_active==2?pgm_read_byte(default_name+off+i):eeprom_read_byte(&g_eeprom_table.names[name_active].text[off+i]);}
static uint8_t name_write(uint16_t off,const uint8_t *data){
    usb_name_slot_t *s=&g_eeprom_table.names[name_target()];
    if(off==0){name_received=0;eeprom_update_byte(&s->magic,0);}
    if(off!=name_received||off>=USB_NAME_LEN)return S_STATE;
    eeprom_update_block(data,s->text+off,7);name_received+=7;return S_OK;
}
static uint8_t name_commit(uint16_t crc){
    if(name_received!=USB_NAME_LEN)return S_STATE;
    name_received=0;uint8_t target=name_target();usb_name_slot_t *dst=&g_eeprom_table.names[target],s;
    eeprom_read_block(&s,dst,sizeof s);if(!name_valid(s.text)||name_crc(s.text)!=crc)return S_CRC;
    s.sequence=name_sequence+1;s.crc=name_crc_step(crc,s.sequence);
    eeprom_update_byte(&dst->sequence,s.sequence);eeprom_update_byte((uint8_t *)dst+sizeof(s)-2,(uint8_t)s.crc);eeprom_update_byte((uint8_t *)dst+sizeof(s)-1,s.crc>>8);
    eeprom_update_byte(&dst->magic,USB_NAME_MAGIC);eeprom_read_block(&s,dst,sizeof s);
    if(!name_slot_valid(&s))return S_STATE;
    name_active=target;name_sequence=s.sequence;return S_OK;
}
static void hardware_init(void);
static void main_task(void);
static void configure_device(void);
static uint8_t cfg_reply[CFG_FRAME],saved_id,enumerated_id;
static uint8_t saved_mask,enumerated_mask;
static uint8_t waiting_seq,waiting_cmd,waiting;
static uint8_t panel_pending[REPORT_WIRE_MAX], panel_length, ack_pending, ack_tag, last_tag, have_last_tag;
static uint16_t identify_started;
static uint8_t identifying;
static uint8_t peer_ok,peer_flags,heartbeat_seq,neutral_index=1;
static uint16_t peer_at,peer_generation;
static volatile uint8_t usb_reset_pending=1;
static uint8_t peer_alive(void){return peer_ok&&(uint16_t)(clock_ms()-peer_at)<=LINK_TIMEOUT;}
static uint8_t peer_matches(void){return peer_alive()&&(peer_flags&12)==12&&!(peer_flags&1)&&saved_mask==enumerated_mask&&saved_id==enumerated_id;}
static void clear_panel(void){panel_length=0;neutral_index=1;ack_pending=have_last_tag=0;}
static void sync_usb_cache(uint8_t mask,uint8_t id){
    /* Mega is authoritative. Each byte is independently repaired on every
       handshake; mismatch cannot enable outputs even if power fails here. */
    if(saved_id!=id){uint8_t *a=g_eeprom_table.configdata+OFFSET_OF(lwc_config_t,ledwiz_id);eeprom_update_byte(a,id-1);saved_id=(eeprom_read_byte(a)&15)+1;}
    if(saved_mask!=mask){uint8_t *a=g_eeprom_table.configdata+OFFSET_OF(lwc_config_t,reserved);eeprom_update_byte(a,0x40|mask);saved_mask=eeprom_read_byte(a)&63;}
}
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

    wdt_enable(WDTO_2S);
	for (;;)
	{
        wdt_reset();
		USB_USBTask();
		main_task();
		sleep_ms(0);
	}
}


static void hardware_init(void)
{
	uint8_t const mcusr = reset_cause; // save status register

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
        cfg.reserved[0]=0x40|49;

		eeprom_write_block((void*)&cfg, g_eeprom_table.configdata, sizeof(cfg));
	}

	// set USB product ID
	uint16_t const product_id = (USB_PRODUCT_ID & ~0x000F) | (cfg.ledwiz_id & 0x0F);
	saved_id=enumerated_id=(cfg.ledwiz_id&15)+1;
    saved_mask=enumerated_mask=((cfg.reserved[0]&0x40)?cfg.reserved[0]&63:(cfg.reserved[0]&0x80)?(cfg.reserved[0]&31)|LED_ENABLED:49)&49;
    SetPanelMask(enumerated_mask);
    SetLedEnabled(enumerated_mask&LED_ENABLED);
    SetProductID((enumerated_mask&LED_ENABLED)?product_id:0x0147);
    uint8_t fallback[7];
    eeprom_read_block(fallback,g_eeprom_table.fallback,7);
    InitBoardIdentity(eeprom_read_byte(&g_eeprom_table.fallback_marker)==0xA7?fallback:NULL);
    name_init();identify_off();DDRD|=_BV(PD4);
}


static void main_task(void){
    static uint16_t heartbeat=(uint16_t)-LINK_INTERVAL;
    uint16_t now=clock_ms();
    uint8_t configured=USB_DeviceState==DEVICE_STATE_Configured;
    uint8_t reset;ATOMIC_BLOCK(ATOMIC_RESTORESTATE){reset=usb_reset_pending;usb_reset_pending=0;}
    if(reset){peer_ok=0;waiting=0;name_received=0;clear_panel();identify_off();}
    if(peer_ok&&!peer_alive()){peer_ok=0;clear_panel();}
    if(reset||(uint16_t)(now-heartbeat)>=LINK_INTERVAL){
        msg_t *h=msg_prepare();if(h){memset(h->data,0,CFG_FRAME);h->data[0]=CFG_MAGIC;h->data[1]=++heartbeat_seq;h->data[2]=C_LINK;h->data[3]=LWC_PROTOCOL;h->data[4]=enumerated_mask;h->data[5]=enumerated_id;h->data[6]=configured&&!reset;h->data[7]=0xA5;h->data[8]=LWC_RELEASE;h->nlen=CFG_FRAME;msg_send();heartbeat=now;}else if(reset)usb_reset_pending=1;
    }
    if(identifying){uint16_t elapsed=(uint16_t)(now-identify_started);if(elapsed>=2000)identify_off();else if((elapsed/150)&1)PORTD|=_BV(PD4);else PORTD&=~_BV(PD4);}
    msg_t *m=msg_recv();
    if(m){
        if(m->nlen==CFG_FRAME&&m->data[0]==CFG_MAGIC){
            if(m->data[2]==C_LINK&&m->data[1]==heartbeat_seq){
                uint8_t was=peer_matches();uint16_t old_generation=peer_generation;
                if(m->data[3]==LWC_PROTOCOL&&!(m->data[4]&~49)&&m->data[5]>=1&&m->data[5]<=16&&m->data[10]==LWC_RELEASE&&m->data[11]==0x5A){
                    peer_at=now;peer_ok=1;peer_flags=m->data[8];peer_generation=m->data[6]|(uint16_t)m->data[7]<<8;
                    sync_usb_cache(m->data[4],m->data[5]);
                    if((!peer_matches()&&was)||peer_generation!=old_generation)clear_panel();
                }else{peer_ok=0;clear_panel();}
            }else if(waiting&&m->data[1]==waiting_seq&&m->data[2]==waiting_cmd){memcpy(cfg_reply,m->data,CFG_FRAME);waiting=0;}
        }else if(configured&&peer_matches()&&!neutral_index){
            uint8_t tag=m->data[0],id=tag&15;
            if(report_enabled(enumerated_mask,id)&&m->nlen==report_size(id)){
                if(have_last_tag&&tag==last_tag){ack_pending=1;ack_tag=tag;}
                else if(!panel_length){panel_length=m->nlen;memcpy(panel_pending,m->data,panel_length);}
            }
        }
        msg_release();
    }
    if(ack_pending){msg_t *ack=msg_prepare();if(ack){ack->nlen=2;ack->data[0]=REPORT_ACK;ack->data[1]=ack_tag;msg_send();ack_pending=0;}}
    if(!configured)return;
    Endpoint_SelectEndpoint(PANEL_EPADDR);
    uint8_t usb_report[REPORT_USB_MAX];
    if(neutral_index&&Endpoint_IsINReady()){
        uint8_t id=neutral_index;
        if(report_enabled(enumerated_mask,id)){uint8_t n=report_size(id);if(id==3)n=REPORT_USB_MAX;memset(usb_report,0,n);usb_report[0]=id;if(id>=3)usb_report[23]=8;Endpoint_Write_Stream_LE(usb_report,n,NULL);Endpoint_ClearIN();}
        neutral_index=id==3?0:id+1;
    }else if(panel_length&&Endpoint_IsINReady()&&peer_matches()){
        uint8_t n=report_expand(usb_report,panel_pending);Endpoint_Write_Stream_LE(usb_report,n,NULL);Endpoint_ClearIN();last_tag=ack_tag=panel_pending[0];have_last_tag=ack_pending=1;panel_length=0;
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
    usb_reset_pending=1;
    /* Do not enqueue from a USB event that may run in interrupt context.
       The Mega link watchdog drops output requests when heartbeats cease. */
}

void EVENT_USB_Device_Suspend(void){usb_reset_pending=1;}
void EVENT_USB_Device_WakeUp(void){usb_reset_pending=1;}
void EVENT_USB_Device_Reset(void){usb_reset_pending=1;}

// Event handler for the library USB Configuration Changed event.

void EVENT_USB_Device_ConfigurationChanged(void)
{
	usb_reset_pending=1;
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
        else if(q[2]==C_ID_GET){cfg_reply[3]=peer_alive()?S_OK:S_STATE;cfg_reply[4]=saved_id;cfg_reply[5]=enumerated_id;}
        else if(q[2]==C_ID_SET||q[2]==C_MASK_SET||q[2]==C_HEARTBEAT||q[2]==C_LINK){cfg_reply[3]=S_INVALID;}
        else if(q[2]==C_USB_STATE){cfg_reply[3]=S_OK;cfg_reply[4]=enumerated_mask;cfg_reply[5]=saved_mask;cfg_reply[6]=LWC_PROTOCOL;cfg_reply[7]=1;cfg_reply[8]=BoardIdentityKind();cfg_reply[9]=((peer_alive()&&(peer_flags&8))?1:0)|(peer_matches()?2:0);cfg_reply[10]=peer_generation;cfg_reply[11]=peer_generation>>8;}
        else if(q[2]==C_DIAG&&q[3]==1&&!q[4]){cfg_reply[3]=S_OK;cfg_reply[4]=LWC_RELEASE;cfg_reply[5]=reset_cause;cfg_reply[6]=uart_errors;cfg_reply[7]=uart_drops;cfg_reply[8]=peer_flags;cfg_reply[9]=peer_alive();cfg_reply[10]=enumerated_id;cfg_reply[11]=saved_id;}
        else if(q[2]==C_IDENTITY){ /* identity, three read-only chunks */
            if(q[4]||(q[3]!=0&&q[3]!=8&&q[3]!=16))cfg_reply[3]=S_RANGE;
            else{cfg_reply[3]=S_OK;BoardIdentityRead(q[3],cfg_reply+4);}
        }else if(q[2]==C_PROVISION){ /* one-time fallback provisioning, only if no valid factory ID */
            if(BoardIdentityKind()||eeprom_read_byte(&g_eeprom_table.fallback_marker)==0xA7)cfg_reply[3]=S_STATE;
            else{eeprom_update_block(q+5,g_eeprom_table.fallback,7);cfg_reply[3]=S_OK;for(uint8_t i=0;i<7;i++)if(eeprom_read_byte(&g_eeprom_table.fallback[i])!=q[5+i])cfg_reply[3]=S_STATE;if(cfg_reply[3]==S_OK){eeprom_update_byte(&g_eeprom_table.fallback_marker,0xA7);if(eeprom_read_byte(&g_eeprom_table.fallback_marker)!=0xA7)cfg_reply[3]=S_STATE;}}
        }else if(q[2]==C_NAME_READ){uint8_t off=q[3];if(q[4]||(off!=0&&off!=8&&off!=16&&off!=24&&off!=32&&off!=40))cfg_reply[3]=S_RANGE;else{if(off>=24)ProductNameRead(off-24,cfg_reply+4);else name_read(off,cfg_reply+4);cfg_reply[3]=S_OK;}}
        else if(q[2]==C_NAME_WRITE){cfg_reply[3]=name_write(q[3]|(uint16_t)q[4]<<8,q+5);}
        else if(q[2]==C_NAME_COMMIT){cfg_reply[3]=name_commit(q[3]|(uint16_t)q[4]<<8);}
        else if(q[2]==C_IDENTIFY){identify_started=clock_ms();identifying=1;cfg_reply[3]=S_OK;}
        else if(!peer_alive()&&q[2]!=C_STOP){cfg_reply[3]=S_STATE;}
        else{
            msg_t *m=msg_prepare();if(m){memcpy(m->data,q,CFG_FRAME);m->nlen=CFG_FRAME;msg_send();waiting_seq=q[1];waiting_cmd=q[2];waiting=1;cfg_reply[3]=0xff;}
        }
        Endpoint_ClearIN();return;
    }
    if(lwc_led_output_report(led_on,iface,USB_ControlRequest.wValue,USB_ControlRequest.wLength)){
        uint8_t p[8];Endpoint_ClearSETUP();if(Endpoint_Read_Control_Stream_LE(p,8)!=ENDPOINT_RWCSTREAM_NoError)return;
        if(p[0]==LWCCONFIG_CMD_SETID&&p[2]==255&&p[3]==255&&p[4]==255&&p[5]==255&&p[6]==255&&p[7]==(uint8_t)~p[1]){
            /* V1.2 ID changes require an atomic configurator transaction. */
        }else if(peer_matches()&&!usb_reset_pending){msg_t *m=msg_prepare();if(m){m->nlen=8;memcpy(m->data,p,8);msg_send();}else comm_drop();}
        Endpoint_ClearIN();
    }
}

