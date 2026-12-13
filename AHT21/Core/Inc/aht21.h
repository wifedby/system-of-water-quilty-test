#ifndef __AHT21_H__
#define __AHT21_H__
#include "stdio.h"
#include  "stdint.h"
#include "iic_hal.h"



/* ============================================================
 *  AHT21 设备地址与命令定义
 * ============================================================ */
#define AHT21_DEV_ADDR             0x38    // 7位设备地址

#define AHT21_CMD_TRIG_MEAS        0xAC    // 触发测量命令
#define AHT21_PARAM_MEAS_0         0x33    // 触发测量参数1
#define AHT21_PARAM_MEAS_1         0x00    // 触发测量参数2

#define AHT21_REG_INIT_1           0x1B    // 初始化寄存器1
#define AHT21_REG_INIT_2           0x1C    // 初始化寄存器2
#define AHT21_REG_INIT_3           0x1E    // 初始化寄存器3

/* 状态位掩码 */
#define AHT21_STATUS_CAL_MASK      0x18    // 校准状态掩码（Bit[3]=1已校准）
#define AHT21_STATUS_BUSY_BIT      0x80    // 忙闲位（Bit[7]=1设备忙）

/* ============================================================
 *  函数返回状态
 * ============================================================ */
typedef enum {
    AHT21_OK       = 0,    // 正常
    AHT21_ERR_I2C  = 1,    // I2C通信错误（无ACK）
    AHT21_ERR_CRC  = 2,    // CRC校验失败
    AHT21_ERR_BUSY = 3,    // 设备忙超时
    AHT21_ERR_INIT = 4     // 初始化失败
} AHT21_StatusTypeDef;

/* ============================================================
 *  温湿度数据结构体
 * ============================================================ */
typedef struct {
    float temperature;     // 温度，单位 °C
    float humidity;        // 相对湿度，单位 %RH
} AHT21_DataTypeDef;


typedef struct {
	float temp;
	float humi;
}aht21_datatypedef;
/* ============================================================
 *  公开函数
 * ============================================================ */

/**
 * @brief  AHT21 初始化（上电等待+校准检查+必要时初始化寄存器）
 * @param  bus  I2C总线句柄指针
 * @retval AHT21_StatusTypeDef 状态码
 */
AHT21_StatusTypeDef AHT21_Init(iic_bus_t *bus);

/**
 * @brief  读取温湿度数据（触发测量+等待+读取+CRC校验+换算）
 * @param  bus   I2C总线句柄指针
 * @param  data  输出温湿度数据的结构体指针
 * @retval AHT21_StatusTypeDef 状态码
 */
AHT21_StatusTypeDef AHT21_ReadData(iic_bus_t *bus, AHT21_DataTypeDef *data);

/**
 * @brief  读取 AHT21 状态字
 * @param  bus  I2C总线句柄指针
 * @retval 状态字节（通信失败返回 0xFF）
 */
uint8_t AHT21_ReadStatus(iic_bus_t *bus);

#endif /* __AHT21_H */



