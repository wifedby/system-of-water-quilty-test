#include "aht21.h"


/* ============================================================
 *  CRC8 校验 —— 多项式 x⁸ + x⁵ + x⁴（0x31），初始值 0xFF
 *  对应手册：CRC初始值为0xFF, CRC8校验多项式为 CRC[7:0]=1+x⁴+x⁵
 * ============================================================ */
static uint8_t AHT21_CRC8(uint8_t *data, uint8_t len)
{
    uint8_t crc = 0xFF;
    uint8_t i, j;

    for (i = 0; i < len; i++)
    {
        crc ^= data[i];
        for (j = 0; j < 8; j++)
        {
            if (crc & 0x80)
                crc = (crc << 1) ^ 0x31;
            else
                crc = (crc << 1);
        }
    }

    return crc;
}

/* ============================================================
 *  读取状态字
 *  流程：Start → 0x71(读地址) → ACK → 读1字节 → NACK → Stop
 *  AHT21 读操作不需要先写寄存器地址，直接发读地址即可
 * ============================================================ */
uint8_t AHT21_ReadStatus(iic_bus_t *bus)
{
    uint8_t status;

    IICStart(bus);

    /* 发送读地址 0x71（0x38 << 1 | 0x01） */
    IICSendByte(bus, AHT21_DEV_ADDR << 1 | 0x01);
    if (IICWaitAck(bus))   // 非零 = ERROR = 没收到ACK
    {
        IICStop(bus);
        return 0xFF;       // 通信失败
    }

    /* 读取1字节状态字，然后发NACK结束 */
    status = IICReceiveByte(bus);
    IICSendNotAck(bus);

    IICStop(bus);

    return status;
}

/* ============================================================
 *  AHT21 初始化
 *  完整流程（对应手册5.4节第1步）：
 *  1. 上电后等待 ≥100ms
 *  2. 读取状态字
 *  3. 若 (status & 0x18) != 0x18，说明未校准
 *     → 依次初始化 0x1B、0x1C、0x1E 寄存器
 *  4. 再次读取状态字确认校准状态
 * ============================================================ */
AHT21_StatusTypeDef AHT21_Init(iic_bus_t *bus)
{
    uint8_t status;

    /* 上电后等待不少于100ms */
    delay_ms(100);

    /* 读取状态字 */
    status = AHT21_ReadStatus(bus);
    if (status == 0xFF)
    {
        return AHT21_ERR_I2C;   // I2C通信失败，检查硬件连接
    }

    /* 检查校准状态：status & 0x18 == 0x18 表示已校准 */
    if ((status & AHT21_STATUS_CAL_MASK) != AHT21_STATUS_CAL_MASK)
    {
        /* 未校准 → 初始化 0x1B 寄存器 */
        if (IIC_Write_One_Byte(bus, AHT21_DEV_ADDR, AHT21_REG_INIT_1, 0x00) != 0)
        {
            return AHT21_ERR_INIT;
        }
        delay_ms(10);

        /* 初始化 0x1C 寄存器 */
        if (IIC_Write_One_Byte(bus, AHT21_DEV_ADDR, AHT21_REG_INIT_2, 0x00) != 0)
        {
            return AHT21_ERR_INIT;
        }
        delay_ms(10);

        /* 初始化 0x1E 寄存器 */
        if (IIC_Write_One_Byte(bus, AHT21_DEV_ADDR, AHT21_REG_INIT_3, 0x00) != 0)
        {
            return AHT21_ERR_INIT;
        }
        delay_ms(10);

        /* 再次读取状态确认校准成功 */
        status = AHT21_ReadStatus(bus);
        if ((status & AHT21_STATUS_CAL_MASK) != AHT21_STATUS_CAL_MASK)
        {
            return AHT21_ERR_INIT;
        }
    }

    return AHT21_OK;
}

/* ============================================================
 *  读取温湿度数据
 *  完整流程（对应手册5.4节第2~5步）：
 *  1. 发送触发测量命令：0xAC + 0x33 + 0x00
 *  2. 等待 ≥80ms
 *  3. 轮询状态字 Bit[7]，直到为 0（测量完成）
 *  4. 连续读取 7 字节：状态 + 湿度(20bit) + 温度(20bit) + CRC
 *  5. CRC 校验
 *  6. 数据换算
 * ============================================================ */
