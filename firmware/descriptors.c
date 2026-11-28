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

/*
             LUFA Library
     Copyright (C) Dean Camera, 2012.

  dean [at] fourwalledcubicle [dot] com
           www.lufa-lib.org
*/

/*
  Copyright 2012  Dean Camera (dean [at] fourwalledcubicle [dot] com)

  Permission to use, copy, modify, distribute, and sell this
  software and its documentation for any purpose is hereby granted
  without fee, provided that the above copyright notice appear in
  all copies and that both that the copyright notice and this
  permission notice and warranty disclaimer appear in supporting
  documentation, and that the name of the author not be used in
  advertising or publicity pertaining to distribution of the
  software without specific, written prior permission.

  The author disclaim all warranties with regard to this
  software, including all implied warranties of merchantability
  and fitness.  In no event shall the author be liable for any
  special, indirect or consequential damages or any damages
  whatsoever resulting from loss of use, data or profits, whether
  in an action of contract, negligence or other tortious action,
  arising out of or in connection with the use or performance of
  this software.
*/

#include "descriptors.h"
#include <stddef.h>
#include <string.h>
#include "panel.h"
#include "usb_name.h"

#define USB_STRING_TABLE(_map_) \
	_map_(ManufacturerString_id,  "LWCLONE_WEB") \
	_map_(ProductString_id,       "lwclone_web")


typedef enum {
	LanguageString_id = 0,
	#define MAP(x, y) x,
	USB_STRING_TABLE(MAP)
	#undef MAP
	SerialNumberString_id
} UsbStringsEnum;

static const USB_Descriptor_String_t PROGMEM LanguageString =
{
	.Header                 = {.Size = USB_STRING_LEN(1), .Type = DTYPE_String},
	.UnicodeString          = {LANGUAGE_ID_ENG}
};

#define MAP(name, str) \
static const USB_Descriptor_String_t PROGMEM name##__str_ = \
{ \
	.Header                 = {.Size = USB_STRING_LEN(sizeof(str) - 1), .Type = DTYPE_String}, \
	.UnicodeString          = L##str \
};
USB_STRING_TABLE(MAP)
#undef MAP


/** HID class report descriptor. This is a special descriptor constructed with values from the
 *  USBIF HID class specification to describe the reports and capabilities of the HID device. This
 *  descriptor is parsed by the host and its contents used to determine what data (and in what encoding)
 *  the device will send, and what it may be sent back from the host. Refer to the HID specification for
 *  more details on HID report descriptors.
 */

static const USB_Descriptor_HIDReport_Datatype_t PROGMEM MiscReport[] = {
  0x06,0x00,0xff,0x09,0x01,0xa1,0x01,0x15,0x00,0x26,0xff,0x00,
  0x75,0x08,0x95,0x0c,0x09,0x01,0xb1,0x02,
  0xc0
};

#if defined(ENABLE_PANEL_DEVICE)

#if !defined(USE_KEYBOARD)
#define USE_KEYBOARD 0
#endif

#if !defined(USE_CONSUMER)
#define USE_CONSUMER 0
#endif

#if !defined(NUM_JOYSTICKS)
#define NUM_JOYSTICKS 0
#endif

#if !defined(USE_ACCELGYRO)
#define USE_ACCELGYRO 0
#endif

#if !defined(ENABLE_MMA8451_NUDGE)
#define ENABLE_MMA8451_NUDGE 0
#endif

#if !defined(USE_MOUSE)
#define USE_MOUSE 0
#endif

enum HID_KeyModifierCodes
{
	KEY_LeftControl      = 0xE0,
	KEY_LeftShift,
	KEY_LeftAlt,
	KEY_LeftGUI,
	KEY_RightControl,
	KEY_RightShift,
	KEY_RightAlt,
	KEY_RightGUI
};

enum HID_ConsumerCodes
{
	CKEY_Mute       = 0xE2,
	CKEY_VolumeUp   = 0xE9,
	CKEY_VolumeDown = 0xEA,
};


