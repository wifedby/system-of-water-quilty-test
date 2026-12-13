#ifndef DRV_SD_SPI_H
#define DRV_SD_SPI_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#define DRV_SD_SPI_OK       0
#define DRV_SD_SPI_ERROR   -1

typedef enum
{
  DRV_SD_ERROR_NONE = 0,
  DRV_SD_ERROR_SPI_HAL,
  DRV_SD_ERROR_CMD0_TIMEOUT,
  DRV_SD_ERROR_CMD8_RESPONSE,
  DRV_SD_ERROR_CMD8_PATTERN,
  DRV_SD_ERROR_ACMD41_TIMEOUT,
  DRV_SD_ERROR_CMD58_RESPONSE,
  DRV_SD_ERROR_LEGACY_INIT,
  DRV_SD_ERROR_CSD,
  DRV_SD_ERROR_READ,
  DRV_SD_ERROR_WRITE,
  DRV_SD_ERROR_SYNC
} DrvSdSpiErrorTypeDef;

typedef enum
{
  DRV_SD_STAGE_IDLE = 0,
  DRV_SD_STAGE_POWER_CLOCKS,
  DRV_SD_STAGE_CMD0,
  DRV_SD_STAGE_CMD8,
  DRV_SD_STAGE_ACMD41,
  DRV_SD_STAGE_CMD58,
  DRV_SD_STAGE_CSD,
  DRV_SD_STAGE_READY,
  DRV_SD_STAGE_READ,
  DRV_SD_STAGE_WRITE,
  DRV_SD_STAGE_SYNC
} DrvSdSpiStageTypeDef;

typedef struct
{
  uint8_t stage;
  uint8_t error;
  uint8_t last_command;
  uint8_t last_r1;
  uint8_t last_tx_packet[6];
  uint8_t ocr[4];
  uint8_t cs_odr_after_low;
  uint8_t cs_idr_after_low;
  uint8_t cs_odr_after_high;
  uint8_t cs_idr_after_high;
  uint32_t hal_error;
  uint32_t attempt_count;
} DrvSdSpiDiagnosticTypeDef;

extern volatile DrvSdSpiDiagnosticTypeDef DrvSdSpiDiagnostic;

int32_t DrvSdSpi_Init(void);
int32_t DrvSdSpi_IsReady(void);
int32_t DrvSdSpi_ReadBlocks(uint8_t *buffer,
                            uint32_t sector,
                            uint32_t count);
int32_t DrvSdSpi_WriteBlocks(const uint8_t *buffer,
                             uint32_t sector,
                             uint32_t count);
int32_t DrvSdSpi_Sync(void);
uint32_t DrvSdSpi_GetSectorCount(void);
uint32_t DrvSdSpi_GetEraseBlockSize(void);

#ifdef __cplusplus
}
#endif

#endif /* DRV_SD_SPI_H */
