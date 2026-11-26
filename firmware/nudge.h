#ifndef LWC_NUDGE_H
#define LWC_NUDGE_H
#include "runtime.h"
enum { SENSOR_AUTO, SENSOR_MMA8451, SENSOR_MMA8452, SENSOR_MMA8453, SENSOR_LIS3DH, SENSOR_ADXL345 };
enum { NUDGE_DISABLED, NUDGE_SEARCH, NUDGE_READY, NUDGE_MISSING, NUDGE_AMBIGUOUS, NUDGE_BUS_ERROR };
enum { CAL_IDLE, CAL_RUNNING, CAL_DONE, CAL_MOVED, CAL_FAILED };
typedef uint8_t (*nudge_read_t)(uint8_t,uint8_t,uint8_t*,uint8_t);
typedef uint8_t (*nudge_write_t)(uint8_t,uint8_t,uint8_t);
typedef struct {
 uint8_t type,address,status,errors,probe,matches,cal_state,cal_count,seen;
 uint16_t last_poll,last_fresh,samples;
 int16_t raw[2],filtered[2],axis[2],cal_offset[2],cal_min[2],cal_max[2];
 int32_t smooth[2],drift[2],cal_sum[2];
} nudge_state_t;
void nudge_reset(nudge_state_t *s,uint8_t enabled);
void nudge_tick(nudge_state_t *s,const nudge_cfg_t *cfg,uint16_t now,nudge_read_t rd,nudge_write_t wr);
uint8_t nudge_calibrate(nudge_state_t *s);
uint8_t nudge_detect(uint8_t address,uint8_t id);
uint8_t nudge_setup(uint8_t type,uint8_t addr,uint8_t rate,nudge_write_t wr);
void nudge_decode(uint8_t type,const uint8_t b[6],int16_t xy[2]);
void nudge_sample(nudge_state_t *s,const nudge_cfg_t *cfg,const int16_t xy[2]);
#endif
