/**
 ******************************************************************************
 * @file    board.h
 * @brief   嘻哈队 循迹小车 —— 引脚表 + 默认参数 (整个工程唯一的配置源)
 *
 * 主控: nanoCH32V203 (CH32V203C8T6, RISC-V, 96MHz, 64K Flash / 20K RAM)
 * 引脚依据: 接线/Netlist_Schematic1_2026-11-05.tel (载板网表) 逐脚核对
 *
 *  ┌──────┬──────────────┬────────────────────────────────────────────┐
 *  │ 引脚 │ 功能         │ 网表依据 / 说明                            │
 *  ├──────┼──────────────┼────────────────────────────────────────────┤
 *  │ PA0  │ 右编码器 A   │ U2.3   TIM2_CH1                            │
 *  │ PA1  │ 右编码器 B   │ U2.4   TIM2_CH2                            │
 *  │ PA2  │ 蓝牙 RXD     │ H2.4   USART2_TX  9600                     │
 *  │ PA3  │ 蓝牙 TXD     │ H2.3   USART2_RX                           │
 *  │ PA4  │ TB6612 BIN1  │ U7.12  (参考代码用 PA11, 板子已改到 PA4)    │
 *  │ PA5  │ 灰度 OUT     │ ★ 网表 GRAY_OUT 只连了 H3.3, 需飞线到 PA5 ★ │
 *  │ PA6  │ 左编码器 A   │ U1.4   TIM3_CH1                            │
 *  │ PA7  │ 左编码器 B   │ U1.3   TIM3_CH2                            │
 *  │ PA8  │ TB6612 PWMA  │ U7.16  TIM1_CH1  左电机                    │
 *  │ PA9  │ TB6612 PWMB  │ U7.10  TIM1_CH2  右电机                    │
 *  │ PA10 │ TB6612 BIN2  │ U7.11                                      │
 *  │ PA11 │ USB1 D-      │ ★ 烧录口, 本程序从不配置 ★                  │
 *  │ PA12 │ USB1 D+      │ ★ 烧录口, 本程序从不配置 ★                  │
 *  │ PA13 │ SWDIO        │ 调试口, 不配置                              │
 *  │ PA14 │ SWCLK        │ 调试口, 不配置                              │
 *  │ PA15 │ KEY4 (SW5)   │ 按键接 GND, 只能做输入! (旧版当 LED 输出会短路)│
 *  │ PB0  │ LED1         │ R1(1k) -> LED1 -> GND, 高电平亮             │
 *  │ PB3  │ 灰度 AD0     │ H3.7                                       │
 *  │ PB4  │ 灰度 AD1     │ H3.6                                       │
 *  │ PB5  │ 灰度 AD2     │ H3.5   (H3.4 = EN 已接 GND, 常使能)         │
 *  │ PB6  │ MPU6050 SCL  │ 模块 1.3  软件 I2C                         │
 *  │ PB7  │ MPU6050 SDA  │ 模块 1.4                                   │
 *  │ PB8  │ KEY1 (SW2)   │ 选模式 1~4                                 │
 *  │ PB9  │ KEY2 (SW3)   │ 发车 / 停车                                │
 *  │ PB10 │ OLED SDA     │ H1.4   (SDA/SCL 上电自动识别, 插反也能亮)   │
 *  │ PB11 │ OLED SCL     │ H1.3                                       │
 *  │ PB12 │ KEY3 (SW4)   │ 调速 (+50mm/s 循环)                        │
 *  │ PB13 │ TB6612 AIN1  │ U7.15                                      │
 *  │ PB14 │ TB6612 AIN2  │ U7.14                                      │
 *  │ PB15 │ TB6612 STBY  │ U7.13  高电平使能, 上电第一件事先拉低       │
 *  │ PC13 │ MPU6050 INT  │ 模块 1.8, 本程序不用, 配成输入              │
 *  └──────┴──────────────┴────────────────────────────────────────────┘
 *
 *  定时器: TIM1=PWM 20kHz  TIM2=右编码器  TIM3=左编码器  TIM4=1ms 节拍
 *  没有蜂鸣器: 声光提示 = LED1 + OLED 整屏反色 + 蓝牙打印
 ******************************************************************************
 */
#ifndef __BOARD_H
#define __BOARD_H