#define JOY(ID) 0x05,1,0x09,5,0xa1,1,0x85,ID,0x09,0x30,0x09,0x31,0x09,0x32,0x09,0x33,0x09,0x34,0x09,0x35,0x16,0x01,0x80,0x26,0xff,0x7f,0x75,16,0x95,6,0x81,2,0x05,9,0x19,1,0x29,80,0x15,0,0x25,1,0x75,1,0x95,80,0x81,2,0x05,1,0x09,0x39,0x15,0,0x25,7,0x75,8,0x95,1,0x81,0x42,0xc0
static const uint8_t PROGMEM keyboard_desc[]={ 0x05,1,0x09,6,0xa1,1,0x85,1,0x05,7,0x19,0xe0,0x29,0xe7,0x15,0,0x25,1,0x75,1,0x95,8,0x81,2,0x19,0,0x2a,0xdd,0x00,0x26,0xdd,0x00,0x75,8,0x95,6,0x81,0,0xc0 };
static const uint8_t PROGMEM consumer_desc[]={ 0x05,0x0c,0x09,1,0xa1,1,0x85,2,0x15,0,0x27,0xff,0xff,0x00,0x00,0x19,0,0x2a,0xff,0xff,0x75,16,0x95,1,0x81,0,0xc0 };
static const uint8_t PROGMEM joy_desc[][sizeof((uint8_t[]){JOY(3)})]={{JOY(3)}};
static const uint8_t PROGMEM empty_desc[]={0x06,0x00,0xff,0x09,0x02,0xa1,1,0x75,8,0x95,1,0x09,1,0x81,3,0xc0};
#define FULL_PANEL_LENGTH (sizeof keyboard_desc+sizeof consumer_desc+sizeof joy_desc)
static uint8_t panel_mask=17;
static uint16_t panel_size(void){if(!panel_mask)return sizeof empty_desc;uint16_t n=panel_mask&16?sizeof keyboard_desc+sizeof consumer_desc:0;for(uint8_t i=0;i<1;i++)if(panel_mask&(1<<i))n+=sizeof joy_desc[0];return n;}
static uint8_t led_enabled=1;
void SetLedEnabled(uint8_t enabled){led_enabled=!!enabled;}
void SetPanelMask(uint8_t mask){panel_mask=mask&17;}
static uint8_t panel_byte(uint16_t pos){if(!panel_mask)return pgm_read_byte(empty_desc+pos);if(panel_mask&16){if(pos<sizeof keyboard_desc)return pgm_read_byte(keyboard_desc+pos);pos-=sizeof keyboard_desc;if(pos<sizeof consumer_desc)return pgm_read_byte(consumer_desc+pos);pos-=sizeof consumer_desc;}for(uint8_t i=0;i<1;i++)if(panel_mask&(1<<i)){if(pos<sizeof joy_desc[0])return pgm_read_byte(joy_desc[i]+pos);pos-=sizeof joy_desc[0];}return 0;}
#undef JOY
#endif

#if defined(ENABLE_LED_DEVICE)

#define LED_REPORT_SIZE 8

static const USB_Descriptor_HIDReport_Datatype_t PROGMEM LEDReport[] =
{
	HID_RI_USAGE_PAGE(16, 0xFF00), /* Vendor Page 0 */
	HID_RI_USAGE(8, 0x01), /* Vendor Usage 1 */
	HID_RI_COLLECTION(8, 0x01), /* Vendor Usage 1 */
		HID_RI_LOGICAL_MINIMUM(8, 0x00),
		HID_RI_LOGICAL_MAXIMUM(8, 0xFF),
		HID_RI_REPORT_SIZE(8, 0x08),
		HID_RI_REPORT_COUNT(8, 64),
		HID_RI_USAGE(8, 0x02), /* Vendor Usage 2 */
		HID_RI_INPUT(8, HID_IOF_DATA | HID_IOF_VARIABLE | HID_IOF_ABSOLUTE),
		HID_RI_REPORT_COUNT(8, LED_REPORT_SIZE),
		HID_RI_USAGE(8, 0x03), /* Vendor Usage 3 */
		HID_RI_OUTPUT(8, HID_IOF_DATA | HID_IOF_VARIABLE | HID_IOF_ABSOLUTE | HID_IOF_NON_VOLATILE),
	HID_RI_END_COLLECTION(0),
};

