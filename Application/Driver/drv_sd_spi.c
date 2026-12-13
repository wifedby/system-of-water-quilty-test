#include "drv_sd_spi.h"

#include "main.h"
#include "spi.h"

#include <string.h>

#define SD_SPI_TIMEOUT_MS            500U
#define SD_SPI_INIT_TIMEOUT_MS      2000U
#define SD_SPI_TOKEN_TIMEOUT_MS      300U
#define SD_SPI_SECTOR_SIZE           512U

#define SD_TYPE_MMC                  0x01U
#define SD_TYPE_SD1                  0x02U
#define SD_TYPE_SD2                  0x04U
#define SD_TYPE_BLOCK_ADDRESS        0x08U

#define SD_CMD0                      0U
#define SD_CMD1                      1U
#define SD_CMD8                      8U
#define SD_CMD9                      9U
#define SD_CMD12                    12U
#define SD_CMD16                    16U
#define SD_CMD17                    17U
#define SD_CMD18                    18U
#define SD_CMD24                    24U
#define SD_CMD25                    25U
#define SD_CMD55                    55U
#define SD_CMD58                    58U
#define SD_ACMD23              (0x80U + 23U)
#define SD_ACMD41              (0x80U + 41U)

#define SD_TOKEN_DATA_START          0xFEU
#define SD_TOKEN_MULTI_WRITE         0xFCU
#define SD_TOKEN_STOP_TRAN           0xFDU

#define SD_CS_HIGH() \
  HAL_GPIO_WritePin(TF_CS_GPIO_Port, TF_CS_Pin, GPIO_PIN_SET)
#define SD_CS_LOW() \
  HAL_GPIO_WritePin(TF_CS_GPIO_Port, TF_CS_Pin, GPIO_PIN_RESET)

static uint8_t SdCardType;
static uint8_t SdInitialized;
static uint32_t SdSectorCount;
static uint8_t SdDummyTx[32];
static uint8_t SdDummyRx[32];

volatile DrvSdSpiDiagnosticTypeDef DrvSdSpiDiagnostic;

static void DrvSdSpi_SetError(DrvSdSpiErrorTypeDef error)
{
  DrvSdSpiDiagnostic.error = (uint8_t)error;
  DrvSdSpiDiagnostic.hal_error = hspi2.ErrorCode;
}

static uint8_t DrvSdSpi_ExchangeByte(uint8_t value)
{
  uint8_t received;

  received = 0xFFU;
  if (HAL_SPI_TransmitReceive(&hspi2,
                              &value,
                              &received,
                              1U,
                              SD_SPI_TIMEOUT_MS) != HAL_OK)
  {
    DrvSdSpi_SetError(DRV_SD_ERROR_SPI_HAL);
    return 0xFFU;
  }
  return received;
}

static uint8_t DrvSdSpi_ReceiveBytes(uint8_t *buffer, uint16_t length)
{
  uint16_t chunk;

  while (length != 0U)
  {
    chunk = (length > (uint16_t)sizeof(SdDummyTx)) ?
            (uint16_t)sizeof(SdDummyTx) : length;
    if (HAL_SPI_TransmitReceive(&hspi2,
                                SdDummyTx,
                                buffer,
                                chunk,
                                SD_SPI_TIMEOUT_MS) != HAL_OK)
    {
      DrvSdSpi_SetError(DRV_SD_ERROR_SPI_HAL);
      return 0U;
    }
    buffer += chunk;
    length = (uint16_t)(length - chunk);
  }
  return 1U;
}

static uint8_t DrvSdSpi_SendBytes(const uint8_t *buffer, uint16_t length)
{
  uint16_t chunk;

  while (length != 0U)
  {
    chunk = (length > (uint16_t)sizeof(SdDummyRx)) ?
            (uint16_t)sizeof(SdDummyRx) : length;
    if (HAL_SPI_TransmitReceive(&hspi2,
                                (uint8_t *)buffer,
                                SdDummyRx,
                                chunk,
                                SD_SPI_TIMEOUT_MS) != HAL_OK)
    {
      DrvSdSpi_SetError(DRV_SD_ERROR_SPI_HAL);
      return 0U;
    }
    buffer += chunk;
    length = (uint16_t)(length - chunk);
  }
  return 1U;
}

static uint8_t DrvSdSpi_WaitReady(uint32_t timeout_ms)
{
  uint32_t start;

  start = HAL_GetTick();
  do
  {
    if (DrvSdSpi_ExchangeByte(0xFFU) == 0xFFU)
    {
      return 1U;
    }
  } while ((uint32_t)(HAL_GetTick() - start) < timeout_ms);

  return 0U;
}

