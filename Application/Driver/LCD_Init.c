#include "LCD_Init.h"
#include "spi.h"

#define LCD_SPI_TIMEOUT 1000U

#define LCD_CS_Clr()  HAL_GPIO_WritePin(LCD_CS_GPIO_Port, LCD_CS_Pin, GPIO_PIN_RESET)
#define LCD_CS_Set()  HAL_GPIO_WritePin(LCD_CS_GPIO_Port, LCD_CS_Pin, GPIO_PIN_SET)
#define LCD_DC_Clr()  HAL_GPIO_WritePin(LCD_DC_GPIO_Port, LCD_DC_Pin, GPIO_PIN_RESET)
#define LCD_DC_Set()  HAL_GPIO_WritePin(LCD_DC_GPIO_Port, LCD_DC_Pin, GPIO_PIN_SET)
#define LCD_RES_Clr() HAL_GPIO_WritePin(LCD_RST_GPIO_Port, LCD_RST_Pin, GPIO_PIN_RESET)
#define LCD_RES_Set() HAL_GPIO_WritePin(LCD_RST_GPIO_Port, LCD_RST_Pin, GPIO_PIN_SET)
#define LCD_BLK_Clr() HAL_GPIO_WritePin(LCD_PWR_GPIO_Port, LCD_PWR_Pin, GPIO_PIN_RESET)
#define LCD_BLK_Set() HAL_GPIO_WritePin(LCD_PWR_GPIO_Port, LCD_PWR_Pin, GPIO_PIN_SET)

void LCD_Writ_Bus(const uint8_t *data, uint16_t size)
{
  LCD_CS_Clr();
  if (HAL_SPI_Transmit(&hspi3, (uint8_t *)data, size, LCD_SPI_TIMEOUT) != HAL_OK)
  {
    LCD_CS_Set();
    Error_Handler();
  }
  LCD_CS_Set();
}

void LCD_WR_DATA8(uint8_t data)
{
  LCD_DC_Set();
  LCD_Writ_Bus(&data, 1U);
}

void LCD_WR_DATA(uint16_t data)
{
  uint8_t bytes[2];

  bytes[0] = (uint8_t)(data >> 8);
  bytes[1] = (uint8_t)data;
  LCD_DC_Set();
  LCD_Writ_Bus(bytes, 2U);
}

void LCD_WR_REG(uint8_t data)
{
  LCD_DC_Clr();
  LCD_Writ_Bus(&data, 1U);
  LCD_DC_Set();
}

void LCD_Address_Set(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2)
{
  LCD_WR_REG(0x2AU);
  LCD_WR_DATA(x1);
  LCD_WR_DATA(x2);

  LCD_WR_REG(0x2BU);
  LCD_WR_DATA(y1);
  LCD_WR_DATA(y2);

  LCD_WR_REG(0x2CU);
}

void LCD_Init(void)
{
  static const uint8_t gamma_positive[] =
    {0xD0,0x08,0x0E,0x09,0x09,0x05,0x31,0x33,0x48,0x17,0x14,0x15,0x31,0x34};
  static const uint8_t gamma_negative[] =
    {0xD0,0x08,0x0E,0x09,0x09,0x15,0x31,0x33,0x48,0x17,0x14,0x15,0x31,0x34};

  LCD_CS_Set();
  LCD_DC_Set();
  LCD_BLK_Clr();

  LCD_RES_Set();
  HAL_Delay(10U);
  LCD_RES_Clr();
  HAL_Delay(100U);
  LCD_RES_Set();
  HAL_Delay(120U);

  /* Software reset: all display modes return to their reset state. */
  LCD_WR_REG(0x01U);
  HAL_Delay(150U);

  /* Sleep Out: the manual requires at least 120 ms before normal use. */
  LCD_WR_REG(0x11U);
  HAL_Delay(120U);

  LCD_WR_REG(0x36U);
  LCD_WR_DATA8(0x00U);

  LCD_WR_REG(0x3AU);
  /* COLMOD=0x55 selects 16-bit/pixel RGB565 for the MCU interface. */
  LCD_WR_DATA8(0x55U);

  LCD_WR_REG(0xB2U);
  LCD_WR_DATA8(0x0CU);
  LCD_WR_DATA8(0x0CU);
  LCD_WR_DATA8(0x00U);
  LCD_WR_DATA8(0x33U);
  LCD_WR_DATA8(0x33U);

  LCD_WR_REG(0xB7U);
  LCD_WR_DATA8(0x35U);

  LCD_WR_REG(0xBBU);
  LCD_WR_DATA8(0x32U);

  LCD_WR_REG(0xC2U);
  LCD_WR_DATA8(0x01U);

  LCD_WR_REG(0xC3U);
  LCD_WR_DATA8(0x15U);

  LCD_WR_REG(0xC4U);
  LCD_WR_DATA8(0x20U);

  LCD_WR_REG(0xC6U);
  LCD_WR_DATA8(0x0FU);

  LCD_WR_REG(0xD0U);
  LCD_WR_DATA8(0xA4U);
  LCD_WR_DATA8(0xA1U);

  LCD_WR_REG(0xE0U);
  LCD_DC_Set();
  LCD_Writ_Bus(gamma_positive, sizeof(gamma_positive));

  LCD_WR_REG(0xE1U);
  LCD_DC_Set();
  LCD_Writ_Bus(gamma_negative, sizeof(gamma_negative));

  LCD_WR_REG(0x21U);

  /* Normal display mode, then enable frame-memory output. */
  LCD_WR_REG(0x13U);
  HAL_Delay(10U);
  LCD_WR_REG(0x29U);
  HAL_Delay(20U);

  LCD_BLK_Set();
}