#endif

/** Device descriptor structure. This descriptor describes the overall
 *  device characteristics, including the supported USB version, control endpoint size and the
 *  number of device configurations. The descriptor is read out by the USB host when the enumeration
 *  process begins.
 */
 
static USB_Descriptor_Device_t DeviceDescriptor =
{
	.Header                 = {.Size = sizeof(USB_Descriptor_Device_t), .Type = DTYPE_Device},
	.USBSpecification       = XYZ_TO_BCD(1,1,0),
	.Class                  = USB_CSCP_NoDeviceClass,
	.SubClass               = USB_CSCP_NoDeviceSubclass,
	.Protocol               = USB_CSCP_NoDeviceProtocol,
	.Endpoint0Size          = FIXED_CONTROL_ENDPOINT_SIZE,
	.VendorID               = USB_VENDOR_ID,
	.ProductID              = USB_PRODUCT_ID,
	.ReleaseNumber          = 0,
	.ManufacturerStrIndex   = ManufacturerString_id,
	.ProductStrIndex        = ProductString_id,
	.SerialNumStrIndex      = SerialNumberString_id,
	.NumberOfConfigurations = FIXED_NUM_CONFIGURATIONS
};

/* Stable identity: LUFA factory signature, or a deliberately provisioned
 * fallback. No user configuration or firmware revision is part of the serial. */
static struct {
 USB_Descriptor_Header_t Header;
 uint16_t UnicodeString[20];
} SerialNumberString = { .Header = {.Size=USB_STRING_LEN(20),.Type=DTYPE_String} };
static uint8_t identity_kind;
static uint8_t product_name[USB_NAME_LEN];
void SetProductName(const uint8_t *name){memcpy(product_name,name,USB_NAME_LEN);}
void ProductNameRead(uint8_t offset,uint8_t *out){for(uint8_t i=0;i<8;i++)out[i]=offset+i<USB_NAME_LEN?product_name[offset+i]:0;}

static uint8_t hex_digit(uint8_t v){return v<10?'0'+v:'A'+v-10;}
uint8_t InitBoardIdentity(const uint8_t *fallback){
 uint8_t i, nonzero=0, nonff=0;
 USB_Device_GetSerialString(SerialNumberString.UnicodeString);
 for(i=0;i<20;i++){nonzero|=SerialNumberString.UnicodeString[i]!='0';nonff|=SerialNumberString.UnicodeString[i]!='F';}
 identity_kind=(nonzero&&nonff)?1:0;
 if(!identity_kind&&fallback){
  const char prefix[]="FALL";
  for(i=0;i<4;i++)SerialNumberString.UnicodeString[i]=prefix[i];
  for(i=0;i<7;i++){SerialNumberString.UnicodeString[4+2*i]=hex_digit(fallback[i]>>4);SerialNumberString.UnicodeString[5+2*i]=hex_digit(fallback[i]&15);}
  SerialNumberString.UnicodeString[18]='0';SerialNumberString.UnicodeString[19]='0';identity_kind=2;
 }
 DeviceDescriptor.SerialNumStrIndex=identity_kind?SerialNumberString_id:0;
 return identity_kind;
}
uint8_t BoardIdentityKind(void){return identity_kind;}
void BoardIdentityRead(uint8_t offset,uint8_t *out){
 for(uint8_t i=0;i<8;i++)out[i]=(identity_kind&&offset+i<20)?(uint8_t)SerialNumberString.UnicodeString[offset+i]:0;
}
void SetProductID(uint16_t id){
 DeviceDescriptor.ProductID=id;
 DeviceDescriptor.ReleaseNumber=NUMBER_TO_BCD(((uint16_t)(LWCLONEU2_VERSION&31)<<8)|panel_mask|(led_enabled?32:0));
}