static void DrvSdSpi_Deselect(void)
{
  SD_CS_HIGH();
  DrvSdSpiDiagnostic.cs_odr_after_high =
      ((TF_CS_GPIO_Port->ODR & TF_CS_Pin) != 0U) ? 1U : 0U;
  DrvSdSpiDiagnostic.cs_idr_after_high =
      ((TF_CS_GPIO_Port->IDR & TF_CS_Pin) != 0U) ? 1U : 0U;
  (void)DrvSdSpi_ExchangeByte(0xFFU);
}

static uint8_t DrvSdSpi_Select(void)
{
  SD_CS_LOW();
  DrvSdSpiDiagnostic.cs_odr_after_low =
      ((TF_CS_GPIO_Port->ODR & TF_CS_Pin) != 0U) ? 1U : 0U;
  DrvSdSpiDiagnostic.cs_idr_after_low =
      ((TF_CS_GPIO_Port->IDR & TF_CS_Pin) != 0U) ? 1U : 0U;
  (void)DrvSdSpi_ExchangeByte(0xFFU);
  if (DrvSdSpi_WaitReady(SD_SPI_TIMEOUT_MS) != 0U)
  {
    return 1U;
  }

  DrvSdSpi_Deselect();
  return 0U;
}

static uint8_t DrvSdSpi_SendCommand(uint8_t command, uint32_t argument)
{
  uint8_t packet[6];
  uint8_t response;
  uint8_t retry;
  uint8_t packet_index;

  DrvSdSpiDiagnostic.last_command = (uint8_t)(command & 0x7FU);

  if ((command & 0x80U) != 0U)
  {
    command &= 0x7FU;
    response = DrvSdSpi_SendCommand(SD_CMD55, 0U);
    if (response > 1U)
    {
      return response;
    }
  }

  DrvSdSpi_Deselect();
  if (DrvSdSpi_Select() == 0U)
  {
    DrvSdSpiDiagnostic.last_r1 = 0xFFU;
    return 0xFFU;
  }

  packet[0] = (uint8_t)(0x40U | command);
  packet[1] = (uint8_t)(argument >> 24U);
  packet[2] = (uint8_t)(argument >> 16U);
  packet[3] = (uint8_t)(argument >> 8U);
  packet[4] = (uint8_t)argument;
  packet[5] = 0x01U;

  if (command == SD_CMD0)
  {
    packet[5] = 0x95U;
  }
  else if (command == SD_CMD8)
  {
    packet[5] = 0x87U;
  }

  for (packet_index = 0U; packet_index < (uint8_t)sizeof(packet);
       ++packet_index)
  {
    DrvSdSpiDiagnostic.last_tx_packet[packet_index] =
        packet[packet_index];
  }

  if (DrvSdSpi_SendBytes(packet, sizeof(packet)) == 0U)
  {
    DrvSdSpiDiagnostic.last_r1 = 0xFFU;
    return 0xFFU;
  }

  if (command == SD_CMD12)
  {
    (void)DrvSdSpi_ExchangeByte(0xFFU);
  }

  retry = 10U;
  do
  {
    response = DrvSdSpi_ExchangeByte(0xFFU);
  } while (((response & 0x80U) != 0U) && (--retry != 0U));

  DrvSdSpiDiagnostic.last_command = command;
  DrvSdSpiDiagnostic.last_r1 = response;

  return response;
}

static uint8_t DrvSdSpi_ReceiveDataBlock(uint8_t *buffer, uint16_t length)
{
  uint32_t start;
  uint8_t token;

  start = HAL_GetTick();
  do
  {
    token = DrvSdSpi_ExchangeByte(0xFFU);
    if (token == SD_TOKEN_DATA_START)
    {
      break;
    }
  } while ((uint32_t)(HAL_GetTick() - start) < SD_SPI_TOKEN_TIMEOUT_MS);

  if (token != SD_TOKEN_DATA_START)
  {
    return 0U;
  }

  if (DrvSdSpi_ReceiveBytes(buffer, length) == 0U)
  {
    return 0U;
  }

  (void)DrvSdSpi_ExchangeByte(0xFFU);
  (void)DrvSdSpi_ExchangeByte(0xFFU);
  return 1U;
}

