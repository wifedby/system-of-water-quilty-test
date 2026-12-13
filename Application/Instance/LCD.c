#include "LCD.h"
#include "LCD_Init.h"
#include "lcdfront.h"

#include <stddef.h>

void LCD_DeviceInit(void)
{
  LCD_Init();
}

static uint8_t LCD_GetGlyphIndex(uint8_t character)
{
  if (character == ' ')
  {
    return 0U;
  }
  if ((character >= '0') && (character <= '9'))
  {
    return (uint8_t)(character - '0' + 1U);
  }
  if ((character >= 'a') && (character <= 'z'))
  {
    character = (uint8_t)(character - 'a' + 'A');
  }
  if ((character >= 'A') && (character <= 'Z'))
  {
    return (uint8_t)(character - 'A' + 11U);
  }
  if (character == '.')
  {
    return 38U;
  }
  if (character == '/')
  {
    return 39U;
  }
  if (character == '-')
  {
    return 40U;
  }
  if (character == ':')
  {
    return 41U;
  }
  return 37U;
}

void LCD_Fill(uint16_t xsta, uint16_t ysta,
              uint16_t xend, uint16_t yend, uint16_t color)
{
  uint8_t color_buffer[128];
  uint32_t pixels;
  uint16_t chunk_pixels;
  uint16_t i;

  if ((xsta >= LCD_W) || (ysta >= LCD_H) ||
      (xend <= xsta) || (yend <= ysta))
  {
    return;
  }
  if (xend > LCD_W)
  {
    xend = LCD_W;
  }
  if (yend > LCD_H)
  {
    yend = LCD_H;
  }

  for (i = 0U; i < sizeof(color_buffer); i += 2U)
  {
    color_buffer[i] = (uint8_t)(color >> 8);
    color_buffer[i + 1U] = (uint8_t)color;
  }

  LCD_Address_Set(xsta, ysta, (uint16_t)(xend - 1U), (uint16_t)(yend - 1U));
  pixels = (uint32_t)(xend - xsta) * (uint32_t)(yend - ysta);
  while (pixels != 0U)
  {
    chunk_pixels = (pixels > 64U) ? 64U : (uint16_t)pixels;
    LCD_Writ_Bus(color_buffer, (uint16_t)(chunk_pixels * 2U));
    pixels -= chunk_pixels;
  }
}

void LCD_DrawPoint(uint16_t x, uint16_t y, uint16_t color)
{
  if ((x >= LCD_W) || (y >= LCD_H))
  {
    return;
  }
  LCD_Address_Set(x, y, x, y);
  LCD_WR_DATA(color);
}

void LCD_ShowChar(uint16_t x, uint16_t y, uint8_t character,
                  uint16_t foreground, uint16_t background,
                  uint8_t sizey, uint8_t mode)
{
  static uint8_t character_buffer[12U * 14U * 2U];
  uint16_t pixel_index;
  uint16_t color;
  uint8_t scale;
  uint8_t glyph_index;
  uint8_t row;
  uint8_t column;
  uint8_t repeat_x;
  uint8_t repeat_y;

  scale = (sizey <= 8U) ? 1U : 2U;
  if (((uint32_t)x + 6U * scale > LCD_W) ||
      ((uint32_t)y + 7U * scale > LCD_H))
  {
    return;
  }

  glyph_index = LCD_GetGlyphIndex(character);
  if (mode != 0U)
  {
    for (row = 0U; row < 7U; ++row)
    {
      for (column = 0U; column < 5U; ++column)
      {
        if ((LCD_ASCII_5X7[glyph_index][row] & (1U << column)) != 0U)
        {
          for (repeat_y = 0U; repeat_y < scale; ++repeat_y)
          {
            for (repeat_x = 0U; repeat_x < scale; ++repeat_x)
            {
              LCD_DrawPoint((uint16_t)(x + column * scale + repeat_x),
                            (uint16_t)(y + row * scale + repeat_y),
                            foreground);
            }
          }
        }
      }
    }
    return;
  }

  pixel_index = 0U;
  for (row = 0U; row < 7U; ++row)
  {
    for (repeat_y = 0U; repeat_y < scale; ++repeat_y)
    {
      for (column = 0U; column < 6U; ++column)
      {
        color = ((column < 5U) &&
                 ((LCD_ASCII_5X7[glyph_index][row] & (1U << column)) != 0U))
                  ? foreground : background;
        for (repeat_x = 0U; repeat_x < scale; ++repeat_x)
        {
          character_buffer[pixel_index++] = (uint8_t)(color >> 8);
          character_buffer[pixel_index++] = (uint8_t)color;
        }
      }
    }
  }

  LCD_Address_Set(x, y,
                  (uint16_t)(x + 6U * scale - 1U),
                  (uint16_t)(y + 7U * scale - 1U));
  LCD_Writ_Bus(character_buffer, pixel_index);
}

void LCD_ShowString(uint16_t x, uint16_t y, const uint8_t *text,
                    uint16_t foreground, uint16_t background,
                    uint8_t sizey, uint8_t mode)
{
  uint16_t start_x;
  uint8_t scale;

  if (text == NULL)
  {
    return;
  }

  start_x = x;
  scale = (sizey <= 8U) ? 1U : 2U;
  while (*text != '\0')
  {
    if (*text == '\n')
    {
      x = start_x;
      y = (uint16_t)(y + 8U * scale);
    }
    else
    {
      LCD_ShowChar(x, y, *text, foreground, background, sizey, mode);
      x = (uint16_t)(x + 6U * scale);
    }
    ++text;
  }
}