/** Configuration descriptor structure. This descriptor, located in FLASH memory, describes the usage
 *  of the device in one of its supported configurations, including information about any device interfaces
 *  and endpoints. The descriptor is read out by the USB host during the enumeration process when selecting
 *  a configuration so that the host may correctly communicate with the USB device.
 */

typedef enum {
	IFACENUMBER_MISC,
	#if defined(ENABLE_PANEL_DEVICE)
	IFACENUMBER_PANEL,
	#endif
	#if defined(ENABLE_LED_DEVICE) 
	IFACENUMBER_LED,
	#endif
	NUM_TOTAL_INTERFACES,
} iface_numbers;
 
/* The streamed configuration uses three equal-sized interface blocks. */
#define USB_INTERFACE_BLOCK_SIZE (sizeof(USB_Descriptor_Interface_t)+sizeof(USB_HID_Descriptor_HID_t)+sizeof(USB_Descriptor_Endpoint_t))
typedef char lwc_layout_check[(offsetof(USB_Descriptor_Configuration_t,HID_PanelInterface)==sizeof(USB_Descriptor_Configuration_Header_t)+USB_INTERFACE_BLOCK_SIZE &&
    offsetof(USB_Descriptor_Configuration_t,HID_LEDInterface)==sizeof(USB_Descriptor_Configuration_Header_t)+2*USB_INTERFACE_BLOCK_SIZE &&
    sizeof(USB_Descriptor_Configuration_t)==sizeof(USB_Descriptor_Configuration_Header_t)+3*USB_INTERFACE_BLOCK_SIZE)?1:-1];

