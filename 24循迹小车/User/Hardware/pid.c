/**
 ******************************************************************************
 * @file    pid.c
 ******************************************************************************
 */
#include "pid.h"

static float Clamp(float v, float m)
{
    return (v > m) ? m : ((v < -m) ? -m : v);
}

void PID_Init(PID_t *p, float kp, float ki, float kd, float i_max, float out_max)
{
    p->kp = kp; p->ki = ki; p->kd = kd;
    p->i_max = i_max; p->out_max = out_max;
    p->deadband = 0.0f;
    p->d_lpf = 1.0f;
    PID_Reset(p);
}

void PID_Reset(PID_t *p)
{
    p->i = 0.0f; p->prev_e = 0.0f; p->d = 0.0f; p->out = 0.0f;
    p->first = 1;
}

float PID_Update(PID_t *p, float e, float dt)
{
    float raw_d, out, i_new;

    if (dt < 1e-4f) dt = 1e-4f;
    if (e < p->deadband && e > -p->deadband) e = 0.0f;

    /* 微分: 第一拍没有历史, 不算 (否则起步一个大尖峰) */
    raw_d = p->first ? 0.0f : (e - p->prev_e) / dt;
    p->d += p->d_lpf * (raw_d - p->d);
    p->prev_e = e;
    p->first = 0;

    i_new = Clamp(p->i + p->ki * e * dt, p->i_max);
    out = p->kp * e + i_new + p->kd * p->d;

    /* 抗饱和: 饱和并且积分还想往外推 -> 这一拍不积分 */
    if ((out > p->out_max && e > 0.0f) || (out < -p->out_max && e < 0.0f))
    {
        out = p->kp * e + p->i + p->kd * p->d;
    }
    else
    {
        p->i = i_new;
    }

    p->out = Clamp(out, p->out_max);
    return p->out;
}
