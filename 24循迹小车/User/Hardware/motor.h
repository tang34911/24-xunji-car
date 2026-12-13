/**
 ******************************************************************************
 * @file    motor.h
 * @brief   TB6612FNG 双路电机驱动 (左 = A 路, 右 = B 路)
 *
 *  输入是 PWM 百分比 (float), 本层负责最后一道"防烧"保护:
 *    1. 限幅   : |out| <= pwm_lim (蓝牙最多改到 PWM_LIMIT_CEIL)
 *    2. 死区   : 0 < cmd 时映射到 [dead, lim], 跳过电机不转只发热的区间
 *    3. 斜率   : 每 10ms 最多上升 slew%, 限制起步冲击电流
 *    4. 禁反转 : MOTOR_ALLOW_REVERSE = 0 时负命令一律当 0 (题目"只能前进")
 *    5. 硬关断 : Motor_HardOff() 只写寄存器, 中断/异常里也能调
 ******************************************************************************
 */
#ifndef __MOTOR_H
#define __MOTOR_H

#include "board.h"

void    Motor_Init(void);
void    Motor_Enable(uint8_t on);       /* STBY */
uint8_t Motor_IsEnabled(void);
void    Motor_Set(float left_pct, float right_pct);  /* 每控制周期调一次 */
void    Motor_Brake(void);              /* IN1=IN2=1 短路制动, 急刹 (再给 PWM 自动退出) */
uint8_t Motor_IsBraking(void);
void    Motor_HardOff(void);            /* PWM=0 + STBY=0, 立刻断 */
float   Motor_GetOutL(void);            /* 实际输出 % (含死区补偿) */
float   Motor_GetOutR(void);

#endif
