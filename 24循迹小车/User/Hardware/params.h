/**
 ******************************************************************************
 * @file    params.h
 * @brief   运行参数 (可蓝牙在线改, SAVE 后写入 Flash 最后 4K, 掉电不丢)
 *
 *  每个参数都有 [min, max], 蓝牙发来的值先夹到范围内再生效 ——
 *  手滑发个 "PWM:500" 也只会变成 PWM_LIMIT_CEIL, 不会把电机拉满烧掉.
 ******************************************************************************
 */
#ifndef __PARAMS_H
#define __PARAMS_H

#include "board.h"

typedef struct
{
    uint32_t magic;
    uint32_t version;
    /* 速度 mm/s */
    float v_str, v_arc, v_appr;
    /* 循线 PD + 圆弧前馈 */
    float lkp, lkd, arc_ff;
    /* 航向 PD + 前视 */
    float hkp, hkd, los;
    /* 速度环 */
    float skp, ski, sff;
    /* 电机保护 */
    float pwm_lim, dead_l, dead_r, slew;
    /* 机械 */
    float wheel_d, reserved2, reserved1, pitch, ahead, reserved0;   /* 轮距/CPR/陀螺方向 已写死在 board.h */
    /* 赛道 */
    float field_w, field_r, laps, aim, yaw_snap;
    /* 灰度校准 */
    uint16_t white[GRAY_N];
    uint16_t black[GRAY_N];
    /* ---- v6 新增 (放在末尾, 旧版 Flash 可以直接迁移) ---- */
    float guide;                /* 0 = 锁绝对航向, 1 = LOS */
    float trim1, trim2;         /* 第 1 / 第 2 条直线航向微调 (度, 右为正) */
    float trim_lap;             /* 题 4 每多一圈, 两条直线再加这么多度 */
    uint32_t sum;
} Params_t;

typedef struct
{
    const char *name;       /* 蓝牙命令名 (大写) */
    float      *val;
    float       min, max;
    const char *note;
} ParamItem_t;

extern Params_t g_par;

void     Params_Default(void);
uint8_t  Params_Load(void);          /* 1 = current Flash, 3 = migrated field calibration */
uint8_t  Params_Save(void);          /* 1 = 写入并校验成功 */
uint8_t  Params_Count(void);
const ParamItem_t *Params_Item(uint8_t i);
const ParamItem_t *Params_Find(const char *name);
float    Params_Set(const ParamItem_t *it, float v);   /* 返回夹限后的实际值 */
void     Params_Sanitize(void);

#endif
