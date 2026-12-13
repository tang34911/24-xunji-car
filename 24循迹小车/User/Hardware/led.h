/**
 ******************************************************************************
 * @file    led.h
 * @brief   指示灯 LED1(PB0) 灯效  +  4 个按键 (KEY1~4, 按下 = 低电平)
 *
 *  没有蜂鸣器: 这颗 LED 承担"声光提示"里的"光", OLED 反色闪做补充.
 ******************************************************************************
 */
#ifndef __LED_H
#define __LED_H

#include "board.h"

/* 灯效 */
#define LED_EV_IDLE     0   /* 心跳: 2s 闪一下 */
#define LED_EV_POINT    1   /* 过点: 常亮 400ms */
#define LED_EV_START    2   /* 发车: 闪 2 下 */
#define LED_EV_STOP     3   /* 终点: 常亮 2s */
#define LED_EV_FAULT    4   /* 故障: 快闪直到清除 */
#define LED_EV_ARM      5   /* 倒计时: 中速闪 */
#define LED_EV_CAL      6   /* 校准: 很快闪 */

/* 按键事件 */
#define KEY_NONE        0
#define KEY_SHORT       1
#define KEY_LONG        2   /* 按住 >= 800ms */

void    Led_Init(void);
void    Led_Event(uint8_t ev);
void    Led_Task(void);             /* 主循环里一直调 */

void    Key_Init(void);
void    Key_Scan(void);             /* 每 10ms 调一次 */
uint8_t Key_Get(uint8_t idx);       /* idx 0~3 -> KEY1~KEY4, 取走事件 */

#endif
