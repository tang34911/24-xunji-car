/**
 ******************************************************************************
 * @file    track.h
 * @brief   赛道路线 + 位姿(里程计) + 分段状态机
 *
 *        A ----------- B         x 向右, y 向下, 航向 yaw: 0 = 朝 B, 右转为正
 *       (               )        A(0,0) B(W,0) C(W,2R) D(0,2R)
 *        D ----------- C         只有左右两个半圆弧上有黑线!
 *
 *  每一段只有两种走法:
 *    SEG_LINE  直线 (地上没线): 陀螺仪航向 + LOS 制导, 灰度"看到线" = 到点
 *    SEG_ARC   半圆弧 (有黑线): 灰度循线 + 曲率前馈, 灰度"线没了" = 到点
 *
 *  题1: A-B                          到 B 停
 *  题2: A-B (弧) C-D (弧) A           两个弧都右转
 *  题3: A\C (弧) B/D (弧) A           对角线 + C->B 左转弧 + D->A 右转弧
 *  题4: 题3 跑 LAPS 圈
 ******************************************************************************
 */
#ifndef __TRACK_H
#define __TRACK_H

#include "board.h"

#define SEG_LINE    0
#define SEG_ARC     1

/* 路线层故障码 */
#define TRK_OK          0
#define TRK_F_LOST      1   /* 弧上中途丢线太久 */
#define TRK_F_NOARC     2   /* 到了弧起点却一直找不到线 */

/* 转向方式 */
#define STEER_HEADING   0   /* 航向 PD (直线) */
#define STEER_LINE      1   /* 灰度 PD + 前馈 (弧) */
#define STEER_HOLD      2   /* 弧上短暂丢线: 只用前馈维持弯道 */

typedef struct
{
    float x, y, yaw;        /* yaw 连续累加, 不回绕 (rad) */
    float dist;             /* 总里程 mm */
} Pose_t;

typedef struct
{
    uint8_t  type;          /* SEG_LINE / SEG_ARC */
    char     from, to;      /* 'A'..'D' */
    float    x0, y0, x1, y1;
    float    len;           /* 直线长度 或 弧长 */
    int8_t   turn;          /* 弧: +1 右转, -1 左转 */
    float    exit_yaw;      /* 弧出口切线航向 */
    float    dir;           /* 直线: 几何方向 (rad) */
    uint8_t  line_no;       /* 直线: 第几条直线 (1/2), 对应微调 T1/T2 */
} Seg_t;

typedef struct
{
    uint8_t steer;          /* STEER_xx */
    float   yaw_ref;        /* 航向模式: 目标航向 (已展开到当前 yaw 附近) */
    float   omega_ff;       /* 弧曲率前馈 rad/s */
    float   v_ref;          /* 目标速度 mm/s */
    char    event;          /* 本周期到达的点 'A'..'D', 0 = 无 */
    uint8_t done;           /* 1 = 全部跑完 */
    uint8_t fault;          /* TRK_F_xx */
    uint8_t blind;          /* 1 = 这次到点是"按里程走够了", 没看到线 */
    uint8_t left_line;      /* 直线到点时: 1 = 中途见过全白 (离开了起点线) */
    float   seg_mm;         /* 到点时本段走了多少 mm (日志用) */
    float   arc_r;          /* 出弧时: 按本段里程和转角估出的弧半径 mm (0 = 没估) */
    float   arc_deg;        /* 出弧时: 本段陀螺转过的角度 (度) */
} Guide_t;

/* 数学 (自带, 不依赖 libm) */
float F_Sin(float x);
float F_Cos(float x);
float F_Atan2(float y, float x);
float F_Sqrt(float x);
float F_Wrap(float a);              /* -> [-pi, pi] */

/* 位姿 */
void          Pose_Reset(float yaw0);
void          Pose_Update(float dl, float dr, float dyaw);
const Pose_t *Pose_Get(void);

/* 路线 */
void         Track_Begin(uint8_t mode);
void         Track_Step(uint8_t on_line, uint8_t all_white, float dt, Guide_t *g);
uint8_t      Track_Mode(void);
uint8_t      Track_Lap(void);
uint8_t      Track_LapTotal(void);
uint8_t      Track_SegIndex(void);
uint8_t      Track_SegCount(void);
const Seg_t *Track_Seg(void);
float        Track_SegProgress(void);   /* 本段已走 mm */
char         Track_NextPoint(void);

#endif