#include "ch32v20x.h"

/*============================================================================
 * 1. 引脚 (改接线只改这里)
 *============================================================================*/
/* --- TB6612 --- */
#define PIN_PWMA_PORT   GPIOA
#define PIN_PWMA        GPIO_Pin_8      /* TIM1_CH1 -> 左电机 */
#define PIN_PWMB_PORT   GPIOA
#define PIN_PWMB        GPIO_Pin_9      /* TIM1_CH2 -> 右电机 */
#define PIN_AIN1_PORT   GPIOB
#define PIN_AIN1        GPIO_Pin_13
#define PIN_AIN2_PORT   GPIOB
#define PIN_AIN2        GPIO_Pin_14
#define PIN_BIN1_PORT   GPIOA
#define PIN_BIN1        GPIO_Pin_4
#define PIN_BIN2_PORT   GPIOA
#define PIN_BIN2        GPIO_Pin_10
#define PIN_STBY_PORT   GPIOB
#define PIN_STBY        GPIO_Pin_15

/* --- 编码器 (定时器编码器模式) --- */
#define ENC_L_TIM       TIM3            /* PA6 / PA7 */
#define ENC_R_TIM       TIM2            /* PA0 / PA1 */

/* --- 灰度 (感为 8 路, 74HC4051 纯模拟版) --- */
#define PIN_GRAY_OUT_PORT  GPIOA
#define PIN_GRAY_OUT       GPIO_Pin_5   /* ★ 飞线: H3.3(OUT) -> PA5 ★ */
#define GRAY_ADC_CH        ADC_Channel_5
#define PIN_GRAY_AD_PORT   GPIOB
#define PIN_GRAY_AD0       GPIO_Pin_3
#define PIN_GRAY_AD1       GPIO_Pin_4
#define PIN_GRAY_AD2       GPIO_Pin_5

/* --- OLED (SSD1306 128x64, 软件 I2C) --- */
#define PIN_OLED_PORT   GPIOB
#define PIN_OLED_A      GPIO_Pin_11     /* 默认 SCL */
#define PIN_OLED_B      GPIO_Pin_10     /* 默认 SDA */
#define OLED_COL_OFFSET 0               /* 0.96" SSD1306 填 0; 1.3" SH1106 填 2 */

/* --- MPU6050 (软件 I2C) --- */
#define PIN_IMU_PORT    GPIOB
#define PIN_IMU_SCL     GPIO_Pin_6
#define PIN_IMU_SDA     GPIO_Pin_7

/* --- LED / 按键 --- */
#define PIN_LED_PORT    GPIOB
#define PIN_LED         GPIO_Pin_0      /* 高电平亮 */
#define LED_ON_LEVEL    1

#define PIN_KEY1_PORT   GPIOB
#define PIN_KEY1        GPIO_Pin_8      /* 模式 */
#define PIN_KEY2_PORT   GPIOB
#define PIN_KEY2        GPIO_Pin_9      /* 发车/停车 */
#define PIN_KEY3_PORT   GPIOB
#define PIN_KEY3        GPIO_Pin_12     /* 调速 */
#define PIN_KEY4_PORT   GPIOA
#define PIN_KEY4        GPIO_Pin_15     /* 短按:切屏  长按:灰度校准 */

/* --- 蓝牙 (USART2) --- */
#define BT_BAUDRATE     9600

/*============================================================================
 * 2. 机械常数 (默认值; 都能用蓝牙改并存进 Flash)
 *============================================================================*/
#define DEF_WHEEL_D_MM      65.0f   /* 轮胎直径 (OLED 上画的就是它) */
/* ★ 轮距 —— 2026-11-06 SPIN 实测写死 (左右 CPR 都按 1560 换算):
 *     第 2 次 112.6, 第 3 次 112.5 (两次几乎一样) -> 取 112.5, 和底盘图估的 ~120 吻合
 *     第 1 次 103 左右偏差大, 判断是那次地面打滑, 不采用 */
