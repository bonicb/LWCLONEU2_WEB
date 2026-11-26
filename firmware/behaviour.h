#ifndef LWC_BEHAVIOUR_H
#define LWC_BEHAVIOUR_H
#include "runtime.h"
/* One state machine per digital pin. Timers use unsigned wrap-safe elapsed ms.
 * Result 1 selects primary/shifted action, 2 selects secondary action. */
typedef struct {uint16_t at;uint8_t phase,flags;} behaviour_state_t;
static inline uint8_t behaviour_step(behaviour_state_t *s,const pin_cfg_t *p,uint8_t down,uint8_t other,uint16_t now,uint8_t online){
 if(p->axis==B_NORMAL)return down;
 if(!online){s->phase=(down&&p->axis!=B_ENCODER)?128:0;s->flags=down;return 0;}
 if(s->phase==128){s->flags=down;if(!down)s->phase=0;return 0;}
 uint8_t rise=down&&!(s->flags&1),fall=!down&&(s->flags&1);if(p->axis!=B_ENCODER)s->flags=down;
 uint16_t age=(uint16_t)(now-s->at),duration=p->minimum;
 switch(p->axis){
 case B_TOGGLE:if(rise)s->phase^=1;return s->phase;
 case B_PULSE:if(s->phase&&age>=duration)s->phase=0;if(rise&&!s->phase){s->phase=1;s->at=now;}return s->phase;
 case B_TURBO:if(!down){s->phase=0;return 0;}if(rise||!s->phase){s->phase=1;s->at=now;}else if(age>=duration){s->at=now;s->phase=s->phase==1?2:1;}return s->phase==1;
 case B_LONG:
  if(rise){s->phase=1;s->at=now;age=0;}
  if(s->phase==1){if(fall){s->phase=2;s->at=now;}else if(down&&age>=duration)s->phase=3;}
  if(s->phase==2){if((uint16_t)(now-s->at)>=30)s->phase=0;else return 1;}
  if(s->phase==3){if(!down)s->phase=0;else return 2;}return 0;
 case B_DOUBLE:
  if(s->phase==0&&rise){s->phase=1;s->at=now;return 0;}
  if(s->phase==1){if(age>=duration){s->phase=3;s->at=now;}else if(rise){s->phase=4;s->at=now;}}
  if(s->phase>=3){if((uint16_t)(now-s->at)>=30)s->phase=0;else return s->phase==3?1:2;}return 0;
 case B_ENCODER:{
  static const int8_t transitions[16]={0,1,-1,0,-1,0,0,1,1,0,0,-1,0,-1,1,0};
  uint8_t q=(down<<1)|other;
  /* Encoder flags: valid bit 7, previous AB bits 5–6, biased signed step count bits 0–4. */
  uint8_t prev=(s->flags>>5)&3;int8_t steps=(int8_t)(s->flags&31)-8;
  if(!(s->flags&128)){prev=q;steps=0;}
  if(q!=prev){int8_t step=transitions[(prev<<2)|q];if(!step)steps=0;else if((step>0&&steps<8)||(step<0&&steps> -8))steps+=step;}
  uint8_t result=0;
  if(s->phase){if(age<duration)result=s->phase;else s->phase=0;}
  else if(steps>=4||steps<=-4){uint8_t forward=steps>0;steps+=forward?-4:4;s->at=now;s->phase=(forward^p->reverse)?1:2;result=s->phase;}
  s->flags=128|(q<<5)|(uint8_t)(steps+8);return result;}
 default:return 0;
 }
}
#endif
