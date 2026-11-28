#include "usb_name.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static usb_name_slot_t slot(const char *name,uint8_t seq){usb_name_slot_t s={.magic=USB_NAME_MAGIC,.sequence=seq};memcpy(s.text,name,strlen(name));s.crc=name_crc_step(name_crc(s.text),seq);return s;}
int main(void){usb_name_slot_t a=slot("lwclone_web",255),b=slot("Pinball controller",0),dst={0};assert(name_slot_valid(&a)&&name_slot_valid(&b)&&name_newer(b.sequence,a.sequence));assert(!name_newer(a.sequence,b.sequence));for(size_t i=1;i<sizeof b;i++){((uint8_t*)&dst)[i]=((const uint8_t*)&b)[i];assert(!name_slot_valid(&dst)&&name_slot_valid(&a));}dst.magic=USB_NAME_MAGIC;assert(name_slot_valid(&dst));for(size_t i=0;i<sizeof dst;i++){usb_name_slot_t bad=dst;((uint8_t*)&bad)[i]^=1;assert(!name_slot_valid(&bad));}uint8_t bad[USB_NAME_LEN]={0};assert(!name_valid(bad));bad[0]='a';bad[2]='b';assert(!name_valid(bad));memset(bad,'x',sizeof bad);assert(name_valid(bad));bad[20]=127;assert(!name_valid(bad));puts("USB name slot CRC, sequence rollover, interrupted publication and name validation passed");}