static uint8_t DrvSdSpi_TransmitDataBlock(const uint8_t *buffer,
                                          uint8_t token)
{
  uint8_t response;

  if (DrvSdSpi_WaitReady(SD_SPI_TIMEOUT_MS) == 0U)
  {
    return 0U;
  }

  (void)DrvSdSpi_ExchangeByte(token);
  if (token == SD_TOKEN_STOP_TRAN)
  {
    return DrvSdSpi_WaitReady(SD_SPI_TIMEOUT_MS);
  }

  if (DrvSdSpi_SendBytes(buffer, SD_SPI_SECTOR_SIZE) == 0U)
  {
    return 0U;
  }
  (void)DrvSdSpi_ExchangeByte(0xFFU);
  (void)DrvSdSpi_ExchangeByte(0xFFU);

  response = DrvSdSpi_ExchangeByte(0xFFU);
  if ((response & 0x1FU) != 0x05U)
  {
    return 0U;
  }

  return DrvSdSpi_WaitReady(SD_SPI_TIMEOUT_MS);
}

static void DrvSdSpi_SetPrescaler(uint32_t prescaler)
{
  uint32_t start;

  SD_CS_HIGH();
  start = HAL_GetTick();
  while ((__HAL_SPI_GET_FLAG(&hspi2, SPI_FLAG_BSY) != RESET) &&
         ((uint32_t)(HAL_GetTick() - start) < SD_SPI_TIMEOUT_MS))
  {
  }

  __HAL_SPI_DISABLE(&hspi2);
  MODIFY_REG(hspi2.Instance->CR1, SPI_CR1_BR, prescaler);
  hspi2.Init.BaudRatePrescaler = prescaler;
  __HAL_SPI_ENABLE(&hspi2);
}

static uint32_t DrvSdSpi_ReadSectorCount(void)
{
  uint8_t csd[16];
  uint8_t shift;
  uint32_t size;

  size = 0U;
  if ((DrvSdSpi_SendCommand(SD_CMD9, 0U) == 0U) &&
      (DrvSdSpi_ReceiveDataBlock(csd, sizeof(csd)) != 0U))
  {
    if ((csd[0] >> 6U) == 1U)
    {
      size = (uint32_t)csd[9] |
             ((uint32_t)csd[8] << 8U) |
             ((uint32_t)(csd[7] & 0x3FU) << 16U);
      size = (size + 1U) << 10U;
    }
    else
    {
      shift = (uint8_t)((csd[5] & 0x0FU) +
                        ((csd[10] & 0x80U) >> 7U) +
                        ((csd[9] & 0x03U) << 1U) + 2U);
      size = (uint32_t)(csd[8] >> 6U) |
             ((uint32_t)csd[7] << 2U) |
             ((uint32_t)(csd[6] & 0x03U) << 10U);
      size = (size + 1U) << (shift - 9U);
    }
  }
  DrvSdSpi_Deselect();
  return size;
}