static const USB_Descriptor_Configuration_t PROGMEM ConfigurationDescriptor =
{
	.Config =
	{
		.Header                 = {.Size = sizeof(USB_Descriptor_Configuration_Header_t), .Type = DTYPE_Configuration},
		.TotalConfigurationSize = sizeof(USB_Descriptor_Configuration_t),
		.TotalInterfaces        = NUM_TOTAL_INTERFACES,
		.ConfigurationNumber    = 1,
		.ConfigurationStrIndex  = NO_DESCRIPTOR,
		.ConfigAttributes       = (USB_CONFIG_ATTR_RESERVED | USB_CONFIG_ATTR_SELFPOWERED),
		.MaxPowerConsumption    = USB_CONFIG_POWER_MA(100)
	},

	.HID_MiscInterface =
	{
		.Header                 = {.Size = sizeof(USB_Descriptor_Interface_t), .Type = DTYPE_Interface},
		.InterfaceNumber        = IFACENUMBER_MISC,
		.AlternateSetting       = 0x00,
		.TotalEndpoints         = 1,
		.Class                  = HID_CSCP_HIDClass,
		.SubClass               = HID_CSCP_NonBootSubclass,
		.Protocol               = HID_CSCP_NonBootProtocol,
		.InterfaceStrIndex      = NO_DESCRIPTOR
	},

	.HID_MiscHID =
	{
		.Header                 = {.Size = sizeof(USB_HID_Descriptor_HID_t), .Type = HID_DTYPE_HID},
		.HIDSpec                = XYZ_TO_BCD(1,1,1),
		.CountryCode            = 0x00,
		.TotalReportDescriptors = 1,
		.HIDReportType          = HID_DTYPE_Report,
		.HIDReportLength        = sizeof(MiscReport)
	},

	.HID_MiscReportINEndpoint =
	{
		.Header                 = {.Size = sizeof(USB_Descriptor_Endpoint_t), .Type = DTYPE_Endpoint},
		.EndpointAddress        = MISC_EPADDR,
		.Attributes             = (EP_TYPE_INTERRUPT | ENDPOINT_ATTR_NO_SYNC | ENDPOINT_USAGE_DATA),
		.EndpointSize           = MISC_EPSIZE,
		.PollingIntervalMS      = MISC_INTERVAL_MS
	},

	#if defined(ENABLE_PANEL_DEVICE)
	.HID_PanelInterface =
	{
		.Header                 = {.Size = sizeof(USB_Descriptor_Interface_t), .Type = DTYPE_Interface},
		.InterfaceNumber        = IFACENUMBER_PANEL,
		.AlternateSetting       = 0x00,
		.TotalEndpoints         = 1,
		.Class                  = HID_CSCP_HIDClass,
		.SubClass               = HID_CSCP_NonBootSubclass,
		.Protocol               = HID_CSCP_NonBootProtocol,
		.InterfaceStrIndex      = NO_DESCRIPTOR
	},

	.HID_PanelHID =
	{
		.Header                 = {.Size = sizeof(USB_HID_Descriptor_HID_t), .Type = HID_DTYPE_HID},
		.HIDSpec                = XYZ_TO_BCD(1,1,1),
		.CountryCode            = 0x00,
		.TotalReportDescriptors = 1,
		.HIDReportType          = HID_DTYPE_Report,
		.HIDReportLength        = FULL_PANEL_LENGTH
	},

	.HID_PanelReportINEndpoint =
	{
		.Header                 = {.Size = sizeof(USB_Descriptor_Endpoint_t), .Type = DTYPE_Endpoint},
		.EndpointAddress        = PANEL_EPADDR,
		.Attributes             = (EP_TYPE_INTERRUPT | ENDPOINT_ATTR_NO_SYNC | ENDPOINT_USAGE_DATA),
		.EndpointSize           = PANEL_EPSIZE,
		.PollingIntervalMS      = PANEL_INTERVAL_MS
	},
	#endif

	#if defined(ENABLE_LED_DEVICE)
	.HID_LEDInterface =
	{
		.Header                 = {.Size = sizeof(USB_Descriptor_Interface_t), .Type = DTYPE_Interface},
		.InterfaceNumber        = IFACENUMBER_LED,
		.AlternateSetting       = 0x00,
		.TotalEndpoints         = 1,
		.Class                  = HID_CSCP_HIDClass,
		.SubClass               = HID_CSCP_NonBootSubclass,
		.Protocol               = HID_CSCP_NonBootProtocol,
		.InterfaceStrIndex      = NO_DESCRIPTOR
	},

	.HID_LEDHID =
	{
		.Header                 = {.Size = sizeof(USB_HID_Descriptor_HID_t), .Type = HID_DTYPE_HID},
		.HIDSpec                = XYZ_TO_BCD(1,1,1),
		.CountryCode            = 0x00,
		.TotalReportDescriptors = 1,
		.HIDReportType          = HID_DTYPE_Report,
		.HIDReportLength        = sizeof(LEDReport)
	},

	.HID_LEDReportINEndpoint =
	{
		.Header                 = {.Size = sizeof(USB_Descriptor_Endpoint_t), .Type = DTYPE_Endpoint},
		.EndpointAddress        = LED_EPADDR,
		.Attributes             = (EP_TYPE_INTERRUPT | ENDPOINT_ATTR_NO_SYNC | ENDPOINT_USAGE_DATA),
		.EndpointSize           = LED_EPSIZE,
		.PollingIntervalMS      = LED_INTERVAL_MS
	},
	#endif
};

/** This function is called by the library when in device mode, and must be overridden (see library "USB Descriptors"
 *  documentation) by the application code so that the address and size of a requested descriptor can be given
 *  to the USB library. When the device receives a Get Descriptor request on the control endpoint, this function
 *  is called so that the descriptor details can be passed back and the appropriate descriptor sent back to the
 *  USB host.
 */
 
