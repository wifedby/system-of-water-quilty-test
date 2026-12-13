#ifndef __LCD_INIT_H
#define __LCD_INIT_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

void LCD_Writ_Bus(const uint8_t *data, uint16_t size);
void LCD_WR_REG(uint8_t data);
void LCD_WR_DATA8(uint8_t data);
void LCD_WR_DATA(uint16_t data);
void LCD_Address_Set(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2);
void LCD_Init(void);

#ifdef __cplusplus
}
#endif

#endif /* __LCD_INIT_H */
