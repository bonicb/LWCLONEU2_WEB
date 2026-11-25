#ifndef MOCK_EEPROM_H
#define MOCK_EEPROM_H
#include <stdint.h>
#include <stddef.h>
void eeprom_read_block(void *,const void *,size_t);
uint8_t eeprom_read_byte(const uint8_t *);
void eeprom_update_byte(uint8_t *,uint8_t);
#define eeprom_is_ready() 1
#endif
