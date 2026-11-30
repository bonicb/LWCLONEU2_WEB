#ifndef RUNTIME_H
#define RUNTIME_H
#include <stdint.h>
#define CFG_FRAME 12
#define CFG_MAGIC 0xC9
#define LWC_PROTOCOL 10
#define LWC_RELEASE 61
#define LINK_TIMEOUT 500
#define LINK_INTERVAL 100
#define CFG_SIZE 1425
#define V8_CFG_SIZE 1393
#define V5_CFG_SIZE 1380
#define V3_CFG_SIZE 1296
#define PIN_COUNT 68
#define OUT_COUNT 32
/* 1393-byte protocol-8 prefix followed by 32 physical GPIO indices. */
typedef struct __attribute__((packed)) {uint8_t type; uint16_t value;} action_t;
typedef struct __attribute__((packed)) {uint8_t mode,device,axis,reverse; action_t normal,shifted; uint16_t minimum,center,maximum,deadzone;} pin_cfg_t;
typedef struct __attribute__((packed)) {uint8_t flags,timeout;} out_cfg_t;
typedef struct __attribute__((packed)) {uint8_t sensor,rate,orientation,smoothing;uint16_t gain,deadzone;int16_t offset_x,offset_y;uint8_t drift;} nudge_cfg_t;
typedef struct __attribute__((packed)) {uint8_t mask,shift,night,night_toggle,tilt,tilt_joy,tilt_x,tilt_y; pin_cfg_t pins[PIN_COUNT]; out_cfg_t out[32]; uint8_t debounce_ms[PIN_COUNT], smoothing[16]; nudge_cfg_t nudge;uint8_t output_pin[OUT_COUNT];} config_t;
typedef char config_size_check[sizeof(config_t)==CFG_SIZE?1:-1];
enum { C_INFO=1,C_READ,C_BEGIN,C_WRITE,C_COMMIT,C_INPUTS,C_ADC,C_OUTPUTS,C_TEST,C_STOP,C_ID_GET,C_ID_SET,C_USB_STATE,C_MASK_SET,C_HEARTBEAT,C_IDENTITY,C_PROVISION,C_IDENTIFY,C_LINK,C_DIAG,C_ARM,C_MAINT,C_ROLLBACK,C_NAME_READ,C_NAME_WRITE,C_NAME_COMMIT,C_JOYSTICK,C_NUDGE,C_NUDGE_CAL };
enum { S_OK=0,S_INVALID=1,S_STATE=2,S_RANGE=3,S_BUSY=4,S_CRC=5 };
#define O_PWM 1
#define O_POSITIVE 2
#define O_NOISY 4
#define O_INPUT 8
#define B_NORMAL 255
#define B_TOGGLE 0
#define B_PULSE 1
#define B_TURBO 2
#define B_LONG 3
#define B_DOUBLE 4
#define B_ENCODER 5
#define B_PARTNER 6
void cfg_legacy_inputs(config_t *c);
#define LED_ENABLED 32
#define EXTRA_START 36
#define OLD_CFG_SIZE 720
uint8_t cfg_output(const config_t *c,uint8_t channel);
uint8_t cfg_input(const config_t *c,uint8_t pin);
void cfg_migrate_v1(config_t *c,const uint8_t *old);
uint16_t cfg_crc(const void *data,uint16_t size);
void nudge_defaults(nudge_cfg_t *n);
void cfg_defaults(config_t *c);
void cfg_default_mapping(config_t *c);
uint8_t cfg_valid(const config_t *c);
uint8_t cfg_valid_legacy(const config_t *c);
void cfg_single_joystick(config_t *c);
int16_t cfg_position(const pin_cfg_t *p,uint16_t raw);
#ifdef __AVR_ATmega2560__
extern config_t active_cfg;
void runtime_init(void);
void runtime_report_ack(uint8_t tag);
void runtime_tick(void);
uint8_t runtime_committing(void);
void runtime_heartbeat(const uint8_t *q,uint8_t *r);
extern uint8_t reset_cause;
uint8_t runtime_link_alive(void);
uint8_t runtime_outputs_allowed(void);
void runtime_request(const uint8_t *q,uint8_t *r);
uint8_t runtime_report(uint8_t *data);
void outputs_apply(void);
void outputs_stop(void);
void outputs_test(uint8_t channel,uint8_t level,uint16_t duration);
void outputs_tick(void);
uint32_t outputs_status(void);
extern uint32_t input_outputs;
extern uint8_t night_active;
#endif
#endif
