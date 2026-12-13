/**
 ******************************************************************************
 * @file    gray.h
 * @brief   感为 8 路灰度 (74HC4051 八选一, 纯模拟版)
 *
 *  AD2 AD1 AD0 (PB5 PB4 PB3) 选通 CH1~CH8, OUT 进 ADC (PA5)
 *  归一化黑度 b: 0 = 白底, 1 = 黑线;  位置 pos: mm, 车中心为 0, 线在右侧为正
 ******************************************************************************
 */
#ifndef __GRAY_H
#define __GRAY_H

#include "board.h"

void      Gray_Init(void);
uint8_t   Gray_Update(void);         /* 采一帧 8 路, 返回 0 = ADC 超时 */
const uint16_t *Gray_Raw(void);
const float    *Gray_Black(void);    /* 8 路黑度 0~1 */
float     Gray_Pos(void);            /* 加权质心位置 mm */
uint8_t   Gray_OnLine(void);         /* 1 = 压着线 (带迟滞) */
uint8_t   Gray_AllWhite(void);       /* 1 = 一路都没压到 */
uint8_t   Gray_Count(void);          /* 压线的路数 */
void      Gray_EdgeReset(void);      /* 直线开始时调用: 重新学习背景 */
uint8_t   Gray_EdgeHit(void);        /* 1 = 某一路比背景黑很多 (碰到新线) */
float     Gray_Edge(void);           /* 本帧最大突变量 0~1 (诊断) */

/* 校准: 开始后把探头在白底和黑线上来回扫, 结束时每路取 min/max */
void      Gray_CalBegin(void);
void      Gray_CalFeed(void);        /* 每帧调用 */
uint8_t   Gray_CalEnd(void);         /* 返回成功更新的路数 */

#endif