int32_t DrvSdSpi_Init(void)
{
  uint8_t card_type;
  uint8_t command;
  uint8_t response;
  uint8_t ocr[4];
  uint8_t index;
  uint32_t start;
  uint32_t attempt_count;

  attempt_count = DrvSdSpiDiagnostic.attempt_count + 1U;
  SdInitialized = 0U;
  SdCardType = 0U;
  SdSectorCount = 0U;
  memset((void *)&DrvSdSpiDiagnostic, 0, sizeof(DrvSdSpiDiagnostic));
  DrvSdSpiDiagnostic.last_r1 = 0xFFU;
  DrvSdSpiDiagnostic.attempt_count = attempt_count;
  memset(SdDummyTx, 0xFF, sizeof(SdDummyTx));
  memset(SdDummyRx, 0xFF, sizeof(SdDummyRx));

  DrvSdSpiDiagnostic.stage = DRV_SD_STAGE_POWER_CLOCKS;
  DrvSdSpi_SetPrescaler(SPI_BAUDRATEPRESCALER_256);
  SD_CS_HIGH();
  HAL_Delay(10U);
  for (index = 0U; index < 10U; ++index)
  {
    (void)DrvSdSpi_ExchangeByte(0xFFU);
  }

  card_type = 0U;
  DrvSdSpiDiagnostic.stage = DRV_SD_STAGE_CMD0;
  start = HAL_GetTick();
  do
  {
    response = DrvSdSpi_SendCommand(SD_CMD0, 0U);
  } while ((response != 1U) &&
           ((uint32_t)(HAL_GetTick() - start) < SD_SPI_INIT_TIMEOUT_MS));

  if (response == 1U)
  {
    DrvSdSpiDiagnostic.stage = DRV_SD_STAGE_CMD8;
    response = DrvSdSpi_SendCommand(SD_CMD8, 0x1AAU);
    if (response == 1U)
    {
      for (index = 0U; index < 4U; ++index)
      {
        ocr[index] = DrvSdSpi_ExchangeByte(0xFFU);
        DrvSdSpiDiagnostic.ocr[index] = ocr[index];
      }
      if ((ocr[2] == 0x01U) && (ocr[3] == 0xAAU))
      {
        DrvSdSpiDiagnostic.stage = DRV_SD_STAGE_ACMD41;
        start = HAL_GetTick();
        do
        {
          response = DrvSdSpi_SendCommand(SD_ACMD41, 0x40000000UL);
        } while ((response != 0U) &&
                 ((uint32_t)(HAL_GetTick() - start) <
                  SD_SPI_INIT_TIMEOUT_MS));

        if (response == 0U)
        {
          DrvSdSpiDiagnostic.stage = DRV_SD_STAGE_CMD58;
          response = DrvSdSpi_SendCommand(SD_CMD58, 0U);
          if (response == 0U)
          {
            for (index = 0U; index < 4U; ++index)
            {
              ocr[index] = DrvSdSpi_ExchangeByte(0xFFU);
              DrvSdSpiDiagnostic.ocr[index] = ocr[index];
            }
            card_type = (uint8_t)(SD_TYPE_SD2 |
                        (((ocr[0] & 0x40U) != 0U) ?
                         SD_TYPE_BLOCK_ADDRESS : 0U));
          }
          else
          {
            DrvSdSpi_SetError(DRV_SD_ERROR_CMD58_RESPONSE);
          }
        }
        else
        {
          DrvSdSpi_SetError(DRV_SD_ERROR_ACMD41_TIMEOUT);
        }
      }
      else
      {
        DrvSdSpi_SetError(DRV_SD_ERROR_CMD8_PATTERN);
      }
    }
    else if ((response & 0x04U) != 0U)
    {
      if (DrvSdSpi_SendCommand(SD_ACMD41, 0U) <= 1U)
      {
        card_type = SD_TYPE_SD1;
        command = SD_ACMD41;
      }
      else
      {
        card_type = SD_TYPE_MMC;
        command = SD_CMD1;
      }

      start = HAL_GetTick();
      do
      {
        response = DrvSdSpi_SendCommand(command, 0U);
      } while ((response != 0U) &&
               ((uint32_t)(HAL_GetTick() - start) <
                SD_SPI_INIT_TIMEOUT_MS));

      if ((response != 0U) ||
          (DrvSdSpi_SendCommand(SD_CMD16, SD_SPI_SECTOR_SIZE) != 0U))
      {
        card_type = 0U;
        DrvSdSpi_SetError(DRV_SD_ERROR_LEGACY_INIT);
      }
    }
    else
    {
      DrvSdSpi_SetError(DRV_SD_ERROR_CMD8_RESPONSE);
    }
  }
  else
  {
    DrvSdSpi_SetError(DRV_SD_ERROR_CMD0_TIMEOUT);
  }

  SdCardType = card_type;
  if (card_type != 0U)
  {
    DrvSdSpiDiagnostic.stage = DRV_SD_STAGE_CSD;
    SdSectorCount = DrvSdSpi_ReadSectorCount();
    if (SdSectorCount == 0U)
    {
      DrvSdSpi_SetError(DRV_SD_ERROR_CSD);
    }
    SdInitialized = 1U;
    DrvSdSpi_Deselect();
    DrvSdSpi_SetPrescaler(SPI_BAUDRATEPRESCALER_8);
    DrvSdSpiDiagnostic.stage = DRV_SD_STAGE_READY;
    return DRV_SD_SPI_OK;
  }

  DrvSdSpi_Deselect();
  return DRV_SD_SPI_ERROR;
}

int32_t DrvSdSpi_IsReady(void)
{
  return (SdInitialized != 0U) ? DRV_SD_SPI_OK : DRV_SD_SPI_ERROR;
}

