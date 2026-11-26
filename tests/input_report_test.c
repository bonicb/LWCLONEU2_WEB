#include "input_report.h"
#include "runtime.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 uint8_t src[REPORT_WIRE_MAX]={3},dst[REPORT_USB_MAX];
 for(uint8_t a=0;a<6;a++)axis_put(src,a,100+a);
 for(uint8_t a=0;a<6;a++){
  int16_t old=-32768;
  for(int16_t x=-1023;x<=1023;x++){
   axis_put(src,a,x);assert(axis_get(src,a)==x);
   for(uint8_t b=0;b<6;b++)if(b!=a)assert(axis_get(src,b)==100+b);
   assert(report_expand(dst,src)==24);
   int16_t y=(int16_t)((uint16_t)dst[1+a*2]|((uint16_t)dst[2+a*2]<<8));assert(y>old);old=y;
   if(x==-1023)assert(y==-32767);
   if(x==1023)assert(y==32767);
  }
  axis_put(src,a,100+a);
 }
 src[0]=0xf3;src[10]=0x55;src[19]=0xaa;src[20]=8;assert(report_expand(dst,src)==24&&dst[0]==3&&dst[13]==0x55&&dst[22]==0xaa&&dst[23]==8);
 for(uint8_t mask=0;mask<64;mask++)for(uint8_t id=1;id<=6;id++)assert(!!report_enabled(mask,id)==!!(id<=3&&(mask&(1<<(id<=2?4:id-3)))));
 pin_cfg_t p={.mode=3,.minimum=0,.center=512,.maximum=1023};for(uint16_t raw=0;raw<1024;raw++)assert(cfg_position(&p,raw)==raw);
 puts("Input wire: all 6 axes, all 2047 signed levels, full ADC plunger range, button/hat bytes and mask checks passed");
}
