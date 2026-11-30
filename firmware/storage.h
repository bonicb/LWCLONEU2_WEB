#ifndef LWC_STORAGE_H
#define LWC_STORAGE_H
#include "runtime.h"
#include <stddef.h>
#define SLOT_MAGIC 0xB9C4
#define SLOT_SCHEMA 9
#define SLOT0_BASE 0
#define SLOT1_BASE 2640
#define V8_SLOT1_BASE 2680
#define MIGRATION_MARKER 4095
#define MAINT_A 4093
#define MAINT_B 4094
static inline uint8_t maintenance_decode(uint8_t a,uint8_t b){return !((a==0xff&&b==0xff)||(a==0x5a&&b==0xa5));}
#define MIGRATION_DONE 0xA7
#define V3_MIGRATION_DONE 0xA6
#define V3_SLOT1_BASE 2754
/* New slot 0 is safe when either protocol-2 slot is valid; slot 1 is
   safe when only protocol-1 slots are valid. For schema 3 migration write opposite the newest selected old slot. Gap reserved for future use. */
typedef struct __attribute__((packed)) {uint16_t magic,crc,serial;uint8_t schema,id;config_t cfg;} slot_t;
static inline uint16_t slot_crc(const slot_t *s){return cfg_crc((const uint8_t *)s+offsetof(slot_t,serial),(s->schema==4||s->schema==5?V5_CFG_SIZE+8:s->schema==6||s->schema==8?V8_CFG_SIZE+8:sizeof(*s))-offsetof(slot_t,serial));}
/* Verify the original length/CRC before filling new fields; never write old slots in place. */
static inline uint8_t slot_valid(slot_t *s){if(s->magic!=SLOT_MAGIC||(s->schema!=SLOT_SCHEMA&&s->schema!=4&&s->schema!=5&&s->schema!=6&&s->schema!=8)||s->id<1||s->id>16||s->crc!=slot_crc(s))return 0;if(s->schema<6)nudge_defaults(&s->cfg.nudge);if(s->schema!=SLOT_SCHEMA)cfg_default_mapping(&s->cfg);if(s->schema<8)cfg_legacy_inputs(&s->cfg);return s->schema==4?cfg_valid_legacy(&s->cfg):cfg_valid(&s->cfg);}
static inline uint8_t newer(uint16_t a,uint16_t b){return (int16_t)(a-b)>0;}
static inline uint16_t slot_base(uint8_t i){return i?SLOT1_BASE:SLOT0_BASE;}
/* Writer invalidates both magic bytes first; writes body; publishes magic last.
   This exact sequence is shared by the AVR writer and host power-cut tests. */
static inline uint16_t slot_write_offset(uint16_t step){return step<sizeof(slot_t)?step:step==sizeof(slot_t)?1:0;}
static inline uint8_t slot_write_value(const slot_t *s,uint16_t step){return step<2?0:step<sizeof(*s)?((const uint8_t *)s)[step]:step==sizeof(*s)?(uint8_t)(SLOT_MAGIC>>8):(uint8_t)SLOT_MAGIC;}
#endif
