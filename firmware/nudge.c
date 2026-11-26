#include "nudge.h"
#include <string.h>
static const uint8_t addresses[]={0x1c,0x1d,0x18,0x19,0x53,0x1d};
static const uint8_t id_regs[]={0x0d,0x0d,0x0f,0x0f,0x00,0x00};
uint8_t nudge_detect(uint8_t address,uint8_t id){
 if(address==0x1c||address==0x1d){if(id==0x1a)return SENSOR_MMA8451;if(id==0x2a)return SENSOR_MMA8452;if(id==0x3a)return SENSOR_MMA8453;}
 if((address==0x18||address==0x19)&&id==0x33)return SENSOR_LIS3DH;
 if((address==0x53||address==0x1d)&&id==0xe5)return SENSOR_ADXL345;
 return 0;
}
uint8_t nudge_setup(uint8_t type,uint8_t a,uint8_t rate,nudge_write_t wr){
 if(rate>3)return 0;
 if(type>=SENSOR_MMA8451&&type<=SENSOR_MMA8453)
  return wr(a,0x2a,0)&&wr(a,0x0e,0)&&wr(a,0x2a,(uint8_t)(((4-rate)<<3)|1)); /* +/-2g, 50..400 Hz */
 if(type==SENSOR_LIS3DH)return wr(a,0x20,0)&&wr(a,0x23,0x88)&&wr(a,0x20,(uint8_t)(((4+rate)<<4)|7)); /* HR, BDU */
 if(type==SENSOR_ADXL345)return wr(a,0x2d,0)&&wr(a,0x31,8)&&wr(a,0x2c,9+rate)&&wr(a,0x2d,8); /* full resolution, +/-2g */
 return 0;
}
void nudge_decode(uint8_t type,const uint8_t b[6],int16_t xy[2]){
 for(uint8_t i=0;i<2;i++){
  int16_t v=(int16_t)(type<=SENSOR_MMA8453?((uint16_t)b[2*i]<<8|b[2*i+1]):((uint16_t)b[2*i+1]<<8|b[2*i]));
  if(type<=SENSOR_MMA8453)xy[i]=(int32_t)v*1000/16384; /* left aligned for all three resolutions */
  else if(type==SENSOR_LIS3DH)xy[i]=v/16;
  else {if(v>512)v=512;if(v< -512)v=-512;xy[i]=(int32_t)v*39/10;}
 }
}
void nudge_reset(nudge_state_t *s,uint8_t enabled){memset(s,0,sizeof *s);s->status=enabled?NUDGE_SEARCH:NUDGE_DISABLED;}
uint8_t nudge_calibrate(nudge_state_t *s){if(s->status!=NUDGE_READY||!s->seen||s->cal_state==CAL_RUNNING)return 0;s->cal_state=CAL_RUNNING;s->cal_count=0;memset(s->cal_sum,0,sizeof s->cal_sum);return 1;}
static int16_t clamp(int32_t n,int16_t lo,int16_t hi){return n<lo?lo:n>hi?hi:(int16_t)n;}
void nudge_sample(nudge_state_t *s,const nudge_cfg_t *cfg,const int16_t xy[2]){
 for(uint8_t i=0;i<2;i++)s->raw[i]=xy[i];
 if(s->cal_state==CAL_RUNNING){
  for(uint8_t i=0;i<2;i++){if(!s->cal_count)s->cal_min[i]=s->cal_max[i]=xy[i];if(xy[i]<s->cal_min[i])s->cal_min[i]=xy[i];if(xy[i]>s->cal_max[i])s->cal_max[i]=xy[i];s->cal_sum[i]+=xy[i];}
  if(++s->cal_count==32){s->cal_state=CAL_DONE;for(uint8_t i=0;i<2;i++){s->cal_offset[i]=s->cal_sum[i]/32;if((int32_t)s->cal_max[i]-s->cal_min[i]>50||s->cal_offset[i]<-2000||s->cal_offset[i]>2000)s->cal_state=CAL_MOVED;}}
 }
 int32_t v[2]={(int32_t)xy[0]-cfg->offset_x,(int32_t)xy[1]-cfg->offset_y};
 /* Slow bounded bias tracking only near the calibrated rest position. Never
    learn an impact as the new zero. Drift disabled by default. */
 uint8_t near_rest=v[0]>=-30&&v[0]<=30&&v[1]>=-30&&v[1]<=30;
 for(uint8_t i=0;i<2;i++){
  if(cfg->drift&&near_rest)s->drift[i]+=(v[i]*256-s->drift[i])/1024;
  v[i]-=s->drift[i]/256;
 }
 if(cfg->orientation&1){int32_t tmp=v[0];v[0]=v[1];v[1]=tmp;}
 for(uint8_t i=0;i<2;i++){
  if(cfg->orientation&(2<<i))v[i]=-v[i];
  int32_t target=v[i]*256;
  if(!s->seen||!cfg->smoothing)s->smooth[i]=target;else s->smooth[i]+=(target-s->smooth[i])/(1<<cfg->smoothing);
  int32_t f=s->smooth[i]/256;s->filtered[i]=clamp(f,-32767,32767);
  int32_t d=f>cfg->deadzone?f-cfg->deadzone:f<-(int32_t)cfg->deadzone?f+cfg->deadzone:0;
  s->axis[i]=clamp((d*(int32_t)cfg->gain/100)*1023/2000,-1023,1023);
 }
 s->seen=1;s->samples++;
}
static void failure(nudge_state_t *s,uint8_t status){if(s->errors!=255)s->errors++;s->status=status;s->seen=0;s->axis[0]=s->axis[1]=0;s->raw[0]=s->raw[1]=s->filtered[0]=s->filtered[1]=0;s->drift[0]=s->drift[1]=0;s->type=s->address=s->probe=s->matches=0;if(s->cal_state==CAL_RUNNING)s->cal_state=CAL_FAILED;}
void nudge_tick(nudge_state_t *s,const nudge_cfg_t *cfg,uint16_t now,nudge_read_t rd,nudge_write_t wr){
 if(s->status==NUDGE_DISABLED)return;
 if(s->status!=NUDGE_READY){
  if(s->status!=NUDGE_SEARCH){if((uint16_t)(now-s->last_poll)<500)return;s->status=NUDGE_SEARCH;s->probe=s->matches=s->type=s->address=0;}
  if((uint16_t)(now-s->last_poll)<20)return;
  s->last_poll=now;
  if(s->probe<sizeof addresses){uint8_t i=s->probe++,id=0;
   if(rd(addresses[i],id_regs[i],&id,1)){uint8_t t=nudge_detect(addresses[i],id);/* require correct probe register even at shared address */
    if((i<2&&t<=SENSOR_MMA8453)||(i>=2&&i<4&&t==SENSOR_LIS3DH)||(i>=4&&t==SENSOR_ADXL345))if(t&&(!cfg->sensor||cfg->sensor==t)){s->matches++;s->type=t;s->address=addresses[i];}}
   return;
  }
  if(s->matches!=1){failure(s,s->matches?NUDGE_AMBIGUOUS:NUDGE_MISSING);return;}
  if(!nudge_setup(s->type,s->address,cfg->rate,wr)){failure(s,NUDGE_BUS_ERROR);return;}
  s->status=NUDGE_READY;s->last_fresh=now;return;
 }
 static const uint8_t intervals[]={20,10,5,2};
 if((uint16_t)(now-s->last_poll)<intervals[cfg->rate])return;
 s->last_poll=now;
 uint8_t status=0,b[6],t=s->type;
 uint8_t reg=t<=SENSOR_MMA8453?0x00:t==SENSOR_LIS3DH?0x27:0x30;
 if(!rd(s->address,reg,&status,1)){failure(s,NUDGE_BUS_ERROR);return;}
 if(!(status&(t==SENSOR_ADXL345?0x80:8))){if((uint16_t)(now-s->last_fresh)>100)failure(s,NUDGE_BUS_ERROR);return;}
 reg=t<=SENSOR_MMA8453?1:t==SENSOR_LIS3DH?0xa8:0x32;
 if(!rd(s->address,reg,b,6)){failure(s,NUDGE_BUS_ERROR);return;}
 int16_t xy[2];nudge_decode(t,b,xy);nudge_sample(s,cfg,xy);s->last_fresh=now;
}
