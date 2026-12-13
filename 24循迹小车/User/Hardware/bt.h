/**
 ******************************************************************************
 * @file    bt.h
 * @brief   蓝牙串口 USART2 (PA2=TX -> 模块RXD, PA3=RX <- 模块TXD), 9600-8-N-1
 *
 *  收: 中断进 128 字节环形缓冲      发: 写进 512 字节环形缓冲, TXE 中断慢慢发
 *  ★ 9600 波特率每秒只能发 ~960 字节, 发送缓冲满了就丢, 绝不阻塞控制环 ★
 ******************************************************************************
 */
#ifndef __BT_H
#define __BT_H

#include "board.h"

void    BT_Init(void);
int     BT_GetChar(void);                   /* 没数据返回 -1 */
void    BT_Puts(const char *s);
void    BT_PutInt(int32_t v);
void    BT_PutFloat(float v, uint8_t dec);  /* 不用 printf, 省 10K Flash */
void    BT_PutChar(char c);
uint16_t BT_TxFree(void);

#endif