#define TRACK_W_MM          112.5f
/* ★ 编码器每圈计数 —— 2026-11-06 实测写死, 蓝牙/Flash 都改不了 ★
 *   MG513P30: 13 线 x 4 倍频 x 30 = 1560, 左右相同.
 *   决定性证据 (15:37): 陀螺锁航向直线跑 1000mm, 原始计数 L=7401 R=7496, 只差 1.3%,
 *     按 1560 算平均 975mm, 和实际 1000mm 差 2.5% -> 轮径 65 也基本准.
 *   曾经按原地转圈 (SPIN) 的结果把左轮改成 1456 (以为是 1:28), 那是转圈时停着的轮子
 *     侧滑造成的假象, 已改回. 直线测试才代表真实行驶.
 *   换了电机只改这两行 */
#define ENC_CPR_L           1560.0f     /* 左轮: 13 线 x 4 倍频 x 30 */
#define ENC_CPR_R           1560.0f     /* 右轮: 13 线 x 4 倍频 x 30 */
#define DEF_GRAY_PITCH_MM   12.0f   /* 灰度相邻探头间距, 拿尺子量 */
#define DEF_GRAY_AHEAD_MM   100.0f  /* 灰度探头在轮轴前方多远 */

#define ENC_DIR_L           (-1)    /* 参考平衡车: 两路读数都要取反才是"前进为正" */
#define ENC_DIR_R           (-1)
#define GRAY_DIR            (+1)    /* 黑线在车右侧时位置为正; 反了改 -1 */
/* ★ 陀螺仪安装 —— 2026-11-06 实测写死, 蓝牙/Flash 都改不了 ★
 *   模块平放, Z 轴朝上 (重力 Z=+1.2g); 右转 3 次原始 Z = -92.7/-91.3/-85.9 度,
 *   左转 3 次 = +89.7/+86.4/+90.8 度. 控制约定右转为正, 所以取反.
 *   以后换了模块或改了安装方向: 用 IMU 命令重测, 只改这两行. */
#define IMU_YAW_AXIS        2       /* 航向用哪个陀螺轴: 0=X 1=Y 2=Z */
#define GYRO_DIR            (-1.0f) /* 原始值右转为负 -> 取反 */

/*============================================================================
 * 3. 赛道 (题目: 两个半圆弧 R=40cm, A/B/C/D 四点)
 *
 *     A ───────── B          坐标: x 向右(A->B), y 向下(A->D)
 *    (             )         A(0,0)  B(W,0)  C(W,2R)  D(0,2R)
 *     D ───────── C          直线段地上 **没有黑线**, 只有两段半圆弧有线
 *============================================================================*/
/* ★★ 场地尺寸 —— 换场地只改这两行 (或蓝牙 FW:xxx / FR:xxx 再 SAVE, Flash 优先于这里) ★★
 *   FW = A 到 B 的直线距离 (两段弧线端点之间), mm
 *   FR = 圆弧半径, mm (题目约 400)
 *   不会量? 跑一次题1, 日志会打印 "FW 建议值"; 跑一次题2, 每段弧会打印 "FR 估计值".
 *   发 FIELD 可以查看当前值和据此算出的对角线角度/长度.
 *   2026-11-06: 用户场地实测 FW=1000; FR 待测 */
#define DEF_FIELD_W_MM      1000.0f
#define DEF_FIELD_R_MM      360.0f   /* 22:25 题3 通过 (80% 档 16.65 s) 时的值; 视频估 370~380, 题2 弧估 349~365 */
#define DEF_LAPS            4.0f    /* 第 4 题圈数 */

/*============================================================================
 * 4. 控制默认参数
 *============================================================================*/
#define CONTROL_MS          10      /* 控制周期 10ms */

#define DEF_V_STRAIGHT      400.0f  /* 直线(无线, 靠航向)速度 mm/s */
#define DEF_V_ARC           300.0f  /* 圆弧(循线)速度 mm/s */
#define DEF_V_APPROACH      220.0f  /* 直线末端 / 入弧 的减速速度 */
#define V_ABS_MAX           900.0f  /* 任何情况下的速度上限 */
#define ACCEL_MMPS2         1200.0f /* 加速度限制 (起步不窜, 不打滑) */
#define APPROACH_MM         300.0f  /* 直线最后这么多 mm 开始线性减速 (提前减速, 刹得住) */