uint16_t CALLBACK_USB_GetDescriptor(
	const uint16_t wValue,
	const uint8_t wIndex,
	const void** const DescriptorAddress,
	uint8_t *const DescriptorMemorySpace)
{
	const uint8_t  DescriptorType   = (wValue >> 8);
	const uint8_t  DescriptorNumber = (wValue & 0xFF);

	uint8_t memspace;
	uint8_t * const pmemspace = (DescriptorMemorySpace != NULL) ? DescriptorMemorySpace : &memspace;

	*pmemspace = MEMSPACE_FLASH;

	const void* Address = NULL;
	uint16_t    Size    = NO_DESCRIPTOR;

	switch (DescriptorType)
	{
		case DTYPE_Device:
			*pmemspace = MEMSPACE_RAM;
			Address = &DeviceDescriptor;
			Size    = sizeof(USB_Descriptor_Device_t);
			break;

		case DTYPE_Configuration:
			Address = &ConfigurationDescriptor;
			Size    = sizeof(USB_Descriptor_Configuration_t);
			break;

		case DTYPE_String:
			switch (DescriptorNumber)
			{
				case LanguageString_id:
					Address = &LanguageString;
					Size    = pgm_read_byte(&LanguageString.Header.Size);
					break;

				case SerialNumberString_id:
					*DescriptorMemorySpace = MEMSPACE_RAM;
					Address = &SerialNumberString;
					Size = SerialNumberString.Header.Size;
					break;

				#define MAP(name, str) \
				case name: \
					Address = &name##__str_; \
					Size    = pgm_read_byte(&name##__str_.Header.Size); \
					break;
				USB_STRING_TABLE(MAP)
				#undef MAP
			}
			break;

		case DTYPE_HID:
			if (wIndex == lwc_misc_interface(led_enabled))
			{
				Address = &ConfigurationDescriptor.HID_MiscHID;
				Size    = sizeof(USB_HID_Descriptor_HID_t);
				break;
			}
			#if defined(ENABLE_LED_DEVICE)
			if (led_enabled && wIndex == LWC_LED_INTERFACE)
			{
				Address = &ConfigurationDescriptor.HID_LEDHID;
				Size    = sizeof(USB_HID_Descriptor_HID_t);
				break;
			}
			#endif
			#if defined(ENABLE_PANEL_DEVICE)
			if (wIndex == LWC_PANEL_INTERFACE) 
			{
				Address = &ConfigurationDescriptor.HID_PanelHID;
				Size    = sizeof(USB_HID_Descriptor_HID_t);
				break;
			}
			#endif
			break;

		case DTYPE_Report:
			if (wIndex == lwc_misc_interface(led_enabled))
			{
				Address = &MiscReport;
				Size    = sizeof(MiscReport);
				break;
			}
			#if defined(ENABLE_LED_DEVICE)
			if (led_enabled && wIndex == LWC_LED_INTERFACE)
			{
				Address = &LEDReport;
				Size    = sizeof(LEDReport);
				break;
			}
			#endif
			#if defined(ENABLE_PANEL_DEVICE)
			if (wIndex == LWC_PANEL_INTERFACE) 
			{
				Address = &empty_desc;
				Size    = FULL_PANEL_LENGTH;
				break;
			}
			#endif
		break;
	}

	*DescriptorAddress = Address;

	return Size;
}


/* Stream selected collections straight from flash, no large SRAM descriptor buffer. */
bool PanelDescriptorRequest(void){
    if(USB_ControlRequest.bRequest!=REQ_GetDescriptor)return false;
    uint8_t type=USB_ControlRequest.wValue>>8,iface=USB_ControlRequest.wIndex;
    uint8_t config=type==DTYPE_Configuration&&USB_ControlRequest.bmRequestType==0x80;
    uint8_t hid=type==DTYPE_HID&&iface==LWC_PANEL_INTERFACE&&USB_ControlRequest.bmRequestType==0x81;
    uint8_t report=type==DTYPE_Report&&iface==LWC_PANEL_INTERFACE&&USB_ControlRequest.bmRequestType==0x81;
    uint8_t product=type==DTYPE_String&&(USB_ControlRequest.wValue&255)==ProductString_id&&USB_ControlRequest.bmRequestType==0x80;
    if(!config&&!hid&&!report&&!product)return false;
    uint16_t config_len=led_enabled?sizeof ConfigurationDescriptor:offsetof(USB_Descriptor_Configuration_t,HID_LEDInterface);
    uint16_t ps=panel_size(),len=config?config_len:hid?sizeof(USB_HID_Descriptor_HID_t):ps;
    if(product){uint8_t n=0;while(n<USB_NAME_LEN&&product_name[n])n++;len=2+2*n;}
    uint8_t product_len=(uint8_t)len;
    uint16_t patch=(config?(uint16_t)offsetof(USB_Descriptor_Configuration_t,HID_PanelHID):0)+offsetof(USB_HID_Descriptor_HID_t,HIDReportLength);
    const uint8_t *base=config?(const uint8_t*)&ConfigurationDescriptor:(const uint8_t*)&ConfigurationDescriptor.HID_PanelHID;
    if(len>USB_ControlRequest.wLength)len=USB_ControlRequest.wLength;
    Endpoint_ClearSETUP();uint16_t pos=0;uint8_t lastfull=0;
    do{
        if(USB_DeviceState==DEVICE_STATE_Unattached||USB_DeviceState==DEVICE_STATE_Suspended||Endpoint_IsSETUPReceived())return true;
        if(Endpoint_IsOUTReceived())break;
        if(!Endpoint_IsINReady())continue;
        uint8_t n=0;
        while(pos<len&&n<FIXED_CONTROL_ENDPOINT_SIZE){
            uint16_t src=pos;
            uint8_t v;
            if(product){v=pos==0?product_len:pos==1?DTYPE_String:(pos&1)?0:product_name[(pos-2)/2];}
            else if(config && pos>=sizeof(USB_Descriptor_Configuration_Header_t)){
                /* The template's three interface blocks are each 25 bytes.
                   Reorder entire blocks, not just bInterfaceNumber. */
                const uint8_t header=sizeof(USB_Descriptor_Configuration_Header_t);
                const uint8_t block=USB_INTERFACE_BLOCK_SIZE;
                uint8_t number=(pos-header)/block;
                uint8_t offset=(pos-header)%block;
                src=header+lwc_descriptor_block(number,led_enabled)*block+offset;
                if(offset==offsetof(USB_Descriptor_Interface_t,InterfaceNumber))v=number;
                else if(src==patch)v=(uint8_t)ps;
                else if(src==patch+1)v=(uint8_t)(ps>>8);
                else v=pgm_read_byte(base+src);
            }else{
                v=report?panel_byte(pos):pos==patch?(uint8_t)ps:pos==patch+1?(uint8_t)(ps>>8):pgm_read_byte(base+pos);
                if(config){if(pos==2)v=(uint8_t)config_len;else if(pos==3)v=(uint8_t)(config_len>>8);else if(pos==4)v=led_enabled?3:2;}
            }
            Endpoint_Write_8(v);pos++;n++;
        }
        lastfull=n==FIXED_CONTROL_ENDPOINT_SIZE;Endpoint_ClearIN();
    }while(pos<len||(lastfull&&len<USB_ControlRequest.wLength));
    while(!Endpoint_IsOUTReceived()){if(USB_DeviceState==DEVICE_STATE_Unattached||USB_DeviceState==DEVICE_STATE_Suspended||Endpoint_IsSETUPReceived())return true;}
    Endpoint_ClearOUT();return true;
}
