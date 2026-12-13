/**
 ******************************************************************************
 * @file    pid.h
 * @brief   位置式 PID: 积分限幅 + 抗饱和 + 输出限幅 + 微分低通 + 输入死区
 *
 *   out = kp*e + I + kd*de/dt          (I += ki*e*dt, |I| <= i_max)
 *   输出饱和且误差还在往同一方向推时, 冻结积分 (anti-windup)
 ******************************************************************************
 */
#ifndef __PID_H
#define __PID_H

typedef struct
{
    float kp, ki, kd;
    float i_max;        /* 积分限幅 */
    float out_max;      /* 输出限幅 (对称) */
    float deadband;     /* |e| < deadband 当作 0 */
    float d_lpf;        /* 微分低通系数 0~1, 1 = 不滤 */
    /* 内部状态 */
    float i, prev_e, d, out;
    unsigned char first;
} PID_t;

void  PID_Init(PID_t *p, float kp, float ki, float kd, float i_max, float out_max);
void  PID_Reset(PID_t *p);
float PID_Update(PID_t *p, float err, float dt);

#endif
