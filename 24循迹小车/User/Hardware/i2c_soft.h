/**
 ******************************************************************************
 * @file    i2c_soft.h
 * @brief   软件 I2C (OLED 和 MPU6050 共用一份实现, 各自一组引脚)
 *
 *  SCL 推挽输出, SDA 开漏输出 (靠模块板上的 4.7k 上拉), 这样才能读到 ACK.
 *  所有等待都是固定拍数, 没有任何 while 死等 -> 模块掉线也不会卡死主循环.
 ******************************************************************************
 */
#ifndef __I2C_SOFT_H
#define __I2C_SOFT_H

#include "board.h"

typedef struct
{
    GPIO_TypeDef *port;
    uint16_t scl;
    uint16_t sda;
    uint8_t  dly;       /* 半周期延时拍数, 越大越慢 */
} SI2C_t;

void    SI2C_Init(SI2C_t *b);
void    SI2C_Start(SI2C_t *b);
void    SI2C_Stop(SI2C_t *b);
uint8_t SI2C_Write(SI2C_t *b, uint8_t byte);       /* 返回 1 = 收到 ACK */
uint8_t SI2C_Read(SI2C_t *b, uint8_t ack);
uint8_t SI2C_Probe(SI2C_t *b, uint8_t addr8);      /* 地址有应答返回 1 */

#endif