/* 循线 PD: 输入偏差 mm, 输出角速度 rad/s */
#define DEF_LINE_KP         0.030f
#define DEF_LINE_KD         0.0020f
#define DEF_ARC_FF          1.00f   /* 圆弧曲率前馈系数 (v/R) */
/* 航向 PD: 输入航向误差 rad, 输出角速度 rad/s */
#define DEF_HEAD_KP         4.0f
#define DEF_HEAD_KD         0.15f
#define DEF_LOOKAHEAD_MM    150.0f  /* 直线段 LOS 前视距离 */
#define OMEGA_MAX           3.0f    /* 角速度命令上限 rad/s */
/* 航向环积分 (2026-11-06 22:08): 只有 P 时直线航向稳定偏 +1.5 度, 1m 偏 26mm, D 点擦边.
 * 只在 |误差| < HEAD_I_GATE_DEG 时积分, 出弧刚开始的大误差阶段不积分 (防饱和超调) */
#define HEAD_KI             3.0f    /* 1/s^2 */
#define HEAD_I_MAX          0.30f   /* rad/s */
#define HEAD_I_GATE_DEG     5.0f
/* 直线段用编码器在线修正陀螺零偏: 关闭 (2026-11-06 22:10).
 *   它假设左右轮计数完全对称. 实测直线上 左/右 编码器测速 = 0.994~0.996,
 *   仿真里只要 0.5% 不对称, 它就学到假零偏, 车在直线上慢慢转, 题3 B->D / 题2 C->D 擦边.
 *   关掉以后只靠发车倒计时 1 秒的静态零偏 (题3 仿真 9/9 通过). 题4 跑 4 圈如果漂, 再开 YSN */
#define GYRO_ONLINE_BIAS    0

/* 速度环: 每个轮子 前馈 + PI, 输出 PWM 百分比 */
#define DEF_SPD_KP          0.050f  /* %/(mm/s) */
#define DEF_SPD_KI          0.60f   /* %/mm */
#define DEF_SPD_FF          0.075f  /* %/(mm/s): 12V 空载 ~1250mm/s @100% */
#define SPD_I_MAX           30.0f   /* 积分限幅 % */

/*============================================================================
 * 5. ★ 防烧: 限幅 / 死区 / 斜率 / 堵转 ★
 *    MG513 12V 堵转电流 3.2A, TB6612 持续只有 1.2A(峰值 3.2A),
 *    所以 "堵转 + 满占空比" 就是烧驱动的标准姿势, 下面每一条都在防它.
 *============================================================================*/
#define DEF_PWM_LIMIT       80.0f   /* PWM 硬上限 % (蓝牙最多只能改到 PWM_LIMIT_CEIL) */
#define PWM_LIMIT_CEIL      95.0f
#define DEF_DEAD_L          8.0f    /* 左轮死区补偿 %: 低于它电机只嗡嗡发热不转 */
#define DEF_DEAD_R          8.0f
#define DEAD_MAX            30.0f
#define DEF_PWM_SLEW        4.0f    /* 每 10ms PWM 最多上升 4% (0->80% 需 200ms) */
#define PWM_MIN_OUT         0.5f    /* 命令小于它直接输出 0, 不在死区里嗡嗡 */
#define MOTOR_ALLOW_REVERSE 0       /* 题目"只能前进": 0 = 底层禁止反转 */

