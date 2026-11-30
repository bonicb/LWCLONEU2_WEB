#include <avr/io.h>
#include <avr/eeprom.h>
#include <avr/wdt.h>
#include <util/atomic.h>
#include <string.h>
#include "runtime.h"
#include "storage.h"
#include "input_report.h"
#include "nudge.h"
#include "comm.h"
#include "clock.h"
#include "panel.h"
#include <hwconfig.h>
#include "gpio_map.h"
config_t active_cfg;
static uint16_t received;
static uint8_t writing;
static uint16_t write_at;
static uint8_t commit_busy,commit_failed;
/* Protocol-4 slots use a CRC covering generation, schema, ID and config. */
#define LEGACY_SLOT_BYTES (OLD_CFG_SIZE+6)
#define V2_BASE (2*LEGACY_SLOT_BYTES)
#define V2_BYTES (V3_CFG_SIZE+6)
#define SLOT_ADDR(i) ((uint8_t *)(uintptr_t)slot_base(i))
typedef char eeprom_capacity_check[(SLOT1_BASE+sizeof(slot_t)<=MAINT_A && MIGRATION_MARKER<=E2END && sizeof(slot_t)<=V2_BASE)?1:-1];
static uint8_t active_slot,stored_id,draft_id,storage_kind; /* 0 blank, 1 v1, 2 v2, 3 v3, 4 v4 */
static uint16_t serial;
/* The received configuration becomes the EEPROM transaction body in place.
 * C_BEGIN/C_ROLLBACK reject requests while committing; C_WRITE requires an
 * active staging session. The active configuration remains separate. */
static slot_t pending;
#define staged (pending.cfg)
static uint8_t maintenance,armed,matched,host_present,link_losses,warming;
static uint16_t arm_at,link_started,write_started;
static uint8_t stable[PIN_COUNT],debounce[PIN_COUNT],latched[(PIN_COUNT+7)/8];
static uint16_t adc[16],filtered[16];
static uint16_t adc_seen;
static int16_t adc_position[16];
static uint8_t adc_running;
static uint8_t adc_channel,night_previous;
uint8_t night_active;
uint32_t input_outputs;
static uint8_t monitor_snapshot[REPORT_WIRE_MAX];
static uint8_t reports[3][REPORT_WIRE_MAX], previous[3][REPORT_WIRE_MAX], sent[3][REPORT_WIRE_MAX],cursor;
static uint8_t event_queue[REPORT_QUEUE][REPORT_WIRE_MAX],head,tail,count,report_drops;
static uint8_t inflight[REPORT_WIRE_MAX],inflight_len,inflight_event,tag_seq;
static uint16_t report_at,last_sent[3];
static uint16_t prev_digital_axes[1];
static void reset_reports(void){head=tail=count=inflight_len=0;memset(previous,0,sizeof previous);memset(sent,0,sizeof sent);memset(last_sent,0,sizeof last_sent);memset(prev_digital_axes,0,sizeof prev_digital_axes);}

