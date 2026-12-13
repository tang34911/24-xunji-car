/**
 ******************************************************************************
 * @file    control.h
 * @brief   控制核心: 状态机 + 转向环 + 速度环 + 安全保护
 *
 *  一个控制周期 (10ms) 的数据流:
 *
 *   编码器 ─┐                      ┌─ 航向 PD (直线) ─┐
 *   陀螺仪 ─┼─> 位姿 ─> 路线状态机 ┤                  ├─> omega ─┐
 *   灰度   ─┘        (到点/事件)   └─ 循线 PD+前馈(弧)┘           │
 *                                                                  v
 *                      v_ref ─> 加速度限制 ─> v ──> 差速分配 vl / vr
 *                                                          │
 *                         每个轮子: 前馈 + 速度 PI ─> PWM% ─> 电机层(限幅/死区/斜率)
 ******************************************************************************
 */
#ifndef __CONTROL_H
#define __CONTROL_H

#include "board.h"

/* 状态 */
#define ST_IDLE     0
#define ST_CAL      1   /* 灰度校准: 4s 内把探头在白底/黑线上来回扫 */
#define ST_ARM      2   /* 发车倒计时 1s, 同时标定陀螺零偏 (车必须静止) */
#define ST_RUN      3
#define ST_DONE     4
#define ST_FAULT    5
#define ST_TEST     6   /* 电机开环测试 (MT 命令): 车必须架空 */
#define ST_SPIN     7   /* 自动测轮距 (SPIN 命令): 车放地上, 单轮原地转 360 度 x2 */

/* 故障码 */
#define F_NONE      0
#define F_USER      1   /* 按键/蓝牙手动停车 */
#define F_STALL     2   /* 堵转 */
#define F_ENCDIR    3   /* 给正 PWM 轮子却往后转: 编码器方向或电机线反了 */
#define F_LOST      4   /* 弧上丢线 */
#define F_NOARC     5   /* 到弧起点找不到线 */
#define F_HEADING   6   /* 航向误差过大 (陀螺方向反了 / 被撞) */
#define F_TIMEOUT   7
#define F_ADC       8
#define F_ENCNOISE  9   /* 编码器读数离谱 */

void        Control_Init(void);
void        Control_Step(void);             /* 每 CONTROL_MS 调一次 */

void        Control_Start(uint8_t mode);    /* IDLE/DONE/FAULT -> ARM */
void        Control_Stop(void);             /* 任何状态 -> 停车 */
void        Control_CalStart(void);
void        Control_MotorTest(float pct);   /* 两轮固定 PWM 转 1.5s, 打印编码器计数 */
void        Control_SpinCal(float pct);     /* 用陀螺仪 + 编码器自动测轮距 TW */
void        Control_SetMode(uint8_t mode);
uint8_t     Control_GetMode(void);
void        Control_SpeedStep(void);        /* KEY3: 速度档 60%~140% 循环 */
void        Control_SetSpeedPct(uint8_t pct);
uint8_t     Control_GetSpeedPct(void);

uint8_t     Control_State(void);
uint8_t     Control_Fault(void);
const char *Control_FaultName(uint8_t f);
uint32_t    Control_RunMs(void);            /* 本次用时 (跑完后冻结) */
uint8_t     Control_Points(void);           /* 已经过的点数 */
char        Control_LastPoint(void);

float       Control_VL(void);               /* 实测 mm/s */
float       Control_VR(void);
float       Control_TL(void);               /* 目标 mm/s */
float       Control_TR(void);
float       Control_Omega(void);
float       Control_HeadErr(void);
uint8_t     Control_Steer(void);
void        Control_CheckZero(void);        /* IMU:0  清零 + 0.5s 标定 3 轴零偏 */
uint8_t     Control_CheckGet(float ang[3], int16_t acc[3]);
float       Control_CheckCtrlYaw(void);     /* 控制实际用的航向(度), 右转应为正 */  /* 3 轴转角(度) + 加速度原始值; 返回 >0 = 还在标定 */

#endif
