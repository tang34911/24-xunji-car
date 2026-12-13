/**
 ******************************************************************************
 * @file    oled.h
 * @brief   0.96" SSD1306 128x64 OLED, 软件 I2C (H1: PB10 / PB11)
 *
 *  先画进 1KB 显存, OLED_Task() 每次只往屏上推 1 页 (128 字节, 约 3ms),
 *  这样刷屏永远不会占住 10ms 的控制节拍.
 *
 *  坐标: x 0~127 列, y 0~63 行;  文字按 "页" 对齐: page 0~7, 每页 8 行
 ******************************************************************************
 */
#ifndef __OLED_H
#define __OLED_H

#include "board.h"

/* 汉字编码: 字符串里写 "\x01" 就是 嘻, 见 oledfont_cn.h 的 CN_xx 宏 */
#include "oledfont_cn.h"

uint8_t OLED_Init(void);            /* 返回 1 = 屏有应答 */
uint8_t OLED_Ok(void);
void    OLED_Clear(void);
void    OLED_Pixel(int16_t x, int16_t y, uint8_t on);
void    OLED_Line(int16_t x0, int16_t y0, int16_t x1, int16_t y1);
void    OLED_Circle(int16_t cx, int16_t cy, int16_t r);
void    OLED_FillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t on);
void    OLED_Rect(int16_t x, int16_t y, int16_t w, int16_t h);
/* 8x16 ASCII + 16x16 汉字混排; page 0~6 */
uint8_t OLED_Str(uint8_t x, uint8_t page, const char *s);
void    OLED_Num(uint8_t x, uint8_t page, int32_t v, uint8_t width, uint8_t sign);
void    OLED_Invert(uint8_t on);    /* 硬件整屏反色, 立刻生效 (过点提示用) */
void    OLED_Flush(void);           /* 标记整屏需要刷新 */
void    OLED_Task(void);            /* 主循环调用: 每次最多推 1 页 */

#endif
