#ifndef __LCD_H
#define __LCD_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#define LCD_W 240U
#define LCD_H 320U

#define WHITE    0xFFFFU
#define BLACK    0x0000U
#define BLUE     0x001FU
#define RED      0xF800U
#define MAGENTA  0xF81FU
#define GREEN    0x07E0U
#define CYAN     0x07FFU
#define YELLOW   0xFFE0U
#define NAVY     0x000FU

/* Initializes the display instance through the Driver layer. */
void LCD_DeviceInit(void);
void LCD_Fill(uint16_t xsta, uint16_t ysta,
              uint16_t xend, uint16_t yend, uint16_t color);
void LCD_DrawPoint(uint16_t x, uint16_t y, uint16_t color);
void LCD_ShowChar(uint16_t x, uint16_t y, uint8_t character,
                  uint16_t foreground, uint16_t background,
                  uint8_t sizey, uint8_t mode);
void LCD_ShowString(uint16_t x, uint16_t y, const uint8_t *text,
                    uint16_t foreground, uint16_t background,
                    uint8_t sizey, uint8_t mode);

#ifdef __cplusplus
}
#endif

#endif /* __LCD_H */