int32_t DrvSdSpi_ReadBlocks(uint8_t *buffer,
                            uint32_t sector,
                            uint32_t count)
{
  uint32_t remaining;

  DrvSdSpiDiagnostic.stage = DRV_SD_STAGE_READ;

  if ((SdInitialized == 0U) || (buffer == NULL) || (count == 0U))
  {
    return DRV_SD_SPI_ERROR;
  }

  if ((SdCardType & SD_TYPE_BLOCK_ADDRESS) == 0U)
  {
    sector *= SD_SPI_SECTOR_SIZE;
  }

  remaining = count;
  if (count == 1U)
  {
    if ((DrvSdSpi_SendCommand(SD_CMD17, sector) == 0U) &&
        (DrvSdSpi_ReceiveDataBlock(buffer, SD_SPI_SECTOR_SIZE) != 0U))
    {
      remaining = 0U;
    }
  }
  else if (DrvSdSpi_SendCommand(SD_CMD18, sector) == 0U)
  {
    do
    {
      if (DrvSdSpi_ReceiveDataBlock(buffer, SD_SPI_SECTOR_SIZE) == 0U)
      {
        break;
      }
      buffer += SD_SPI_SECTOR_SIZE;
      --remaining;
    } while (remaining != 0U);
    (void)DrvSdSpi_SendCommand(SD_CMD12, 0U);
  }

  DrvSdSpi_Deselect();
  if (remaining != 0U)
  {
    SdInitialized = 0U;
    DrvSdSpi_SetError(DRV_SD_ERROR_READ);
    return DRV_SD_SPI_ERROR;
  }
  DrvSdSpiDiagnostic.stage = DRV_SD_STAGE_READY;
  return DRV_SD_SPI_OK;
}

int32_t DrvSdSpi_WriteBlocks(const uint8_t *buffer,
                             uint32_t sector,
                             uint32_t count)
{
  uint32_t remaining;

  DrvSdSpiDiagnostic.stage = DRV_SD_STAGE_WRITE;

  if ((SdInitialized == 0U) || (buffer == NULL) || (count == 0U))
  {
    return DRV_SD_SPI_ERROR;
  }

  if ((SdCardType & SD_TYPE_BLOCK_ADDRESS) == 0U)
  {
    sector *= SD_SPI_SECTOR_SIZE;
  }

  remaining = count;
  if (count == 1U)
  {
    if ((DrvSdSpi_SendCommand(SD_CMD24, sector) == 0U) &&
        (DrvSdSpi_TransmitDataBlock(buffer, SD_TOKEN_DATA_START) != 0U))
    {
      remaining = 0U;
    }
  }
  else
  {
    if ((SdCardType & (SD_TYPE_SD1 | SD_TYPE_SD2)) != 0U)
    {
      (void)DrvSdSpi_SendCommand(SD_ACMD23, count);
    }
    if (DrvSdSpi_SendCommand(SD_CMD25, sector) == 0U)
    {
      do
      {
        if (DrvSdSpi_TransmitDataBlock(buffer,
                                       SD_TOKEN_MULTI_WRITE) == 0U)
        {
          break;
        }
        buffer += SD_SPI_SECTOR_SIZE;
        --remaining;
      } while (remaining != 0U);
      if (DrvSdSpi_TransmitDataBlock(NULL, SD_TOKEN_STOP_TRAN) == 0U)
      {
        remaining = 1U;
      }
    }
  }

  DrvSdSpi_Deselect();
  if (remaining != 0U)
  {
    SdInitialized = 0U;
    DrvSdSpi_SetError(DRV_SD_ERROR_WRITE);
    return DRV_SD_SPI_ERROR;
  }
  DrvSdSpiDiagnostic.stage = DRV_SD_STAGE_READY;
  return DRV_SD_SPI_OK;
}

int32_t DrvSdSpi_Sync(void)
{
  uint8_t ready;

  DrvSdSpiDiagnostic.stage = DRV_SD_STAGE_SYNC;

  if (SdInitialized == 0U)
  {
    return DRV_SD_SPI_ERROR;
  }

  ready = DrvSdSpi_Select();
  if (ready != 0U)
  {
    ready = DrvSdSpi_WaitReady(SD_SPI_TIMEOUT_MS);
  }
  DrvSdSpi_Deselect();
  if (ready == 0U)
  {
    DrvSdSpi_SetError(DRV_SD_ERROR_SYNC);
  }
  else
  {
    DrvSdSpiDiagnostic.stage = DRV_SD_STAGE_READY;
  }
  return (ready != 0U) ? DRV_SD_SPI_OK : DRV_SD_SPI_ERROR;
}

uint32_t DrvSdSpi_GetSectorCount(void)
{
  return SdSectorCount;
}

uint32_t DrvSdSpi_GetEraseBlockSize(void)
{
  /* One sector is safe for FatFs alignment when detailed erase geometry is
     not available from the card-specific SD status register. */
  return 1U;
}


