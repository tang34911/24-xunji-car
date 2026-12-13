/**
 ******************************************************************************
 * @file    i2c_soft.c
 * @brief   软件 I2C 位操作
 ******************************************************************************
 */
#include "i2c_soft.h"

static void Dly(uint8_t n)
{
    volatile uint8_t i = n;
    while (i--) { __asm volatile ("nop"); }
}

#define SCL_H(b)   ((b)->port->BSHR = (b)->scl)
#define SCL_L(b)   ((b)->port->BCR  = (b)->scl)
#define SDA_H(b)   ((b)->port->BSHR = (b)->sda)     /* 开漏: 释放 */
#define SDA_L(b)   ((b)->port->BCR  = (b)->sda)
#define SDA_IN(b)  (((b)->port->INDR & (b)->sda) != 0)

void SI2C_Init(SI2C_t *b)
{
    GPIO_InitTypeDef g = {0};
    uint8_t i;

    g.GPIO_Speed = GPIO_Speed_50MHz;
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Pin   = b->scl;
    GPIO_Init(b->port, &g);
    g.GPIO_Mode  = GPIO_Mode_Out_OD;
    g.GPIO_Pin   = b->sda;
    GPIO_Init(b->port, &g);

    SDA_H(b);
    SCL_H(b);
    /* 总线解锁: 从机卡在读状态时, 打 9 个时钟让它把 SDA 放开 */
    for (i = 0; i < 9; i++)
    {
        SCL_L(b); Dly(b->dly);
        SCL_H(b); Dly(b->dly);
    }
    SI2C_Stop(b);
}

void SI2C_Start(SI2C_t *b)
{
    SDA_H(b); SCL_H(b); Dly(b->dly);
    SDA_L(b); Dly(b->dly);
    SCL_L(b); Dly(b->dly);
}

void SI2C_Stop(SI2C_t *b)
{
    SCL_L(b); SDA_L(b); Dly(b->dly);
    SCL_H(b); Dly(b->dly);
    SDA_H(b); Dly(b->dly);
}

uint8_t SI2C_Write(SI2C_t *b, uint8_t byte)
{
    uint8_t i, ack;
    for (i = 0; i < 8; i++)
    {
        if (byte & 0x80) SDA_H(b); else SDA_L(b);
        byte <<= 1;
        Dly(b->dly);
        SCL_H(b); Dly(b->dly);
        SCL_L(b);
    }
    SDA_H(b);                    /* 释放 SDA, 让从机拉低应答 */
    Dly(b->dly);
    SCL_H(b); Dly(b->dly);
    ack = !SDA_IN(b);
    SCL_L(b); Dly(b->dly);
    return ack;
}

uint8_t SI2C_Read(SI2C_t *b, uint8_t ack)
{
    uint8_t i, v = 0;
    SDA_H(b);
    for (i = 0; i < 8; i++)
    {
        Dly(b->dly);
        SCL_H(b); Dly(b->dly);
        v = (uint8_t)((v << 1) | (SDA_IN(b) ? 1 : 0));
        SCL_L(b);
    }
    if (ack) SDA_L(b); else SDA_H(b);
    Dly(b->dly);
    SCL_H(b); Dly(b->dly);
    SCL_L(b);
    SDA_H(b);
    Dly(b->dly);
    return v;
}

uint8_t SI2C_Probe(SI2C_t *b, uint8_t addr8)
{
    uint8_t ack;
    SI2C_Start(b);
    ack = SI2C_Write(b, addr8);
    SI2C_Stop(b);
    return ack;
}
