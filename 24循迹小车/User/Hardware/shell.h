/**
 ******************************************************************************
 * @file    shell.h
 * @brief   蓝牙调参命令行 (9600)
 *
 *  格式和参考平衡车一样: "名字:数值", 也认 "名字=数值" / "名字 数值", 不分大小写
 *  一行以 回车/换行/分号 结束; 手机 APP 不发换行也行 (停顿 30ms 自动当一行)
 *
 *    LKP:0.03     改循线 P            HKP:4        改航向 P
 *    VS:450       直线速度 mm/s       VA:320       弧线速度
 *    GET          列出全部参数        SAVE         写 Flash (掉电不丢)
 *    M3 / GO      选模式 / 发车       STOP         停车
 *    TEL:1        10Hz 回传曲线       ?            帮助
 *
 *  兼容别名: KP=LKP  KD=LKD  TKP=HKP  TKD=HKD  DZ=左右死区一起改  V=VS
 ******************************************************************************
 */
#ifndef __SHELL_H
#define __SHELL_H

#include "board.h"

void Shell_Init(void);
void Shell_Task(void);          /* 主循环调用 */

#endif