#include "behaviour.h"
static behaviour_state_t behaviours[PIN_COUNT];
static nudge_state_t nudge;
static uint8_t nudge_snapshot[8];
static uint16_t last_link;
static uint8_t link_alive;
/* Arduino D2..D21, A0..A15 */
static void pins_apply(void){uint8_t i=0;TIMSK0&=~_BV(OCIE0A);TWCR=0;
/* Release shared pins before changing direction/polarity. External pulls set safe reset state. */
#define RELEASE_PIN(p,b) DDR##p&=~_BV(b);
GPIO_INPUT_PINS(RELEASE_PIN)
#define RELEASE(p,b,inv) RELEASE_PIN(p,b)
LED_MAPPING_TABLE(RELEASE)
#undef RELEASE
#undef RELEASE_PIN
#define M(p,b) if(cfg_input(&active_cfg,i)){DDR##p&=~(1<<b);if(active_cfg.pins[i].mode==1)PORT##p|=1<<b;else PORT##p&=~(1<<b);}else if(active_cfg.tilt&&(i==18||i==19)){DDR##p&=~(1<<b);PORT##p&=~(1<<b);}i++;
GPIO_INPUT_PINS(M)
#define EXT(p,b,inv) M(p,b)
LED_MAPPING_TABLE(EXT)
#undef EXT
#undef M
memset(behaviours,0,sizeof behaviours);memset(stable,0,sizeof stable);memset(debounce,0,sizeof debounce);memset(latched,0,sizeof latched);night_active=night_previous=0;input_outputs=0;nudge_reset(&nudge,active_cfg.tilt);memset(nudge_snapshot,0,sizeof nudge_snapshot);TWSR=0;TWBR=12;adc_seen=0;adc_running=0;ADCSRA=0;memset(adc,0,sizeof adc);memset(adc_position,0,sizeof adc_position);reset_reports();outputs_apply();}
static uint8_t loadslot(uint8_t i,slot_t *s){eeprom_read_block(s,SLOT_ADDR(i),sizeof *s);if(!i)return slot_valid(s);if(s->schema==SLOT_SCHEMA&&slot_valid(s))return 1;/* Old slot 1 starts 40 bytes later; read only its original extent. */
 eeprom_read_block(s,(const void *)(uintptr_t)V8_SLOT1_BASE,V8_CFG_SIZE+8);return s->schema!=SLOT_SCHEMA&&slot_valid(s);}
static uint8_t old_load(uint8_t version,uint8_t i,uint16_t *seq,uint8_t *b){
    uint16_t n=version==2?V3_CFG_SIZE:OLD_CFG_SIZE;
    uint16_t base=version==2?V2_BASE+(uint16_t)i*V2_BYTES:(uint16_t)i*LEGACY_SLOT_BYTES;
    eeprom_read_block(b,(const void *)(uintptr_t)base,n+6);
    uint16_t magic=b[0]|(uint16_t)b[1]<<8,crc=b[4]|(uint16_t)b[5]<<8;*seq=b[2]|(uint16_t)b[3]<<8;
    if(magic!=0xA9C3||crc!=cfg_crc(b+6,n))return 0;
    if(version==2){cfg_defaults(&staged);memcpy(&staged,b+6,V3_CFG_SIZE);}else cfg_migrate_v1(&staged,b+6);
    cfg_legacy_inputs(&staged);return cfg_valid_legacy(&staged);
}
/* Older formats need a nonoverlapping source while defaults are populated.
 * This scratch exists only at startup (before interrupts are enabled), not
 * during USB/PWM operation. The legacy read lengths are at most 1304 bytes. */