AHT21_StatusTypeDef AHT21_ReadData(iic_bus_t *bus, AHT21_DataTypeDef *data)
{
    uint8_t buf[7];       // 6字节数据 + 1字节CRC
    uint8_t status;
    uint8_t crc_calc;
    uint32_t raw_hum;     // 湿度原始值（20bit）
    uint32_t raw_temp;    // 温度原始值（20bit）
    uint16_t timeout;
    uint8_t i;
   // uint8_t cmd_param[2]; // 触发测量的参数字节

    if (data == 0)
    {
        return AHT21_ERR_I2C;
    }

    /* ---------- 第1步：发送触发测量命令 ---------- */
    /* 利用 IIC_Write_Multi_Byte 发送 0xAC + 0x33 + 0x00
       reg = 0xAC, buff = {0x33, 0x00}, length = 2
       实际发送序列：0x70 → 0xAC → 0x33 → 0x00 */
//    cmd_param[0] = AHT21_PARAM_MEAS_0;   // 0x33
//    cmd_param[1] = AHT21_PARAM_MEAS_1;   // 0x00
	
	uint8_t cmd_param[2] = {AHT21_PARAM_MEAS_0,AHT21_PARAM_MEAS_1};
	
    if (IIC_Write_Multi_Byte(bus, AHT21_DEV_ADDR,
                             AHT21_CMD_TRIG_MEAS, 2, cmd_param) != 0)
    {
        return AHT21_ERR_I2C;
    }

    /* ---------- 第2步：等待测量完成（≥80ms） ---------- */
    delay_ms(80);

    /* ---------- 第3步：轮询忙闲位 Bit[7] ---------- */
    timeout = 200;   // 最多再等 200ms
    while (timeout--)
    {
        status = AHT21_ReadStatus(bus);
        if (status == 0xFF)
        {
            return AHT21_ERR_I2C;
        }
        if ((status & AHT21_STATUS_BUSY_BIT) == 0)   // Bit[7] = 0 → 空闲/数据就绪
        {
            break;
        }
        delay_ms(1);
    }

    if (timeout == 0)
    {
        return AHT21_ERR_BUSY;   // 超时，设备一直忙
    }

    /* ---------- 第4步：连续读取 7 字节 ----------
     * buf[0] = 状态字节
     * buf[1] = 湿度 [19:12]
     * buf[2] = 湿度 [11:4]
     * buf[3] 高4位 = 湿度 [3:0]，低4位 = 温度 [19:16]
     * buf[4] = 温度 [15:8]
     * buf[5] = 温度 [7:0]
     * buf[6] = CRC
     */
    IICStart(bus);

    /* 发送读地址 */
    IICSendByte(bus, AHT21_DEV_ADDR << 1 | 0x01);
    if (IICWaitAck(bus))
    {
        IICStop(bus);
        return AHT21_ERR_I2C;
    }

    /* 连续读7字节，前6字节发ACK，最后1字节发NACK */
    for (i = 0; i < 7; i++)
    {
        buf[i] = IICReceiveByte(bus);
        if (i < 6)
            IICSendAck(bus);    // 前6字节发ACK，继续读
        else
            IICSendNotAck(bus); // 第7字节（CRC）发NACK，结束读
    }

    IICStop(bus);

    /* ---------- 第5步：CRC 校验（对前6字节做CRC8，与第7字节比较） ---------- */
    crc_calc = AHT21_CRC8(buf, 6);
    if (crc_calc != buf[6])
    {
        return AHT21_ERR_CRC;
    }

    /* ---------- 第6步：数据换算 ---------- */

    /* 湿度：20位数据，分布在 buf[1] + buf[2] + buf[3]高4位
       RH[%] = (S_RH / 2^20) * 100 */
    raw_hum = ((uint32_t)buf[1] << 12)
            | ((uint32_t)buf[2] << 4)
            | ((uint32_t)(buf[3] >> 4) & 0x0F);

    data->humidity = (float)raw_hum / 1048576.0f * 100.0f;

    /* 温度：20位数据，分布在 buf[3]低4位 + buf[4] + buf[5]
       T[°C] = (S_T / 2^20) * 200 - 50 */
    raw_temp = ((uint32_t)(buf[3] & 0x0F) << 16)
             | ((uint32_t)buf[4] << 8)
             |  (uint32_t)buf[5];

    data->temperature = (float)raw_temp / 1048576.0f * 200.0f - 50.0f;

    return AHT21_OK;
}

