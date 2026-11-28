#include "behaviour.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static behaviour_state_t s;
static pin_cfg_t p;
static void start(uint8_t mode,uint16_t ms){memset(&s,0,sizeof s);memset(&p,0,sizeof p);p.axis=mode;p.minimum=ms;behaviour_step(&s,&p,0,0,0,0);}
static uint8_t tick(uint8_t a,uint8_t b,uint16_t t){return behaviour_step(&s,&p,a,b,t,1);}
int main(void){
 start(B_NORMAL,0);assert(tick(1,0,1)==1&&tick(0,0,2)==0);
 start(B_TOGGLE,10);assert(tick(1,0,1)==1&&tick(1,0,2)==1&&tick(0,0,3)==1&&tick(1,0,4)==0);
 assert(!behaviour_step(&s,&p,1,0,5,0));assert(!tick(1,0,6));assert(!tick(0,0,7));assert(tick(1,0,8)==1);
 start(B_PULSE,50);assert(tick(1,0,65520)==1);assert(tick(0,0,0)==1);assert(tick(0,0,34)==0);assert(tick(1,0,35)==1);
 start(B_TURBO,20);assert(tick(1,0,10)==1&&tick(1,0,29)==1&&tick(1,0,30)==0&&tick(1,0,50)==1&&tick(0,0,51)==0);
 start(B_LONG,100);assert(!tick(1,0,10));assert(!tick(1,0,50));assert(tick(0,0,51)==1);assert(tick(0,0,80)==1);assert(!tick(0,0,81));assert(!tick(1,0,100));assert(tick(1,0,200)==2);assert(!tick(0,0,201));
 start(B_DOUBLE,100);assert(!tick(1,0,10)&&!tick(0,0,20)&&!tick(0,0,109));assert(tick(0,0,110)==1);assert(!tick(0,0,140));assert(!tick(1,0,150)&&!tick(0,0,160));assert(tick(1,0,200)==2);assert(tick(0,0,229)==2);assert(!tick(0,0,230));
 start(B_ENCODER,10);assert(!tick(0,0,1));assert(!tick(0,1,2));assert(!tick(1,1,3));assert(!tick(1,0,4));assert(tick(0,0,5)==1);assert(tick(0,0,14)==1);assert(!tick(0,0,15));assert(!tick(1,0,16));assert(!tick(1,1,17));assert(!tick(0,1,18));assert(tick(0,0,19)==2);assert(!tick(0,0,29));p.reverse=1;assert(!tick(0,1,30));assert(!tick(1,1,31));assert(!tick(1,0,32));assert(tick(0,0,33)==2);assert(!tick(0,0,43));assert(!tick(1,1,44));assert(!tick(0,0,45));
 config_t c;cfg_defaults(&c);c.mask=1;c.pins[0].mode=1;c.pins[0].device=2;c.pins[0].axis=B_ENCODER;c.pins[0].minimum=30;c.pins[0].normal=(action_t){4,1};c.pins[0].maximum=4;c.pins[0].center=80;c.pins[0].deadzone=1;c.pins[1].mode=1;c.pins[1].axis=B_PARTNER;c.pins[1].deadzone=0;assert(cfg_valid(&c));c.pins[1].deadzone=2;assert(!cfg_valid(&c));c.pins[1].deadzone=0;c.pins[0].center=81;assert(!cfg_valid(&c));c.pins[0].center=80;c.shift=1;assert(!cfg_valid(&c));c.shift=255;assert(cfg_valid(&c));
 puts("V1.55 behaviour: toggle, pulse/wrap, turbo, long/double, encoder direction, disconnect and pairing validation passed");
}
