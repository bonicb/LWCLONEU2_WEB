#include "nudge.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint8_t type,addr,extra,fail,ready=1,wr_count;
static uint8_t writes[8][3];
static uint8_t sample[6];
static uint8_t rd(uint8_t a,uint8_t r,uint8_t *b,uint8_t n){
 if(a==0x18&&extra&&r==0x0f){*b=0x33;return 1;}
 if(a!=addr||fail)return 0;
 if(type<=3&&r==0x0d){*b=type*16+10;return 1;}
 if(type==4&&r==0x0f){*b=0x33;return 1;}
 if(type==5&&r==0&&n==1){*b=0xe5;return 1;}
 if(n==6){if(r!=(type<=3?1:type==4?0xa8:0x32))return 0;memcpy(b,sample,6);return 1;}
 if(r==(type<=3?0:type==4?0x27:0x30)){*b=ready?(type==5?0x80:8):0;return 1;}
 *b=0;return 1;
}
static uint8_t wr(uint8_t a,uint8_t r,uint8_t v){if(a!=addr||fail)return 0;assert(wr_count<8);writes[wr_count][0]=a;writes[wr_count][1]=r;writes[wr_count++][2]=v;return 1;}
static void step(nudge_state_t *s,const nudge_cfg_t *c,uint16_t lo,uint16_t hi){for(uint16_t n=lo;n<hi;n++)nudge_tick(s,c,n,rd,wr);}
static void data(void){memset(sample,0,6);if(type<=3){sample[0]=0x40;sample[2]=0xc0;}else if(type==4){sample[0]=0x80;sample[1]=0x3e;sample[2]=0x80;sample[3]=0xc1;}else{sample[0]=0;sample[1]=1;sample[2]=0;sample[3]=255;}}
int main(void){nudge_cfg_t c;nudge_defaults(&c);nudge_state_t s;
 for(type=1;type<=5;type++)for(uint8_t alternate=0;alternate<2;alternate++)for(uint8_t rate=0;rate<4;rate++){
  addr=type<=3?0x1c+alternate:type==4?0x18+alternate:alternate?0x1d:0x53;c.rate=rate;wr_count=0;data();nudge_reset(&s,1);step(&s,&c,0,220);
  assert(s.status==NUDGE_READY&&s.type==type&&s.address==addr&&s.seen&&s.samples>0);assert(s.raw[0]>=998&&s.raw[0]<=1000&&s.raw[1]<=-998&&s.raw[1]>=-1000);
  if(type<=3){assert(wr_count==3&&writes[2][2]==((4-rate)<<3|1));}else if(type==4){assert(wr_count==3&&writes[1][2]==0x88&&writes[2][2]==((4+rate)<<4|7));}else{assert(wr_count==4&&writes[1][2]==8&&writes[2][2]==9+rate);}
  assert(s.axis[0]>=510&&s.axis[0]<=512&&s.axis[1]<=-510&&s.axis[1]>=-512);
 }
 type=1;addr=0x1c;extra=1;wr_count=0;data();c.rate=1;nudge_reset(&s,1);step(&s,&c,0,220);assert(s.status==NUDGE_AMBIGUOUS&&!s.seen&&wr_count==0);c.sensor=1;nudge_reset(&s,1);step(&s,&c,0,220);assert(s.status==NUDGE_READY);extra=0;
 assert(nudge_calibrate(&s));step(&s,&c,220,600);assert(s.cal_state==CAL_DONE&&s.cal_offset[0]==1000&&s.cal_offset[1]==-1000);
 fail=1;step(&s,&c,600,650);assert(s.status==NUDGE_BUS_ERROR&&!s.seen&&!s.axis[0]&&!s.axis[1]);fail=0;wr_count=0;step(&s,&c,650,1400);assert(s.status==NUDGE_READY&&s.seen);
 ready=0;step(&s,&c,1400,1550);assert(s.status==NUDGE_BUS_ERROR);ready=1;
 nudge_reset(&s,0);wr_count=0;step(&s,&c,0,1000);assert(s.status==NUDGE_DISABLED&&wr_count==0);
 nudge_defaults(&c);c.sensor=4;nudge_reset(&s,1);step(&s,&c,0,220);assert(s.status==NUDGE_MISSING);
 nudge_defaults(&c);nudge_reset(&s,1);s.status=NUDGE_READY;int16_t xy[2]={200,-300};c.offset_x=100;c.offset_y=-100;c.orientation=3;c.deadzone=50;c.gain=200;nudge_sample(&s,&c,xy);assert(s.filtered[0]==200&&s.filtered[1]==100);assert(s.axis[0]==153&&s.axis[1]==51);
 c.smoothing=1;xy[1]=-100;nudge_sample(&s,&c,xy);assert(s.filtered[0]==100);assert(nudge_calibrate(&s));for(uint8_t i=0;i<32;i++){xy[0]=(i&1)?100:200;nudge_sample(&s,&c,xy);}assert(s.cal_state==CAL_MOVED);
 nudge_defaults(&c);c.drift=1;nudge_reset(&s,1);xy[0]=20;xy[1]=-20;for(int i=0;i<3000;i++)nudge_sample(&s,&c,xy);assert(s.filtered[0]<=5&&s.filtered[1]>=-5);int32_t drift=s.drift[0];xy[0]=1000;nudge_sample(&s,&c,xy);assert(s.drift[0]==drift&&s.axis[0]>490);
 puts("Nudge: five sensor types, both addresses, four rates, ambiguity, manual selection, missing/data-ready failure, recovery, calibration, orientation, gain, deadzone, smoothing and drift passed");
}