static uint8_t __attribute__((noinline)) load_legacy(uint8_t marker){
    uint8_t b[V3_CFG_SIZE+8];
    uint8_t v=0;
    if(marker!=MIGRATION_DONE){
        /* Preserve whichever V1.2 slot is newest until a V1.3 slot is published. */
        for(uint8_t i=0;i<2;i++){
            uint16_t n=V3_CFG_SIZE+8;
            eeprom_read_block(b,(const void *)(uintptr_t)(i?V3_SLOT1_BASE:0),n);
            uint16_t magic=b[0]|(uint16_t)b[1]<<8,crc=b[2]|(uint16_t)b[3]<<8,seq=b[4]|(uint16_t)b[5]<<8;
            if(magic!=SLOT_MAGIC||b[6]!=3||b[7]<1||b[7]>16||crc!=cfg_crc(b+4,n-4))continue;
            cfg_defaults(&staged);memcpy(&staged,b+8,V3_CFG_SIZE);
            cfg_legacy_inputs(&staged);if(cfg_valid_legacy(&staged)&&(!v||newer(seq,serial))){active_cfg=staged;serial=seq;stored_id=b[7];active_slot=i;storage_kind=3;v=1;}
        }
    }
    if(!v&&marker!=MIGRATION_DONE&&marker!=V3_MIGRATION_DONE){
        for(uint8_t version=2;version>0&&!v;version--){for(uint8_t i=0;i<2;i++){uint16_t seq;if(old_load(version,i,&seq,b)&&(!v||newer(seq,serial))){active_cfg=staged;serial=seq;v=1;storage_kind=version;}}}
        /* First new write must not overlap the old active configuration. */
        active_slot=storage_kind==2?1:0;
    }
    return v;
}
void runtime_init(void){
    uint8_t v=0;for(uint8_t i=0;i<2;i++)if(loadslot(i,&pending)&&(!v||newer(pending.serial,serial))){active_cfg=pending.cfg;serial=pending.serial;stored_id=pending.id;active_slot=i;v=1;storage_kind=pending.schema;}
    uint8_t marker=eeprom_read_byte((const uint8_t *)(uintptr_t)MIGRATION_MARKER);
    if(!v&&marker!=MIGRATION_DONE)v=load_legacy(marker);
    if(!v){cfg_defaults(&active_cfg);active_cfg.mask&=~LED_ENABLED;active_slot=1;}
    if(storage_kind&&storage_kind<5)cfg_single_joystick(&active_cfg);
    maintenance=maintenance_decode(eeprom_read_byte((const uint8_t *)(uintptr_t)MAINT_A),eeprom_read_byte((const uint8_t *)(uintptr_t)MAINT_B));
    pins_apply();ADMUX=_BV(REFS0);
}
/* Bounded TWI transactions; absent or stuck sensor must never stall output servicing. */
static uint8_t tw(uint8_t control,uint8_t expect){TWCR=control|_BV(TWINT)|_BV(TWEN);for(uint16_t n=0;n<2000;n++)if(TWCR&_BV(TWINT))return (TWSR&0xf8)==expect;return 0;}
static uint8_t send(uint8_t x,uint8_t expect){TWDR=x;return tw(0,expect);}
static void twstop(void){TWCR=_BV(TWINT)|_BV(TWEN)|_BV(TWSTO);for(uint16_t n=0;n<2000&&(TWCR&_BV(TWSTO));n++);if(TWCR&_BV(TWSTO))TWCR=0;}
static uint8_t regwrite(uint8_t addr,uint8_t r,uint8_t v){uint8_t ok=tw(_BV(TWSTA),8)&&send(addr<<1,0x18)&&send(r,0x28)&&send(v,0x28);twstop();return ok;}
static uint8_t regread(uint8_t addr,uint8_t r,uint8_t *p,uint8_t n){uint8_t ok=tw(_BV(TWSTA),8)&&send(addr<<1,0x18)&&send(r,0x28)&&tw(_BV(TWSTA),0x10)&&send((addr<<1)|1,0x40);while(ok&&n){n--;ok=tw(n?_BV(TWEA):0,n?0x50:0x58);if(ok)*p++=TWDR;}twstop();return ok;}
static void sample(void){uint8_t i=0;
#define M(p,b) {uint8_t down=active_cfg.pins[i].mode==1&&((!(PIN##p&(1<<b)))^(active_cfg.pins[i].axis!=B_ENCODER&&active_cfg.pins[i].reverse));if(down==stable[i])debounce[i]=0;else if(++debounce[i]>=1+(down?(active_cfg.debounce_ms[i]&15):(active_cfg.debounce_ms[i]>>4))){stable[i]=down;debounce[i]=0;if(down)latched[i/8]|=1<<(i%8);}i++;}
GPIO_INPUT_PINS(M)
#define EXT(p,b,inv) M(p,b)
LED_MAPPING_TABLE(EXT)
#undef EXT
#undef M
uint8_t n=active_cfg.night<PIN_COUNT?stable[active_cfg.night]:0;if(active_cfg.night_toggle){if(n&&!night_previous)night_active^=1;}else night_active=n;night_previous=n;}
static void make_reports(uint16_t now){memset(reports,0,sizeof reports);for(uint8_t i=0;i<3;i++)reports[i][0]=i+1;uint8_t keycount=0;uint8_t hats[1]={0};uint16_t digital_axes[1]={0};input_outputs=0;uint8_t shift=active_cfg.shift<PIN_COUNT&&stable[active_cfg.shift];for(uint8_t i=0;i<PIN_COUNT;i++){pin_cfg_t *p=&active_cfg.pins[i];if(!p->mode||i==active_cfg.shift||i==active_cfg.night||!p->device||!(active_cfg.mask&(1<<(p->device==1?4:p->device-2))))continue;uint8_t *j=reports[p->device];if(p->mode>=2){axis_put(j,p->axis,adc_position[i-20]);continue;}uint8_t which=p->axis==B_NORMAL?stable[i]:behaviour_step(&behaviours[i],p,stable[i],p->axis==B_ENCODER?stable[p->deadzone]:0,now,link_alive&&matched&&host_present&&!warming);if(!which)continue;action_t a=which==2?(action_t){p->maximum,p->center}:shift?p->shifted:p->normal;switch(a.type){case 1: {uint8_t found=0;for(uint8_t k=0;k<keycount;k++)if(reports[0][2+k]==a.value)found=1;if(!found&&keycount<6)reports[0][2+keycount++]=a.value;break;}case 2:reports[0][1]|=1<<a.value;break;case 3:reports[1][1]=a.value;reports[1][2]=a.value>>8;break;case 4:j[10+(a.value-1)/8]|=1<<((a.value-1)%8);break;case 5:hats[p->device-2]|=1<<a.value;break;case 6:digital_axes[p->device-2]|=(uint16_t)1<<a.value;break;case 7:reports[0][1]|=a.value?2:4;if(keycount<6)reports[0][2+keycount++]=a.value?0x40:0x3d;break;case 8:input_outputs|=1UL<<(a.value-1);break;}}for(uint8_t h=0;h<1;h++){for(uint8_t a=0;a<6;a++){uint8_t d=(digital_axes[h]>>(2*a))&3;if(d)axis_put(reports[h+2],a,d==1?-1023:d==2?1023:0);}static const uint8_t hatmap[16]={8,0,2,1,4,8,3,2,6,7,8,0,5,6,4,8};reports[h+2][20]=hatmap[hats[h]];}if(active_cfg.tilt){axis_put(reports[2],active_cfg.tilt_x,nudge.axis[0]);axis_put(reports[2],active_cfg.tilt_y,nudge.axis[1]);}
/* Queue complete digital-transition snapshots before coalescing analog changes.
 * A bounded queue cannot guarantee lossless operation under unlimited load. */
for(uint8_t i=0;i<3;i++)if(report_enabled(active_cfg.mask,i+1)){
 uint8_t digital=i<2?memcmp(previous[i]+1,reports[i]+1,report_size(i+1)-1)!=0:memcmp(previous[i]+10,reports[i]+10,11)!=0||prev_digital_axes[i-2]!=digital_axes[i-2];
 if(digital&&link_alive&&matched&&host_present){if(count<REPORT_QUEUE){memcpy(event_queue[tail],reports[i],REPORT_WIRE_MAX);tail=(tail+1)%REPORT_QUEUE;count++;}else if(report_drops!=255)report_drops++;}
 memcpy(previous[i],reports[i],REPORT_WIRE_MAX);
}memcpy(prev_digital_axes,digital_axes,sizeof prev_digital_axes);
}
static void begin_commit(uint8_t id){outputs_stop();armed=0;pending.magic=SLOT_MAGIC;pending.schema=SLOT_SCHEMA;pending.id=id;pending.serial=serial+1;pending.crc=slot_crc(&pending);write_at=0;commit_busy=1;commit_failed=0;}
static void commit_step(void){
    if(!commit_busy||!eeprom_is_ready())return;
    uint8_t *base=SLOT_ADDR(active_slot^1);
    if(write_at<sizeof pending+2)eeprom_update_byte(base+slot_write_offset(write_at),slot_write_value(&pending,write_at));
    else if(write_at==sizeof pending+2){
        uint16_t expected_crc=pending.crc,expected_serial=pending.serial;
        if(loadslot(active_slot^1,&pending)&&pending.schema==SLOT_SCHEMA&&pending.crc==expected_crc&&pending.serial==expected_serial){
            outputs_stop();active_slot^=1;serial=pending.serial;stored_id=pending.id;active_cfg=pending.cfg;storage_kind=SLOT_SCHEMA;matched=0;pins_apply();
            eeprom_update_byte((uint8_t *)(uintptr_t)MIGRATION_MARKER,MIGRATION_DONE);
        }else{commit_failed=1;eeprom_update_byte(base,0);}
    }else{commit_busy=0;return;}
    write_at++;
}
uint8_t runtime_committing(void){return commit_busy;}
uint8_t runtime_link_alive(void){return link_alive;}
uint8_t runtime_outputs_allowed(void){return link_alive&&matched&&host_present&&!maintenance&&!commit_busy&&!writing&&!warming;}
static void lose_link(void){link_alive=matched=host_present=armed=writing=0;reset_reports();outputs_stop();if(link_losses!=255)link_losses++;}
void runtime_heartbeat(const uint8_t *q,uint8_t *r){
    memset(r,0,CFG_FRAME);r[0]=CFG_MAGIC;r[1]=q[1];r[2]=C_LINK;r[3]=LWC_PROTOCOL;
    if(q[3]!=LWC_PROTOCOL||(q[4]&~49)||q[5]<1||q[5]>16||q[6]>1||q[7]!=0xA5||q[8]!=LWC_RELEASE){lose_link();return;}
    if(!stored_id)stored_id=q[5]; /* legacy ID comes from the USB MCU until first V1.2 save */
    uint8_t next_match=q[4]==active_cfg.mask&&q[5]==stored_id;
    if(!q[6])writing=0;
    if(!link_alive||!matched||!host_present||!next_match||!q[6]){reset_reports();outputs_stop();armed=0;link_started=clock_ms();warming=1;}
    last_link=clock_ms();link_alive=1;matched=next_match;host_present=q[6];
    r[4]=active_cfg.mask;r[5]=stored_id;r[6]=serial;r[7]=serial>>8;
    r[8]=(commit_busy?1:0)|(maintenance?2:0)|(matched?4:0)|(host_present?8:0);r[9]=reset_cause;r[10]=LWC_RELEASE;r[11]=0x5A;
}
void runtime_tick(void){static uint16_t last;uint16_t now=clock_ms();if(now!=last){last=now;if(link_alive&&(uint16_t)(now-last_link)>LINK_TIMEOUT)lose_link();if(warming&&(uint16_t)(now-link_started)>=20)warming=0;if(armed&&(uint16_t)(now-arm_at)>2000)armed=0;if(writing&&(uint16_t)(now-write_started)>3000)writing=0;sample();if(!(ADCSRA&_BV(ADSC))){
    if(adc_running){uint8_t ch=adc_channel;uint16_t raw=ADC;adc[ch]=raw;uint16_t target=raw<<4;uint8_t k=active_cfg.smoothing[ch];
        if(!(adc_seen&(1U<<ch))||!k)filtered[ch]=target;else{int16_t delta=(int16_t)target-filtered[ch];int16_t step=delta/(1<<k);if(!step&&delta)step=delta>0?1:-1;filtered[ch]+=step;}adc_seen|=1U<<ch;
        adc_position[ch]=cfg_position(&active_cfg.pins[20+ch],(filtered[ch]+8)>>4);
    }
    adc_running=0;
    for(uint8_t i=0;i<16;i++){adc_channel=(adc_channel+1)&15;if(active_cfg.pins[20+adc_channel].mode>=2){adc_running=1;break;}}
    if(adc_running){ADMUX|=_BV(REFS0);ADC_setmux((adc_channel&7)|((adc_channel&8)?32:0));ADCSRA=_BV(ADEN)|7|_BV(ADSC);}
}nudge_tick(&nudge,&active_cfg.nudge,now,regread,regwrite);make_reports(now);outputs_tick();}commit_step();}
uint8_t runtime_report(uint8_t *data){
 uint16_t now=clock_ms();if(!link_alive||!matched||!host_present)return 0;
 if(inflight_len){if((uint16_t)(now-report_at)<30)return 0;report_at=now;memcpy(data,inflight,inflight_len);return inflight_len;}
 uint8_t *src=0;inflight_event=0;
 if(count){src=event_queue[head];inflight_event=1;}
 else for(uint8_t k=0;k<3;k++){uint8_t i=cursor;cursor=(cursor+1)%3;if(report_enabled(active_cfg.mask,i+1)&&(memcmp(sent[i],reports[i],report_size(i+1))||(uint16_t)(now-last_sent[i])>=100)){src=reports[i];break;}}
 if(!src)return 0;
 inflight_len=report_size(src[0]);memcpy(inflight,src,inflight_len);tag_seq=(tag_seq+1)&15;inflight[0]|=tag_seq<<4;report_at=now;memcpy(data,inflight,inflight_len);return inflight_len;
}
void runtime_report_ack(uint8_t tag){if(!inflight_len||inflight[0]!=tag)return;uint8_t i=(tag&15)-1;memcpy(sent[i],inflight,inflight_len);sent[i][0]=i+1;last_sent[i]=clock_ms();if(inflight_event&&count){head=(head+1)%REPORT_QUEUE;count--;}inflight_len=0;}
static uint16_t get16(const uint8_t *p){return p[0]|(uint16_t)p[1]<<8;}
static void put16(uint8_t *p,uint16_t x){p[0]=x;p[1]=x>>8;}
void runtime_request(const uint8_t *q,uint8_t *r){memset(r,0,12);r[0]=CFG_MAGIC;r[1]=q[1];r[2]=q[2];uint8_t cmd=q[2];uint16_t off=get16(q+3);uint8_t *d=r+4;if(!link_alive&&cmd!=C_STOP&&cmd!=C_DIAG){r[3]=S_STATE;return;}switch(cmd){case C_INFO:d[0]=LWC_PROTOCOL;put16(d+1,CFG_SIZE);d[3]=commit_busy;d[4]=commit_failed;put16(d+5,serial);d[7]=storage_kind;break;case C_READ:if(off>=CFG_SIZE){r[3]=S_RANGE;break;}memcpy(d,(uint8_t*)&active_cfg+off,CFG_SIZE-off<8?CFG_SIZE-off:8);break;case C_BEGIN:if(commit_busy){r[3]=S_BUSY;break;}if(off<1||off>16){r[3]=S_RANGE;break;}draft_id=off;received=0;writing=1;write_started=clock_ms();commit_failed=0;armed=0;outputs_stop();break;case C_WRITE:if(!writing||off!=received||off>=CFG_SIZE){r[3]=S_STATE;break;}write_started=clock_ms();memcpy((uint8_t*)&staged+off,q+5,CFG_SIZE-off<7?CFG_SIZE-off:7);received+=CFG_SIZE-off<7?CFG_SIZE-off:7;break;case C_COMMIT:if(commit_busy){r[3]=S_BUSY;break;}if(!writing||received!=CFG_SIZE){r[3]=S_STATE;break;}writing=0;if(off!=cfg_crc(&staged,CFG_SIZE)){r[3]=S_CRC;break;}if(!cfg_valid(&staged)){r[3]=S_INVALID;break;}if(storage_kind==SLOT_SCHEMA&&draft_id==stored_id&&!memcmp(&staged,&active_cfg,CFG_SIZE))break;begin_commit(draft_id);break;case C_INPUTS:if(off>2){r[3]=S_RANGE;break;}for(uint8_t i=0;i<4;i++){uint8_t k=off*4+i;if(k>=sizeof latched)break;for(uint8_t b=0;b<8&&k*8+b<PIN_COUNT;b++)if(stable[k*8+b])d[i]|=1<<b;d[4+i]=latched[k];latched[k]=0;}break;case C_ADC:if(off>=16){r[3]=S_RANGE;break;}put16(d,adc[off]);put16(d+2,active_cfg.pins[off+20].mode>=2?adc_position[off]:0);break;case C_OUTPUTS:{uint32_t m=outputs_status();memcpy(d,&m,4);break;}case C_TEST:{uint8_t was_armed=armed;armed=0;if(!runtime_outputs_allowed()||writing||!was_armed||off<1||off>32||!cfg_output(&active_cfg,off-1)||q[5]<1||q[5]>49||get16(q+6)<50||get16(q+6)>1000){r[3]=S_RANGE;break;}outputs_test(off-1,q[5],get16(q+6));break;}case C_STOP:armed=0;outputs_stop();break;
case C_JOYSTICK:if(off>2||!(active_cfg.mask&1)){r[3]=S_RANGE;break;}if(!off){memcpy(monitor_snapshot,reports[2],REPORT_WIRE_MAX);memcpy(d,monitor_snapshot,8);}else if(off==1)memcpy(d,monitor_snapshot+8,8);else memcpy(d,monitor_snapshot+16,5);break;
case C_NUDGE:
 if(off==0){memcpy(d,nudge_snapshot,8);}
 else if(off==1){put16(nudge_snapshot,nudge.raw[0]);put16(nudge_snapshot+2,nudge.raw[1]);put16(nudge_snapshot+4,nudge.filtered[0]);put16(nudge_snapshot+6,nudge.filtered[1]);d[0]=nudge.status;d[1]=nudge.type;d[2]=nudge.address;d[3]=nudge.errors;put16(d+4,nudge.samples);d[6]=nudge.cal_state;d[7]=nudge.seen;}
 else if(off==2){d[0]=nudge.cal_state;d[1]=nudge.cal_count;put16(d+2,nudge.cal_offset[0]);put16(d+4,nudge.cal_offset[1]);}
 else {r[3]=S_RANGE;}
 break;
case C_NUDGE_CAL:if(off||commit_busy||writing||!nudge_calibrate(&nudge))r[3]=S_STATE;break;
case C_DIAG:if(off==2){d[0]=report_drops;d[1]=count;break;}d[0]=LWC_RELEASE;d[1]=reset_cause;d[2]=uart_errors;d[3]=uart_drops;d[4]=link_losses;d[5]=(link_alive?1:0)|(matched?2:0)|(maintenance?4:0)|(armed?8:0)|(runtime_outputs_allowed()?16:0);d[6]=storage_kind;d[7]=stored_id;break;
case C_ARM:if(off!=0&&off!=1){r[3]=S_RANGE;break;}if(!off){armed=0;outputs_stop();break;}if(!runtime_outputs_allowed()||writing){r[3]=S_STATE;break;}armed=1;arm_at=clock_ms();break;
case C_MAINT:if(off>1){r[3]=S_RANGE;break;}if(!off&&(commit_busy||writing)){r[3]=S_BUSY;break;}
    maintenance=1;armed=0;outputs_stop();
    eeprom_update_byte((uint8_t *)(uintptr_t)MAINT_A,off?0xA5:0x5A);
    eeprom_update_byte((uint8_t *)(uintptr_t)MAINT_B,off?0x5A:0xA5);
    maintenance=maintenance_decode(eeprom_read_byte((const uint8_t *)(uintptr_t)MAINT_A),eeprom_read_byte((const uint8_t *)(uintptr_t)MAINT_B));
    if(maintenance!=off){maintenance=1;r[3]=S_STATE;}
    link_started=clock_ms();warming=1;d[0]=maintenance;break;
case C_ROLLBACK:if(commit_busy||writing){r[3]=S_BUSY;break;}if(storage_kind!=SLOT_SCHEMA||!loadslot(active_slot^1,&pending)){r[3]=S_STATE;break;}if(pending.schema==4)cfg_single_joystick(&staged);draft_id=pending.id;begin_commit(draft_id);break;default:r[3]=S_INVALID;}}
