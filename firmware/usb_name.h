#ifndef LWC_USB_NAME_H
#define LWC_USB_NAME_H
#include <stdint.h>
#define USB_NAME_LEN 21
#define USB_NAME_MAGIC 0xA9
#define USB_NAME_DEFAULT "lwclone_web"
typedef struct __attribute__((packed)) {uint8_t magic,sequence;uint8_t text[USB_NAME_LEN];uint16_t crc;} usb_name_slot_t;
static inline uint16_t name_crc_step(uint16_t c,uint8_t b){c^=(uint16_t)b<<8;for(uint8_t i=0;i<8;i++)c=c&0x8000?(c<<1)^0x1021:c<<1;return c;}
static inline uint16_t name_crc(const uint8_t *text){uint16_t c=0xffff;for(uint8_t i=0;i<USB_NAME_LEN;i++)c=name_crc_step(c,text[i]);return c;}
static inline uint8_t name_valid(const uint8_t *text){uint8_t ended=0;if(!text[0])return 0;for(uint8_t i=0;i<USB_NAME_LEN;i++){uint8_t b=text[i];if(!b)ended=1;else if(ended||b<32||b>126)return 0;}return 1;}
static inline uint8_t name_slot_valid(const usb_name_slot_t *s){return s->magic==USB_NAME_MAGIC&&name_valid(s->text)&&s->crc==name_crc_step(name_crc(s->text),s->sequence);}
static inline uint8_t name_newer(uint8_t a,uint8_t b){return (int8_t)(a-b)>0;}
#endif
