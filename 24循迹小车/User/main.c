/********************************** (C) COPYRIGHT *******************************
 * @file    main.c
 * @brief   嘻哈队 循迹小车 主程序 (nanoCH32V203 / CH32V203C8T6)
 *
 * 题目: 两个半圆弧(有黑线) + 直线/对角线(没有黑线), A/B/C/D 四点
 *   题1 A->B 停           题2 A-B-C-D-A          题3 A-C-B-D-A
 *   题4 题3 x4 圈          题5 OLED 队名 + 左右轮速度 + 调速
 *
 * 操作 (正式比赛只用按键, 不用蓝牙):
 *   KEY1 PB8  : 模式 1->2->3->4
 *   KEY2 PB9  : 发车 (倒计时 1s, 期间别碰车) / 运行中按 = 停车
 *   KEY3 PB12 : 速度档 60% -> 80% -> 100% -> 120% -> 140%
 *   KEY4 PA15 : 短按切屏, 长按 0.8s 开始灰度校准 (4s 内扫白底和黑线)
 *
 * 程序结构:
 *   上电 ─> 电机先锁死 ─> 外设初始化 ─> 读 Flash 参数 ─> 主循环
 *   主循环:
 *     ├─ 每 10ms (TIM4 置标志): 按键扫描 + Control_Step() 控制一拍
 *     └─ 空闲时间: 蓝牙命令 / OLED 推一页 / LED 灯效 / 喂狗
 *
 * ★ PA11/PA12 (USB1 烧录口) 和 PA13/PA14 (SWD) 本程序从不配置
 ******************************************************************************/
#include "board.h"
#include "debug.h"
#include "timer.h"
#include "motor.h"
#include "encoder.h"
#include "gray.h"
#include "imu.h"
#include "led.h"
#include "bt.h"
#include "params.h"
#include "control.h"
#include "shell.h"
#include "ui.h"

static void Banner(uint8_t loaded)
{
    BT_Puts("\r\n==============================\r\n");
    BT_Puts("  嘻哈队 循迹小车  CH32V203C8T6\r\n");
    BT_Puts("  参数: ");
    BT_Puts(loaded == 3 ? "Flash (旧版已迁移: 灰度实测值/FR360, 其余保留; 发 SAVE 存成 v8)\r\n"
          : loaded    ? "Flash\r\n" : "默认 (还没 SAVE 过)\r\n");
    BT_Puts("  MPU6050: ");
    BT_Puts(Imu_Ok() ? "OK\r\n" : "没找到 -> 用编码器算航向\r\n");
    BT_Puts("  OLED: ");
    {
        extern uint8_t OLED_Ok(void);
        BT_Puts(OLED_Ok() ? "OK\r\n" : "无应答, 检查 PB10/PB11\r\n");
    }
    BT_Puts("  发 ? 看命令\r\n==============================\r\n");
}

static void HandleKeys(void)
{
    uint8_t st = Control_State();
    uint8_t k1 = Key_Get(0), k2 = Key_Get(1), k3 = Key_Get(2), k4 = Key_Get(3);

    /* KEY2: 运行中任何时候都能停 (最高优先级) */
    if (k2 == KEY_SHORT || k2 == KEY_LONG)
    {
        if (st == ST_RUN || st == ST_ARM || st == ST_TEST || st == ST_SPIN) Control_Stop();
        else Control_Start(Control_GetMode());
        return;
    }
    if (st == ST_RUN || st == ST_ARM || st == ST_TEST || st == ST_SPIN) return;   /* 跑的时候别的键不理 */

    if (k1 == KEY_SHORT)
    {
        uint8_t m = Control_GetMode();
        Control_SetMode((uint8_t)(m % 4 + 1));
    }
    if (k3 == KEY_SHORT) Control_SpeedStep();
    if (k4 == KEY_SHORT) UI_NextPage();
    if (k4 == KEY_LONG)  Control_CalStart();
}

int main(void)
{
    uint8_t loaded;

    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_1);    /* 这个 SDK 只有 Group 0/1 */
    SystemCoreClockUpdate();

    /* 1. 电机第一个初始化: STBY 拉低, PWM=0, 上电绝不窜车 */
    Params_Default();                   /* 先给电机层一份安全的限幅/死区 */
    Motor_Init();

    /* 2. 系统节拍 + 其它外设 */
    Sys_Init();
    Led_Init();
    Key_Init();
    BT_Init();
    Encoder_Init();
    Gray_Init();

    loaded = Params_Load();             /* Flash 有就用 Flash 的 */
    Imu_Init();
    UI_Init();
    Control_Init();
    Shell_Init();

    Banner(loaded);
    Gray_Update();
    Sys_WatchdogInit();

    while (1)
    {
        if (Sys_TakeCtrlFlag())
        {
            Key_Scan();
            HandleKeys();
            Control_Step();             /* 内部会刷新心跳 */
        }
        else
        {
            Shell_Task();
            UI_Task();                  /* 最多推 1 页 OLED (~2ms) */
        }
        Led_Task();
        Sys_WatchdogFeed();
    }
}
