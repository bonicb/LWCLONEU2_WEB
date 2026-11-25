#ifndef LWC_INPUT_REPORT_H
#define LWC_INPUT_REPORT_H
#include <stdint.h>
#include <string.h>
#define REPORT_WIRE_MAX 15
#define REPORT_USB_MAX 18
#define REPORT_ACK 0xD3
#define REPORT_QUEUE 16
/* Six signed 11-bit axes packed into nine bytes; retain the original
 * 15-byte UART payload ceiling. Buttons occupy bytes 10..13, hat byte 14. */
static inline void axis_put(uint8_t *r,uint8_t a,int16_t value){uint16_t v=(uint16_t)value&2047;uint8_t bit=a*11;for(uint8_t i=0;i<11;i++,bit++){uint8_t mask=1<<(bit&7);if(v&(1U<<i))r[1+(bit>>3)]|=mask;else r[1+(bit>>3)]&=~mask;}}
static inline int16_t axis_get(const uint8_t *r,uint8_t a){uint16_t v=0;uint8_t bit=a*11;for(uint8_t i=0;i<11;i++,bit++)if(r[1+(bit>>3)]&(1<<(bit&7)))v|=1U<<i;return v&1024?(int16_t)(v-2048):v;}
static inline uint8_t report_size(uint8_t id){return id==1?8:id==2?3:15;}
static inline uint8_t report_enabled(uint8_t mask,uint8_t id){return id>=1&&id<=6&&(mask&(1<<(id<=2?4:id-3)));}
static inline uint8_t report_expand(uint8_t *dst,const uint8_t *src){uint8_t id=src[0]&15;if(id<=2){memcpy(dst,src,report_size(id));dst[0]=id;return report_size(id);}dst[0]=id;for(uint8_t a=0;a<6;a++){int16_t x=axis_get(src,a);if(x<-1023)x=-1023;int16_t y=x*32+x/32;dst[1+2*a]=(uint8_t)y;dst[2+2*a]=(uint16_t)y>>8;}memcpy(dst+13,src+10,5);return 18;}
#endif
