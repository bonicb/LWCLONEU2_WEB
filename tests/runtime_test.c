#include "runtime.h"
#include "storage.h"
#include "input_report.h"
#include "led.h"
#include <hwconfig.h>
#include <avr/io.h>
#include <avr/eeprom.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#undef MOCK_PORT
#define MOCK_PORT(p) uint8_t DDR##p,PORT##p,PIN##p=255;
MOCK_PORT(A) MOCK_PORT(B) MOCK_PORT(C) MOCK_PORT(D) MOCK_PORT(E) MOCK_PORT(F) MOCK_PORT(G) MOCK_PORT(H) MOCK_PORT(J) MOCK_PORT(K) MOCK_PORT(L)
uint8_t TIMSK0,TWCR,TWSR,TWDR,TWBR,ADMUX,ADCSRA,reset_cause=8;
uint16_t ADC=512;
volatile uint8_t uart_errors=2,uart_drops=3;
static uint8_t ee[4096];
static uint16_t now;
uint16_t clock_ms(void){return now;}
void eeprom_read_block(void *dst,const void *src,size_t n){assert((uintptr_t)src+n<=sizeof ee);memcpy(dst,ee+(uintptr_t)src,n);}
uint8_t eeprom_read_byte(const uint8_t *src){assert((uintptr_t)src<sizeof ee);return ee[(uintptr_t)src];}
void eeprom_update_byte(uint8_t *dst,uint8_t v){assert((uintptr_t)dst<sizeof ee);ee[(uintptr_t)dst]=v;}
void mock_pwm_isr(void);
static void ms(uint16_t n){while(n--){now++;runtime_tick();if(TIMSK0&_BV(OCIE0A))for(int i=0;i<5;i++)mock_pwm_isr();}}
static uint8_t r[12];
static void link(uint8_t version,uint8_t mask,uint8_t id,uint8_t host){uint8_t q[12]={CFG_MAGIC,1,C_LINK,version,mask,id,host,0xA5,LWC_RELEASE};runtime_heartbeat(q,r);}
static uint8_t request(uint8_t cmd,uint16_t off,const uint8_t *payload,uint8_t n){uint8_t q[12]={CFG_MAGIC,2,cmd,(uint8_t)off,(uint8_t)(off>>8)};if(n)memcpy(q+5,payload,n);runtime_request(q,r);return r[3];}
static void old_v2(const config_t *c,uint16_t gen){uint16_t crc=cfg_crc(c,V3_CFG_SIZE);uint8_t *p=ee+2754;p[0]=0xc3;p[1]=0xa9;p[2]=gen;p[3]=gen>>8;p[4]=crc;p[5]=crc>>8;memcpy(p+6,c,V3_CFG_SIZE);}
static void save(const config_t *c,uint8_t id){assert(request(C_BEGIN,id,0,0)==S_OK);for(uint16_t i=0;i<CFG_SIZE;i+=7)assert(request(C_WRITE,i,(const uint8_t *)c+i,CFG_SIZE-i<7?CFG_SIZE-i:7)==S_OK);assert(request(C_COMMIT,cfg_crc(c,CFG_SIZE),0,0)==S_OK);assert(runtime_committing());for(int i=0;i<15;i++){link(LWC_PROTOCOL,49,4,1);ms(100);}assert(!runtime_committing());}
static void make_v4(const config_t *c){slot_t s={0};s.magic=SLOT_MAGIC;s.serial=8;s.schema=SLOT_SCHEMA;s.id=4;s.cfg=*c;s.crc=slot_crc(&s);memcpy(ee,&s,sizeof s);}
static void make_v3(const config_t *c,uint8_t idx){uint8_t *b=ee+(idx?V3_SLOT1_BASE:0);b[0]=0xc4;b[1]=0xb9;b[4]=8;b[5]=0;b[6]=3;b[7]=4;memcpy(b+8,c,V3_CFG_SIZE);uint16_t crc=cfg_crc(b+4,V3_CFG_SIZE+4);b[2]=crc;b[3]=crc>>8;ee[MIGRATION_MARKER]=V3_MIGRATION_DONE;}
static void drain(void){uint8_t report[REPORT_WIRE_MAX];for(uint8_t i=0;i<32;i++){uint8_t n=runtime_report(report);if(!n)return;runtime_report_ack(report[0]);}assert(0);}
static void native_on(void){uint8_t profile[8]={49,0,0,0,0,0,0,0},sba[8]={64,1,0,0,0,1,0,0};led_update(profile);led_update(sba);ms(30);}
int main(int argc,char **argv){
    memset(ee,255,sizeof ee);config_t c;cfg_defaults(&c);
    if(argc>1&&!strcmp(argv[1],"sharedstage")){
        make_v4(&c);runtime_init();link(LWC_PROTOCOL,49,4,1);ms(25);
        c.output_pin[0]=67;c.output_pin[31]=36;c.out[0].timeout=19;
        assert(request(C_BEGIN,4,0,0)==S_OK);
        for(uint16_t i=0;i<CFG_SIZE;i+=7)assert(request(C_WRITE,i,(const uint8_t *)&c+i,CFG_SIZE-i<7?CFG_SIZE-i:7)==S_OK);
        assert(active_cfg.output_pin[0]==36&&active_cfg.out[0].timeout==0);
        assert(request(C_COMMIT,cfg_crc(&c,CFG_SIZE),0,0)==S_OK&&runtime_committing());
        assert(request(C_BEGIN,7,0,0)==S_BUSY);
        assert(request(C_ROLLBACK,0,0,0)==S_BUSY);
        assert(request(C_WRITE,0,(uint8_t[]){0,0,0,0,0,0,0},7)==S_STATE);
        assert(request(C_READ,0,0,0)==S_OK&&!memcmp(r+4,&active_cfg,8));
        ms(501);assert(runtime_committing()&&!runtime_link_alive());
        link(LWC_PROTOCOL,49,4,1);assert(request(C_BEGIN,7,0,0)==S_BUSY);
        for(int i=0;i<15;i++){link(LWC_PROTOCOL,49,4,1);ms(100);}
        assert(!runtime_committing()&&!memcmp(&active_cfg,&c,CFG_SIZE));
        slot_t check;memcpy(&check,ee+SLOT1_BASE,sizeof check);assert(slot_valid(&check)&&!memcmp(&check.cfg,&c,CFG_SIZE));
        assert(request(C_BEGIN,4,0,0)==S_OK);
        assert(request(C_WRITE,0,(uint8_t[]){0,0,0,0,0,0,0},7)==S_OK);
        link(LWC_PROTOCOL,49,4,0);link(LWC_PROTOCOL,49,4,1);
        assert(request(C_COMMIT,cfg_crc(&c,CFG_SIZE),0,0)==S_STATE);
        assert(!memcmp(&active_cfg,&c,CFG_SIZE));
        puts("Shared staging: busy guards, link loss, readback and abandoned draft passed");return 0;
    }
    if(argc>1&&(!strcmp(argv[1],"v8a")||!strcmp(argv[1],"v8b"))){
        uint8_t old=argv[1][2]=='b';c.pins[0].mode=1;c.pins[0].device=2;c.pins[0].axis=B_TURBO;c.pins[0].minimum=125;c.pins[0].reverse=1;c.pins[0].normal=(action_t){4,80};c.out[0].timeout=17;
        slot_t legacy={.magic=SLOT_MAGIC,.serial=9,.schema=8,.id=4,.cfg=c};legacy.crc=slot_crc(&legacy);uint16_t base=old?V8_SLOT1_BASE:0;memcpy(ee+base,&legacy,V8_CFG_SIZE+8);ee[MIGRATION_MARKER]=MIGRATION_DONE;
        runtime_init();assert(active_cfg.pins[0].axis==B_TURBO&&active_cfg.pins[0].reverse&&active_cfg.pins[0].minimum==125);for(uint8_t i=0;i<32;i++)assert(active_cfg.output_pin[i]==36+i);
        link(LWC_PROTOCOL,49,4,1);ms(25);assert(request(C_INFO,0,0,0)==S_OK&&r[11]==8);c=active_cfg;c.output_pin[0]=67;c.output_pin[31]=36;save(&c,4);assert(!memcmp(ee+base,&legacy,V8_CFG_SIZE+8));slot_t check;memcpy(&check,ee+slot_base(old^1),sizeof check);assert(slot_valid(&check)&&check.schema==SLOT_SCHEMA&&check.cfg.output_pin[0]==67&&check.serial==10);
        puts("Protocol 8 migration from either slot preserves advanced digital settings and old EEPROM");return 0;
    }
    if(argc>1&&!strcmp(argv[1],"remap")){
        make_v4(&c);runtime_init();link(LWC_PROTOCOL,49,4,1);ms(25);native_on();assert(PORTA&1);
        c=active_cfg;for(uint8_t i=0;i<32;i++)c.output_pin[i]=67-i;
        save(&c,4);link(LWC_PROTOCOL,49,4,1);ms(25);
        for(uint8_t ch=0;ch<32;ch++){link(LWC_PROTOCOL,49,4,1);
            uint8_t sba[8]={64,0,0,0,0,1,0,0};led_update(sba);
            for(uint8_t bank=0;bank<4;bank++){uint8_t profile[8]={0};if(bank==ch/8)profile[ch%8]=49;led_update(profile);}
            sba[1+ch/8]=1u<<(ch%8);led_update(sba);ms(30);
            if(outputs_status()!=(1UL<<ch)){fprintf(stderr,"ch=%u status=%lx\n",ch,(unsigned long)outputs_status());}assert(outputs_status()==(1UL<<ch));
            uint8_t physical=31-ch;
#define CHECK(p,b,inv) assert(!!(PORT##p&_BV(b))==(physical==slot));slot++;
            uint8_t slot=0;LED_MAPPING_TABLE(CHECK)
#undef CHECK
            assert(request(C_INFO,0,0,0)==S_OK);
        }
        assert(request(C_STOP,0,0,0)==S_OK);
        c=active_cfg;c.out[0].flags|=O_INPUT;c.out[31].flags&=~O_POSITIVE;c.pins[67].mode=1;c.pins[67].device=2;c.pins[67].normal=(action_t){4,1};save(&c,4);link(LWC_PROTOCOL,49,4,1);ms(25);
        assert(PORTA&1);assert(!(DDRB&_BV(0))); /* D53 reclaimed */
        assert(request(C_ARM,1,0,0)==S_OK);uint8_t test[3]={49,100,0};assert(request(C_TEST,32,test,3)==S_OK);ms(30);assert(!(PORTA&1));assert(outputs_status()&(1UL<<31));
        assert(request(C_STOP,0,0,0)==S_OK);assert(PORTA&1);
        assert(request(C_ROLLBACK,0,0,0)==S_OK);for(int i=0;i<15;i++){link(LWC_PROTOCOL,49,4,1);ms(100);}assert(!runtime_committing()&&active_cfg.output_pin[0]==67&&!(active_cfg.out[0].flags&O_INPUT));
        puts("Remap: all 32 physical PWM slots, four banks, INFO, polarity, test, reclaimed input, rollback passed");return 0;
    }
    if(argc>1&&(!strcmp(argv[1],"v6a")||!strcmp(argv[1],"v6b"))){
        uint8_t old=argv[1][2]=='b';c.mask=49;c.pins[0].mode=1;c.pins[0].device=2;c.pins[0].axis=0;c.pins[0].reverse=1;c.pins[0].normal=(action_t){4,80};c.out[0].timeout=17;c.nudge.gain=150;
        slot_t legacy={.magic=SLOT_MAGIC,.serial=9,.schema=6,.id=4,.cfg=c};legacy.crc=slot_crc(&legacy);memcpy(ee+(old?V8_SLOT1_BASE:0),&legacy,V8_CFG_SIZE+8);ee[MIGRATION_MARKER]=MIGRATION_DONE;
        runtime_init();assert(active_cfg.pins[0].axis==B_NORMAL&&!active_cfg.pins[0].reverse&&active_cfg.pins[0].normal.value==80&&active_cfg.nudge.gain==150&&active_cfg.out[0].timeout==17);
        link(LWC_PROTOCOL,49,4,1);ms(25);assert(request(C_INFO,0,0,0)==S_OK&&r[11]==6);c=active_cfg;save(&c,4);assert(!memcmp(ee+(old?V8_SLOT1_BASE:0),&legacy,V8_CFG_SIZE+8));slot_t check;memcpy(&check,ee+slot_base(old^1),sizeof check);assert(slot_valid(&check)&&check.schema==SLOT_SCHEMA&&check.serial==10);puts("V1.4 migration from either slot, output config and nudge preserved");return 0;
    }
    if(argc>1&&!strcmp(argv[1],"ledcycle")){
        runtime_init();assert(active_cfg.mask==17&&!(TIMSK0&_BV(OCIE0A)));link(LWC_PROTOCOL,17,4,1);ms(25);
        c=active_cfg;c.mask=49;save(&c,4);link(LWC_PROTOCOL,49,4,1);ms(25);assert(runtime_outputs_allowed()&&(TIMSK0&_BV(OCIE0A)));
        for(unsigned pass=0;pass<3;pass++){assert(request(C_INFO,0,0,0)==S_OK&&r[4]==LWC_PROTOCOL);for(uint16_t off=0;off<CFG_SIZE;off+=8){if(!(off%80))link(LWC_PROTOCOL,49,4,1);ms(1);assert(request(C_READ,off,0,0)==S_OK);assert(!memcmp(r+4,(const uint8_t*)&active_cfg+off,CFG_SIZE-off<8?CFG_SIZE-off:8));}native_on();assert(outputs_status()&1);assert(request(C_STOP,0,0,0)==S_OK);}
        puts("LED-Wiz enable + complete configuration reads with simulated PWM interrupts passed");return 0;
    }
    if(argc>1&&!strcmp(argv[1],"behaviour")){
        c.mask=49;c.pins[0].mode=1;c.pins[0].device=2;c.pins[0].axis=B_TOGGLE;c.pins[0].minimum=10;c.pins[0].normal=(action_t){4,80};c.debounce_ms[0]=0;
        c.pins[1].mode=1;c.pins[1].device=2;c.pins[1].axis=B_ENCODER;c.pins[1].minimum=30;c.pins[1].normal=(action_t){4,1};c.pins[1].maximum=4;c.pins[1].center=2;c.pins[1].deadzone=2;c.debounce_ms[1]=0;
        c.pins[2].mode=1;c.pins[2].axis=B_PARTNER;c.pins[2].deadzone=1;c.debounce_ms[2]=0;
        assert(cfg_valid(&c));make_v4(&c);runtime_init();link(LWC_PROTOCOL,49,4,1);ms(25);drain();PINE&=~_BV(4);ms(1);uint8_t report[REPORT_WIRE_MAX];assert(runtime_report(report)==REPORT_WIRE_MAX&&(report[19]&128));runtime_report_ack(report[0]);PINE|=_BV(4);ms(1);assert(request(C_JOYSTICK,0,0,0)==S_OK);assert(request(C_JOYSTICK,2,0,0)==S_OK&&(r[7]&128));PINE&=~_BV(4);ms(1);assert(runtime_report(report)==REPORT_WIRE_MAX&&!(report[19]&128));runtime_report_ack(report[0]);PINE|=_BV(4);ms(1);
        PING&=~_BV(5);ms(1);PINE&=~_BV(5);ms(1);PING|=_BV(5);ms(1);PINE|=_BV(5);ms(1);assert(runtime_report(report)==REPORT_WIRE_MAX&&(report[10]&1));runtime_report_ack(report[0]);ms(30);assert(runtime_report(report)==REPORT_WIRE_MAX&&!(report[10]&1));runtime_report_ack(report[0]);puts("Advanced input actions reach real report builder with LED-Wiz enabled");return 0;
    }
    if(argc>1&&(!strcmp(argv[1],"v5a")||!strcmp(argv[1],"v5b"))){
        uint8_t old=argv[1][2]=='b';c.mask=1;c.pins[0].mode=1;c.pins[0].device=2;c.pins[0].normal=(action_t){4,80};c.tilt=1;c.tilt_x=0;c.tilt_y=1;
        slot_t slot={.magic=SLOT_MAGIC,.serial=8,.schema=5,.id=4,.cfg=c};slot.crc=slot_crc(&slot);memcpy(ee+(old?V8_SLOT1_BASE:0),&slot,V5_CFG_SIZE+8);ee[MIGRATION_MARKER]=MIGRATION_DONE;
        runtime_init();assert(active_cfg.pins[0].normal.value==80&&active_cfg.tilt&&active_cfg.nudge.gain==100&&active_cfg.nudge.rate==1);assert(!(DDRD&3));link(LWC_PROTOCOL,1,4,1);assert(request(C_INFO,0,0,0)==S_OK&&r[11]==5);assert(request(C_NUDGE,1,0,0)==S_OK);assert(request(C_NUDGE_CAL,0,0,0)==S_STATE);ms(25);c=active_cfg;save(&c,4);slot_t check;memcpy(&check,ee+slot_base(old^1),sizeof check);assert(slot_valid(&check)&&check.schema==SLOT_SCHEMA&&check.serial==9);assert(!memcmp(ee+(old?V8_SLOT1_BASE:0),&slot,V5_CFG_SIZE+8));puts("V1.3.1 migration from either slot retains button 80 and nudge with safe defaults");return 0;
    }
    if(argc>1&&(!strcmp(argv[1],"v4a")||!strcmp(argv[1],"v4b"))){
        uint8_t old=argv[1][2]=='b';c.mask=63;c.pins[0].mode=1;c.pins[0].device=2;c.pins[0].normal=(action_t){4,32};c.pins[1].mode=1;c.pins[1].device=5;c.pins[1].normal=(action_t){4,1};c.tilt=1;c.tilt_joy=3;c.out[0].timeout=17;
        slot_t slot={.magic=SLOT_MAGIC,.serial=8,.schema=4,.id=4,.cfg=c};slot.crc=slot_crc(&slot);assert(slot_valid(&slot));memcpy(ee+(old?V8_SLOT1_BASE:0),&slot,V5_CFG_SIZE+8);ee[MIGRATION_MARKER]=MIGRATION_DONE;
        runtime_init();assert(active_cfg.mask==49&&active_cfg.pins[0].normal.value==32&&active_cfg.pins[1].mode==0&&!active_cfg.tilt&&active_cfg.tilt_joy==1&&active_cfg.out[0].timeout==17);link(LWC_PROTOCOL,49,4,1);assert(request(C_INFO,0,0,0)==S_OK&&r[11]==4);ms(25);c=active_cfg;save(&c,4);slot_t check;memcpy(&check,ee+slot_base(old^1),sizeof check);assert(slot_valid(&check)&&check.schema==SLOT_SCHEMA&&check.serial==9);assert(!memcmp(ee+(old?V8_SLOT1_BASE:0),&slot,V5_CFG_SIZE+8));puts("V1.3 migration from either slot disables removed joystick mappings and preserves old slot");return 0;
    }
    if(argc>1&&!strcmp(argv[1],"button80")){
        c.mask=1;for(uint8_t i=0;i<PIN_COUNT;i++){c.pins[i].mode=1;c.pins[i].device=2;c.pins[i].normal=(action_t){4,i+1};c.debounce_ms[i]=0;}
        c.pins[0].normal.value=80;assert(cfg_valid(&c));make_v4(&c);runtime_init();link(LWC_PROTOCOL,1,4,1);ms(25);drain();PINE&=~_BV(4);ms(1);uint8_t report[REPORT_WIRE_MAX],expanded[REPORT_USB_MAX];assert(runtime_report(report)==REPORT_WIRE_MAX&&(report[19]&128));assert(report_expand(expanded,report)==24&&(expanded[22]&128));
        assert(request(C_JOYSTICK,0,0,0)==S_OK&&r[4]==3);PINE|=_BV(4);ms(1);assert(request(C_JOYSTICK,2,0,0)==S_OK&&(r[7]&128));assert(request(C_JOYSTICK,0,0,0)==S_OK);assert(request(C_JOYSTICK,2,0,0)==S_OK&&!(r[7]&128));puts("80-button report and coherent monitor snapshot passed");return 0;
    }
    if(argc>1&&(!strcmp(argv[1],"v3a")||!strcmp(argv[1],"v3b"))){
        uint8_t old=argv[1][2]=='b';c.out[0].timeout=17;make_v3(&c,old);runtime_init();assert(active_cfg.out[0].timeout==17&&active_cfg.debounce_ms[0]==0x44&&active_cfg.smoothing[0]==0);assert(request(C_INFO,0,0,0)!=S_OK);link(LWC_PROTOCOL,49,4,1);assert(request(C_INFO,0,0,0)==S_OK&&r[11]==3);ms(25);c=active_cfg;save(&c,4);slot_t check;memcpy(&check,ee+slot_base(old^1),sizeof check);assert(slot_valid(&check)&&check.serial==9);assert(ee[old?V3_SLOT1_BASE:0]==0xc4);puts("V1.2 storage migration preserves selected old slot");return 0;
    }
    if(argc>1&&!strcmp(argv[1],"input")){
        c.mask=1;c.pins[0].mode=1;c.pins[0].device=2;c.pins[0].normal=(action_t){4,1};c.debounce_ms[0]=0x10;
        c.pins[20].mode=3;c.pins[20].device=2;c.pins[20].axis=0;c.smoothing[0]=1;make_v4(&c);runtime_init();link(LWC_PROTOCOL,1,4,1);ms(1);assert(ADCSRA&_BV(ADSC));ADC=0;ADCSRA&=~_BV(ADSC);ms(1);drain();
        PINE&=~_BV(4);ms(1);uint8_t report[REPORT_WIRE_MAX],first[REPORT_WIRE_MAX];assert(runtime_report(report)==REPORT_WIRE_MAX&&(report[0]&15)==3&&(report[10]&1));memcpy(first,report,REPORT_WIRE_MAX);
        PINE|=_BV(4);ms(1);assert(request(C_INPUTS,0,0,0)==S_OK&&(r[4]&1));ms(1);assert(request(C_INPUTS,0,0,0)==S_OK&&!(r[4]&1));
        runtime_report_ack(first[0]^0x10);assert(!runtime_report(report));ms(30);assert(runtime_report(report)==REPORT_WIRE_MAX&&!memcmp(report,first,REPORT_WIRE_MAX));runtime_report_ack(first[0]);assert(runtime_report(report)==REPORT_WIRE_MAX&&!(report[10]&1));runtime_report_ack(report[0]);drain();
        ADC=1023;ADCSRA&=~_BV(ADSC);ms(1);assert(request(C_ADC,0,0,0)==S_OK&&r[4]==255&&r[5]==3);uint16_t pos=r[6]|(uint16_t)r[7]<<8;assert(pos>=511&&pos<=512);assert(runtime_report(report)==REPORT_WIRE_MAX&&axis_get(report,0)==pos);runtime_report_ack(report[0]);
        for(int i=0;i<20;i++){PINE&=~_BV(4);ms(1);PINE|=_BV(4);ms(2);}assert(request(C_DIAG,2,0,0)==S_OK&&r[4]>0&&r[5]==REPORT_QUEUE);drain();assert(!runtime_report(report));link(LWC_PROTOCOL,1,4,1);ms(100);assert(runtime_report(report)==REPORT_WIRE_MAX&&(report[0]&15)==3&&!(report[10]&1));runtime_report_ack(report[0]);assert(!runtime_report(report));puts("Input scheduler: press/release, ack retry, overflow recovery, analog filter, raw ADC and enabled-only periodic refresh passed");return 0;
    }
    if(argc>1&&!strcmp(argv[1],"blank")){runtime_init();assert(!(active_cfg.mask&32));assert(!(DDRA&1));link(LWC_PROTOCOL,49,4,1);ms(25);assert(!runtime_outputs_allowed());puts("Blank EEPROM: no outputs, mismatch inhibited");return 0;}
    if(argc>1&&!strcmp(argv[1],"corrupt")){old_v2(&c,8);ee[MIGRATION_MARKER]=MIGRATION_DONE;runtime_init();assert(!(active_cfg.mask&32));assert(!(DDRA&1));puts("Corrupt V3: no stale legacy resurrection");return 0;}
    if(argc>1&&!strcmp(argv[1],"maint")){old_v2(&c,8);ee[MAINT_A]=0xa5;ee[MAINT_B]=0x5a;runtime_init();link(LWC_PROTOCOL,49,4,1);ms(25);assert(!runtime_outputs_allowed());assert(request(C_DIAG,0,0,0)==0&&(r[9]&4));puts("Maintenance persisted on boot");return 0;}
    if(argc>1&&!strcmp(argv[1],"v1")){
        uint8_t old[OLD_CFG_SIZE];c.pins[0].mode=1;c.pins[0].device=1;c.pins[0].normal=(action_t){1,4};c.mask=17;memcpy(old,&c,8+36*18);memcpy(old+8+36*18,c.out,64);uint16_t crc=cfg_crc(old,sizeof old);ee[0]=0xc3;ee[1]=0xa9;ee[2]=6;ee[3]=0;ee[4]=crc;ee[5]=crc>>8;memcpy(ee+6,old,sizeof old);runtime_init();assert(active_cfg.mask==49&&active_cfg.pins[0].normal.value==4);link(LWC_PROTOCOL,49,4,1);ms(25);c=active_cfg;save(&c,4);slot_t check;memcpy(&check,ee+SLOT1_BASE,sizeof check);assert(slot_valid(&check));assert(ee[0]==0xc3);puts("Legacy V1 migration preserves old slot until verified V4 save");return 0;
    }
    if(argc>1&&!strcmp(argv[1],"policy")){
        c.night=1;c.pins[1].mode=1;c.out[0].flags|=O_NOISY;c.out[0].timeout=1;c.pins[2].mode=1;c.pins[2].device=1;c.pins[2].normal=(action_t){8,1};assert(cfg_valid(&c));old_v2(&c,8);runtime_init();link(LWC_PROTOCOL,49,4,1);ms(25);native_on();assert(outputs_status()&1);for(int i=0;i<12;i++){link(LWC_PROTOCOL,49,4,1);ms(100);}assert(!outputs_status());assert(request(C_STOP,0,0,0)==0);
        PINE&=~_BV(5);ms(10);native_on();assert(!outputs_status());PINE|=_BV(5);ms(30);assert(outputs_status()&1);assert(request(C_STOP,0,0,0)==0);
        PING&=~_BV(5);ms(30);assert(outputs_status()&1);ms(501);assert(!outputs_status());link(LWC_PROTOCOL,49,4,1);ms(30);assert(!outputs_status());PING|=_BV(5);ms(20);PING&=~_BV(5);ms(30);assert(outputs_status()&1);puts("Output timeout, night suppression and held-input rearm passed");return 0;
    }
    c.out[1].flags=O_PWM; /* active low second channel */
    c.out[2].flags|=O_INPUT; /* third GPIO reserved for input */
    c.pins[2].mode=1;c.pins[2].device=1;c.pins[2].normal=(action_t){8,1};
    assert(cfg_valid(&c));old_v2(&c,8);runtime_init();assert(active_cfg.mask==49);assert(DDRA&1);assert(!(PORTA&1));assert((DDRA&2)&&(PORTA&2));assert(!(DDRA&4));
    link(2,63,4,1);ms(25);assert(!runtime_outputs_allowed());native_on();assert(!(PORTA&1));
    link(LWC_PROTOCOL,49,4,1);ms(25);assert(runtime_outputs_allowed());native_on();assert(outputs_status()&1);assert(!(DDRA&4));
    /* Loss of valid heartbeat stops native and local activity. */
    ms(501);assert(!runtime_outputs_allowed());assert(!outputs_status());assert(!(PORTA&1));assert(PORTA&2);
    link(LWC_PROTOCOL,49,4,1);ms(25);assert(runtime_outputs_allowed());assert(!outputs_status());
    assert(request(C_TEST,1,(uint8_t[]){49,250,0},3)!=S_OK);
    assert(request(C_ARM,1,0,0)==0);assert(request(C_TEST,1,(uint8_t[]){49,250,0},3)==0);ms(30);assert(outputs_status()&1);
    assert(request(C_TEST,1,(uint8_t[]){49,250,0},3)!=S_OK);assert(request(C_MAINT,1,0,0)==0);assert(!outputs_status());assert(ee[MAINT_A]==0xa5&&ee[MAINT_B]==0x5a);assert(!runtime_outputs_allowed());native_on();assert(!outputs_status());assert(request(C_ARM,1,0,0)!=S_OK);
    assert(request(C_MAINT,0,0,0)==0);ms(25);assert(runtime_outputs_allowed());assert(!outputs_status());
    native_on();assert(outputs_status()&1);link(LWC_PROTOCOL,49,4,0);assert(!outputs_status());assert(!runtime_outputs_allowed());
    link(LWC_PROTOCOL,49,4,1);ms(25);assert(runtime_outputs_allowed());
    c.out[0].timeout=4;save(&c,4);assert(ee[MIGRATION_MARKER]==MIGRATION_DONE);slot_t check;memcpy(&check,ee,sizeof check);assert(slot_valid(&check));assert(check.id==4&&check.serial==9);assert(ee[2754]==0xc3); /* previous V2 preserved until next save */
    c.mask=17; /* clear output action now LED-Wiz disabled */
    c.pins[2].mode=0;c.pins[2].device=0;c.pins[2].normal=(action_t){0,0};save(&c,9);assert(!runtime_outputs_allowed());assert(!(DDRA&1));assert(!(DDRA&2));assert(request(C_INFO,0,0,0)==0&&r[4]==LWC_PROTOCOL&&r[11]==SLOT_SCHEMA);
    link(LWC_PROTOCOL,17,9,1);ms(25);assert(runtime_outputs_allowed());assert(request(C_ROLLBACK,0,0,0)==0);for(int i=0;i<15;i++){link(LWC_PROTOCOL,17,9,1);ms(100);}assert(active_cfg.mask==49);assert(!runtime_outputs_allowed());link(LWC_PROTOCOL,49,4,1);ms(25);assert(runtime_outputs_allowed());assert(!outputs_status());assert(active_cfg.out[0].timeout==4);
    puts("Runtime: actual C control paths, PWM ownership/polarity, link loss, arm, maintenance, migration and rollback passed");
}
