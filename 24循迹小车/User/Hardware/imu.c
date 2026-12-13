/**
 ******************************************************************************
 * @file    imu.c
 * @brief   MPU6050: 1kHz 采样, DLPF 44Hz, 陀螺 ±500dps (65.5 LSB/(°/s))
 ******************************************************************************
 */
#include "imu.h"
#include "i2c_soft.h"
#include "params.h"

#define REG_SMPLRT  0x19
#define REG_CONFIG  0x1A
#define REG_GYRO    0x1B
#define REG_GYRO_X  0x43
#define REG_GZ_H    (REG_GYRO_X + 2 * IMU_YAW_AXIS)   /* 航向轴寄存器 */
#define REG_ACCEL_X 0x3B
#define REG_PWR1    0x6B
#define REG_WHOAMI  0x75
#define LSB_PER_DPS 65.5f
#define DEG2RAD     0.01745329f

static SI2C_t  s_bus = { PIN_IMU_PORT, PIN_IMU_SCL, PIN_IMU_SDA, 14 };
static uint8_t s_addr = 0xD0;
static uint8_t s_ok = 0, s_who = 0, s_fail = 0;
static float   s_bias = 0.0f;           /* LSB */
static float   s_bias_sum = 0.0f;
static uint16_t s_bias_n = 0;
static int16_t s_last_raw = 0;

static uint8_t WriteReg(uint8_t reg, uint8_t val)
{
    uint8_t ok;
    SI2C_Start(&s_bus);
    ok  = SI2C_Write(&s_bus, s_addr);
    ok &= SI2C_Write(&s_bus, reg);
    ok &= SI2C_Write(&s_bus, val);
    SI2C_Stop(&s_bus);
    return ok;
}

static uint8_t ReadRegs(uint8_t reg, uint8_t *buf, uint8_t n)
{
    uint8_t i, ok;
    SI2C_Start(&s_bus);
    ok  = SI2C_Write(&s_bus, s_addr);
    ok &= SI2C_Write(&s_bus, reg);
    SI2C_Start(&s_bus);
    ok &= SI2C_Write(&s_bus, (uint8_t)(s_addr | 1));
    if (!ok) { SI2C_Stop(&s_bus); return 0; }
    for (i = 0; i < n; i++) buf[i] = SI2C_Read(&s_bus, (uint8_t)(i + 1 < n));
    SI2C_Stop(&s_bus);
    return 1;
}

uint8_t Imu_Init(void)
{
    uint8_t who = 0;
    volatile uint32_t d;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB | RCC_APB2Periph_GPIOC, ENABLE);
    {
        /* PC13 = MPU INT, 不用, 配成上拉输入防悬空 */
        GPIO_InitTypeDef g = {0};
        g.GPIO_Pin = GPIO_Pin_13; g.GPIO_Mode = GPIO_Mode_IPU; g.GPIO_Speed = GPIO_Speed_2MHz;
        GPIO_Init(GPIOC, &g);
    }
    SI2C_Init(&s_bus);

    if (SI2C_Probe(&s_bus, 0xD0))      s_addr = 0xD0;   /* AD0 = 0 */
    else if (SI2C_Probe(&s_bus, 0xD2)) s_addr = 0xD2;   /* AD0 = 1 */
    else { s_ok = 0; return 0; }

    WriteReg(REG_PWR1, 0x80);                    /* 复位 */
    for (d = 0; d < 400000; d++) { __asm volatile ("nop"); }   /* ~10ms+ */
    WriteReg(REG_PWR1, 0x01);                    /* 退出休眠, 时钟用 X 轴陀螺 PLL */
    WriteReg(REG_SMPLRT, 0x00);
    WriteReg(REG_CONFIG, 0x03);                  /* DLPF 44Hz */
    WriteReg(REG_GYRO, 0x08);                    /* ±500 dps */

    ReadRegs(REG_WHOAMI, &who, 1);
    s_who = who;
    /* 0x68 = MPU6050, 0x70/0x71/0x73 = 6500/9250 等兼容片, 都能用 */
    s_ok = (who != 0x00 && who != 0xFF);
    s_fail = 0;
    return s_ok;
}

uint8_t Imu_Ok(void)     { return s_ok; }
uint8_t Imu_WhoAmI(void) { return s_who; }

/* 一次读 加速度 3 轴 + 陀螺 3 轴 (诊断用, 加速度默认 ±2g = 16384 LSB/g) */
uint8_t Imu_ReadRaw6(int16_t acc[3], int16_t gyr[3])
{
    uint8_t b[14], i;
    if (!s_ok) return 0;
    if (!ReadRegs(REG_ACCEL_X, b, 14)) return 0;
    for (i = 0; i < 3; i++)
    {
        acc[i] = (int16_t)((b[2 * i] << 8) | b[2 * i + 1]);
        gyr[i] = (int16_t)((b[8 + 2 * i] << 8) | b[9 + 2 * i]);
    }
    return 1;
}

static uint8_t ReadGzRaw(int16_t *out)
{
    uint8_t b[2];
    if (!ReadRegs(REG_GZ_H, b, 2)) return 0;
    *out = (int16_t)((b[0] << 8) | b[1]);
    return 1;
}

float Imu_ReadRate(void)
{
    int16_t raw;
    if (!s_ok) return 0.0f;
    if (!ReadGzRaw(&raw))
    {
        if (++s_fail >= 5) s_ok = 0;        /* 连续 5 次失败 -> 认定掉线, 退回编码器 */
        raw = s_last_raw;
    }
    else
    {
        s_fail = 0;
        s_last_raw = raw;
    }
    return ((float)raw - s_bias) / LSB_PER_DPS * DEG2RAD * GYRO_DIR;
}

void Imu_BiasBegin(void) { s_bias_sum = 0.0f; s_bias_n = 0; }

void Imu_BiasFeed(void)
{
    int16_t raw;
    if (s_ok && ReadGzRaw(&raw))
    {
        s_bias_sum += raw;
        s_bias_n++;
        s_last_raw = raw;
    }
}

void Imu_BiasEnd(void)
{
    if (s_bias_n >= 20) s_bias = s_bias_sum / (float)s_bias_n;
}

float Imu_BiasDps(void) { return s_bias / LSB_PER_DPS; }
