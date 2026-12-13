/**
 ******************************************************************************
 * @file    imu.h
 * @brief   MPU6050 陀螺仪 Z 轴 -> 航向角速度 (软件 I2C: SCL=PB6 SDA=PB7)
 *
 *  只用 Z 轴陀螺: 直线段(地上没线)全靠它保持航向.
 *  没装 MPU6050 / 读失败 -> Imu_Ok()=0, 控制层自动退回"编码器差速算航向".
 ******************************************************************************
 */
#ifndef __IMU_H
#define __IMU_H

#include "board.h"

uint8_t Imu_Init(void);         /* 返回 1 = 找到 MPU6050 */
uint8_t Imu_Ok(void);
float   Imu_ReadRate(void);     /* 航向角速度 rad/s, 右转为正, 已扣零偏 */
void    Imu_BiasBegin(void);    /* 静止时调用: 开始累计零偏 */
void    Imu_BiasFeed(void);     /* 每个控制周期调一次 */
void    Imu_BiasEnd(void);
float   Imu_BiasDps(void);      /* 零偏 (°/s), 显示用 */
uint8_t Imu_WhoAmI(void);
uint8_t Imu_ReadRaw6(int16_t acc[3], int16_t gyr[3]);   /* 诊断: 3 轴加速度 + 3 轴陀螺原始值 */

#endif
