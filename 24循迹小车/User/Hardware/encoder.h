/**
 ******************************************************************************
 * @file    encoder.h
 * @brief   双路正交编码器: 左 TIM3(PA6/PA7)  右 TIM2(PA0/PA1), 4 倍频
 *
 *  每个控制周期调一次 Encoder_Update(dt):
 *    读 16 位计数器做差分 (不清零硬件计数器, 不会丢脉冲) -> 位移 mm -> 速度 mm/s
 ******************************************************************************
 */
#ifndef __ENCODER_H
#define __ENCODER_H

#include "board.h"

void    Encoder_Init(void);
void    Encoder_Update(float dt);
float   Encoder_GetDL(void);        /* 本周期左轮位移 mm */
float   Encoder_GetDR(void);
float   Encoder_GetVL(void);        /* 滤波后速度 mm/s */
float   Encoder_GetVR(void);
float   Encoder_GetRawVL(void);     /* 未滤波速度, 安全判断用 */
float   Encoder_GetRawVR(void);
int32_t Encoder_GetTotalL(void);    /* 累计计数 (标定 CPR 用) */
int32_t Encoder_GetTotalR(void);
void    Encoder_ClearTotal(void);
float   Encoder_MmPerCountL(void);  /* 左右减速比不同, 分开换算 */
float   Encoder_MmPerCountR(void);

#endif
