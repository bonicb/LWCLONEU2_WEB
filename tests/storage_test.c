#include "storage.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define EEPROM_BYTES 4096
static uint8_t mem[EEPROM_BYTES];
static slot_t a,b,c,readback;
static void make(slot_t *s,uint16_t gen,uint8_t id,uint8_t mask){memset(s,0,sizeof *s);s->magic=SLOT_MAGIC;s->schema=SLOT_SCHEMA;s->serial=gen;s->id=id;cfg_defaults(&s->cfg);s->cfg.mask=mask;s->crc=slot_crc(s);assert(slot_valid(s));}
static void read_slot(uint8_t i,slot_t *s){memcpy(s,mem+slot_base(i),sizeof *s);}
static uint8_t selected(void){slot_t x,y;read_slot(0,&x);read_slot(1,&y);uint8_t v=slot_valid(&x),w=slot_valid(&y);return w&&(!v||newer(y.serial,x.serial))?1:v?0:255;}
static void step(uint8_t i,slot_t *s,uint16_t n){mem[slot_base(i)+slot_write_offset(n)]=slot_write_value(s,n);}
int main(void){
    assert(sizeof(slot_t)==1388);assert(!maintenance_decode(255,255));assert(!maintenance_decode(0x5a,0xa5));assert(maintenance_decode(0xa5,0x5a));assert(maintenance_decode(0xa5,0xa5));assert(maintenance_decode(0x5a,0x5a));assert(maintenance_decode(0xff,0x5a));assert(SLOT1_BASE+sizeof(slot_t)<MIGRATION_MARKER);assert(SLOT0_BASE+sizeof(slot_t)<=1452);assert(newer(0,65535));assert(!newer(65535,0));
    make(&a,65535,4,49);make(&b,65534,2,17);make(&c,0,12,17);
    /* Simulate reset at every completed EEPROM byte of an ordinary save. */
    memset(mem,255,sizeof mem);memcpy(mem+slot_base(0),&a,sizeof a);memcpy(mem+slot_base(1),&b,sizeof b);
    for(uint16_t i=0;i<sizeof(slot_t)+2;i++){assert(selected()==0);step(1,&c,i);}
    assert(selected()==1);read_slot(1,&readback);assert(readback.id==12&&readback.cfg.mask==17&&readback.serial==0);
    /* CRC includes generation, schema and ID, not just pin settings. */
    for(uint16_t i=0;i<sizeof c;i++){slot_t corrupt=c;((uint8_t*)&corrupt)[i]^=1;assert(!slot_valid(&corrupt));}
    /* First migration target never overlaps the only valid previous slot.
       Protocol 1 occupies 0..1451; protocol 2 occupies 1452..4055. */
    memset(mem,0x37,sizeof mem);for(uint16_t i=0;i<sizeof(slot_t)+2;i++){step(1,&c,i);for(uint16_t j=0;j<1452;j++)assert(mem[j]==0x37);}
    memset(mem,0x83,sizeof mem);for(uint16_t i=0;i<sizeof(slot_t)+2;i++){step(0,&c,i);for(uint16_t j=1452;j<4056;j++)assert(mem[j]==0x83);}
    /* New slots must not overlap the selected V1.2 source slot on migration. */
    memset(mem,0x27,sizeof mem);for(uint16_t i=0;i<sizeof(slot_t)+2;i++){step(1,&c,i);for(uint16_t j=0;j<1304;j++)assert(mem[j]==0x27);}
    memset(mem,0x62,sizeof mem);for(uint16_t i=0;i<sizeof(slot_t)+2;i++){step(0,&c,i);for(uint16_t j=V3_SLOT1_BASE;j<V3_SLOT1_BASE+1304;j++)assert(mem[j]==0x62);}
    /* Rollback is a newer generation of previous data; old active survives cuts. */
    memset(mem,255,sizeof mem);make(&a,9,7,49);make(&b,8,3,17);memcpy(mem+slot_base(0),&a,sizeof a);memcpy(mem+slot_base(1),&b,sizeof b);c=b;c.serial=10;c.crc=slot_crc(&c);
    for(uint16_t i=0;i<sizeof(slot_t)+2;i++){assert(selected()==0);step(1,&c,i);}assert(selected()==1);read_slot(1,&readback);assert(readback.id==3&&readback.cfg.mask==17);
    puts("Storage: every byte cut, CRC corruption, migration placement and rollback passed");
}