#define STALL_PWM           35.0f   /* PWM 超过它才判断堵转 */
#define STALL_SPEED         30.0f   /* 速度低于它 mm/s 算没转 */
#define STALL_MS            400     /* 持续这么久 -> 断电 */
#define ENC_WRONG_MS        250     /* 给正 PWM 却往后转 -> 编码器方向反了, 断电 */
#define ENC_MAX_SPEED       2500.0f /* 超过它是编码器干扰/接错 */
#define CTRL_HEARTBEAT_MS   60      /* 主循环超过这么久没跑控制 -> 中断里硬关电机 */
#define RUN_TIMEOUT_MS      150000UL/* 单次运行最长时间 */
#define LINE_LOST_HOLD_MS   500     /* 弧上中途丢线, 保持转向找线的最长时间 */
#define DEF_AIM_MM          50.0f   /* 直线终点向弧心内收 (见 track.c 说明) */
#define DEF_YAW_SNAP        0.0f    /* 出弧时陀螺航向向几何航向融合的比例 0~1; 0 = 完全信陀螺 (参考 A 做法) */
#define STRAIGHT_OVER_MM    150.0f  /* 直线超出 FW 这么多还没见线 -> 兜底停车/到点 (防冲出场地) */
#define STRAIGHT_OVER_FRAC  1.05f   /* 兜底 = 本段长 x 1.05 + 15cm (直线 1000mm 实测里程误差 <3%) */
#define STRAIGHT_LAST_MM    100.0f  /* 最后一段 (题1 的 A->B) 兜底更紧: 本段长 + 10cm 就停, 不冲出场地 */
#define LINE_MIN_TRAVEL_MM  200.0f  /* 直线: 离开起点线后至少走这么远, 再碰到线才算到点 */
#define LINE_HIT_FRAMES     4       /* 直线: 连续 40ms 压线才算碰到; 折痕/透印只闪 1~2 帧 (21:28 实测误判) */
#define LINE_LEAVE_MM       150.0f  /* 直线: 走了这么远还没压线, 也算"离开了起点线" (场地偏暗时用) */
#define LINE_ARM_FRAC       0.8f    /* 直线: 走过 80% 才认线; 50% 时在场地中线折痕处误判过 B (21:28) */
/* 弧段 (参考 A 的做法, 和半径 FR 无关):
 *   读到黑线就纯循迹; 连续全白 ARC_EXIT_WHITE_MS 并且本段已走 ARC_MIN_MM -> 出弧到点.
 *   还没走够 ARC_MIN_MM 就全白 = 中途丢线: 保持上一次的转向继续找, 超过 LINE_LOST_HOLD_MS 停车 */
#define ARC_EXIT_WHITE_MS   100.0f  /* 连续全白这么久 = 线尾 (参考 A 是 50 帧) */
#define ARC_MIN_MM          400.0f  /* 弧段至少走这么远才认线尾 (参考 A 用 3 秒) */
#define ARC_MAX_TURN_DEG    270.0f  /* 弧段转过这么多还没出弧 = 在空白处绕圈 -> 停车 (21:28 转了 340 度).
                                     * 题3 斜线入弧正常就要转 190~195 度 (22:25 实测), 220 余量太小 */
#define DEF_GUIDE_MODE      0.0f    /* 直线导航: 0 = 锁绝对航向 (5 份参考代码都这样), 1 = LOS 制导 */
#define HEADING_ERR_MAX     1.75f   /* 航向误差 > 100° 持续 0.5s -> 停车 */

/*============================================================================
 * 6. 灰度默认校准 (实测: 白 ~1.0V=1240 码, 黑 ~0.01V=10 码)
 *============================================================================*/
#define GRAY_N              8
#define GRAY_DEF_WHITE      1240
#define GRAY_DEF_BLACK      10
/* 校准门槛 —— 2026-11-06 按实测放宽 (见 开发变更记录.md):
 *   CH1 白 448~510 / 黑 174,  CH6 白 378~390 / 黑 168,  CH8 白 506~558 / 黑 163
 *   最差的 CH6 黑白差约 210, 白底最低 378; 下面两个门槛都比它低 1/3 以上.
 *   注意: 门槛放低后, OUT 悬空也可能通过, CAL 8/8 之后必须再用 GRAY 验证 */
#define GRAY_MIN_SPAN       120     /* 校准时白-黑小于它, 这一路不更新 (这一路没扫到黑线) */
#define GRAY_MIN_WHITE      250     /* 校准时白底最大值低于它, 这一路不更新 (探头太高 / 没接好) */
#define GRAY_SETTLE_US      25      /* 切通道后等 4051 + 采样电容建立 */
#define LINE_ON_TH          0.55f   /* 黑度 > 它: 这一路压线 */
#define LINE_OFF_TH         0.40f   /* 所有路黑度 < 它: 全白(丢线). 白底背景实测最高约 33% */
#define LINE_WEIGHT_TH      0.40f   /* 黑度 < 它不参与加权; 0.15 时背景噪声把 pos 拉到 +28mm, 车原地绕圈 */
/* 直线"碰到黑线"用边沿检测: 每路记一个背景黑度, 某一路比自己的背景黑 EDGE_DELTA 以上,
 * 并且绝对黑度 > EDGE_ABS, 才算碰到新线. 场地比校准白纸暗 / 某一路偏暗都不影响 */
#define GRAY_EDGE_DELTA     0.30f
#define GRAY_EDGE_ABS       0.45f

#endif /* __BOARD_H */
