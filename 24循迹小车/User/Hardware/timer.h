/**
 ******************************************************************************
 * @file    timer.h
 * @brief   系统节拍: TIM4 1MHz 计数, 1ms 更新中断
 *
 *  - Sys_Millis()      : 上电以来毫秒数
 *  - Sys_DelayUs(n)    : 读 TIM4->CNT 的忙等, 中断里也能用 (n < 1000)
 *  - Sys_TakeCtrlFlag(): 每 CONTROL_MS 置一次, 主循环取走后跑控制
 *  - 心跳保护: 电机使能时, 主循环 60ms 没跑控制 -> 中断里直接硬关电机
 *
 *  ★ 不使用 debug.c 的 Delay_Us/Delay_Ms: 它们会改 SysTick, 中断里外混用会互相踩
 ******************************************************************************
 */
#ifndef __TIMER_H
#define __TIMER_H

#include "board.h"

void     Sys_Init(void);
uint32_t Sys_Millis(void);
void     Sys_DelayUs(uint16_t us);
void     Sys_DelayMs(uint32_t ms);      /* 只在启动阶段用 */
uint8_t  Sys_TakeCtrlFlag(void);
void     Sys_Heartbeat(void);           /* 控制周期跑完后调用 */
void     Sys_WatchdogInit(void);        /* 独立看门狗 ~1s */
void     Sys_WatchdogFeed(void);

#endif
