/**
 ******************************************************************************
 * @file    ui.c
 * @brief   OLED 界面绘制
 ******************************************************************************
 */
#include "ui.h"
#include "oled.h"
#include "timer.h"
#include "control.h"
#include "params.h"
#include "gray.h"
#include "imu.h"
#include "motor.h"
#include "track.h"

#define UI_PERIOD_MS    100
#define PAGE_N          2

static uint8_t  s_page = 0;
static uint32_t s_t_draw = 0, s_inv_until = 0;
static uint8_t  s_inv = 0;

/*---------------------------------------------------------------------------
 * 小工具: 整数 -> 定宽字符串
 *---------------------------------------------------------------------------*/
static char *PutInt(char *p, int32_t v, uint8_t width, uint8_t sign)
{
    char tmp[12];
    uint8_t n = 0, neg = (v < 0);
    uint32_t u = neg ? (uint32_t)(-v) : (uint32_t)v;
    do { tmp[n++] = (char)('0' + u % 10); u /= 10; } while (u && n < 10);
    if (sign) tmp[n++] = neg ? '-' : '+';
    else if (neg) tmp[n++] = '-';
    while (n < width) tmp[n++] = ' ';
    while (n) *p++ = tmp[--n];
    *p = 0;
    return p;
}

static char *PutStr(char *p, const char *s)
{
    while (*s) *p++ = *s++;
    *p = 0;
    return p;
}

/* 秒, 1 位小数: "12.3s" */
static char *PutSec(char *p, uint32_t ms)
{
    uint32_t ds = (ms + 50) / 100;
    if (ds > 9999) ds = 9999;
    p = PutInt(p, (int32_t)(ds / 10), 0, 0);
    *p++ = '.';
    *p++ = (char)('0' + ds % 10);
    *p++ = 's';
    *p = 0;
    return p;
}

/*---------------------------------------------------------------------------
 * 轮胎示意图: 32x32, 外胎(双圈) + 胎纹 + 轮辋 + 5 根辐条 + 直径标注箭头
 *---------------------------------------------------------------------------*/
static void DrawTire(int16_t x0, int16_t y0)
{
    int16_t cx = (int16_t)(x0 + 15), cy = (int16_t)(y0 + 15);
    uint8_t i;

    OLED_Circle(cx, cy, 15);
    OLED_Circle(cx, cy, 14);
    for (i = 0; i < 12; i++)                        /* 胎纹 */
    {
        float a = i * 0.5235988f;
        float c = F_Cos(a), s = F_Sin(a);
        OLED_Line((int16_t)(cx + 11.5f * c), (int16_t)(cy + 11.5f * s),
                  (int16_t)(cx + 13.5f * c), (int16_t)(cy + 13.5f * s));
    }
    OLED_Circle(cx, cy, 8);                         /* 轮辋 */
    for (i = 0; i < 5; i++)                         /* 辐条 */
    {
        float a = -1.5708f + i * 1.2566371f;
        OLED_Line((int16_t)(cx + 2.5f * F_Cos(a)), (int16_t)(cy + 2.5f * F_Sin(a)),
                  (int16_t)(cx + 7.5f * F_Cos(a)), (int16_t)(cy + 7.5f * F_Sin(a)));
    }
    OLED_FillRect((int16_t)(cx - 1), (int16_t)(cy - 1), 3, 3, 1);   /* 轴心 */

    /* 直径标注: 穿过圆心的水平线, 两端箭头顶到外胎 */
    OLED_FillRect((int16_t)(cx - 15), (int16_t)(cy - 1), 31, 3, 0); /* 先擦出一条白缝 */
    OLED_Line((int16_t)(cx - 14), cy, (int16_t)(cx + 14), cy);
    OLED_Line((int16_t)(cx - 14), cy, (int16_t)(cx - 11), (int16_t)(cy - 3));
    OLED_Line((int16_t)(cx - 14), cy, (int16_t)(cx - 11), (int16_t)(cy + 3));
    OLED_Line((int16_t)(cx + 14), cy, (int16_t)(cx + 11), (int16_t)(cy - 3));
    OLED_Line((int16_t)(cx + 14), cy, (int16_t)(cx + 11), (int16_t)(cy + 3));
}

/*---------------------------------------------------------------------------
 * 主屏
 *---------------------------------------------------------------------------*/
static void DrawMain(void)
{
    char buf[24], *p;
    uint8_t st = Control_State();

    /* 第 1 行: 嘻哈队 + 模式 + 状态 */
    OLED_Str(0, 0, CN_XI CN_HA CN_DUI);
    p = PutStr(buf, "M");
    p = PutInt(p, Control_GetMode(), 1, 0);
    *p++ = ' '; *p = 0;
    switch (st)
    {
        case ST_IDLE:  PutStr(p, "READY"); break;
        case ST_CAL:   PutStr(p, "CAL.."); break;
        case ST_ARM:   PutStr(p, "WAIT."); break;
        case ST_FAULT: p = PutStr(p, "ERR"); PutInt(p, Control_Fault(), 1, 0); break;
        case ST_TEST:  PutStr(p, "TEST."); break;
        case ST_SPIN:  PutStr(p, "SPIN."); break;
        default:       PutSec(p, Control_RunMs()); break;   /* 运行中 / 跑完: 用时 */
    }
    OLED_Str(56, 0, buf);

    /* 第 2 行: 左右轮速度 mm/s */
    OLED_Str(0, 2, CN_ZUO);
    PutInt(buf, (int32_t)Control_VL(), 4, 1);
    OLED_Str(16, 2, buf);
    OLED_Str(64, 2, CN_YOU);
    PutInt(buf, (int32_t)Control_VR(), 4, 1);
    OLED_Str(80, 2, buf);

    /* 第 3/4 行: 轮胎图片 + 直径 + 速度档 */
    DrawTire(0, 32);
    OLED_Str(36, 4, CN_LUN CN_TAI CN_ZHI CN_JING);
    p = PutInt(buf, (int32_t)(g_par.wheel_d + 0.5f), 0, 0);
    PutStr(p, "mm");
    OLED_Str(36, 6, buf);
    p = PutStr(buf, "V");
    p = PutInt(p, Control_GetSpeedPct(), 0, 0);
    PutStr(p, "%");
    OLED_Str(84, 6, buf);
}

/*---------------------------------------------------------------------------
 * 调试屏
 *---------------------------------------------------------------------------*/
static void DrawDebug(void)
{
    char buf[24], *p;
    const float *b = Gray_Black();
    const Pose_t *ps = Pose_Get();
    uint8_t i;

    /* 模式 / 圈 / 段 / 下一个点 / 航向来源 */
    p = PutStr(buf, "M");
    p = PutInt(p, Control_GetMode(), 1, 0);
    p = PutStr(p, " L");
    p = PutInt(p, Track_Lap(), 1, 0);
    p = PutStr(p, "/");
    p = PutInt(p, Track_LapTotal(), 1, 0);
    p = PutStr(p, " >");
    *p++ = Track_NextPoint(); *p = 0;
    p = PutStr(p, Imu_Ok() ? " G" : " E");
    OLED_Str(0, 0, buf);

    /* 8 路灰度柱: 越黑越高 */
    for (i = 0; i < GRAY_N; i++)
    {
        int16_t h = (int16_t)(b[i] * 15.0f + 0.5f);
        OLED_Rect((int16_t)(i * 16 + 1), 16, 14, 16);
        if (h > 0) OLED_FillRect((int16_t)(i * 16 + 2), (int16_t)(31 - h), 12, h, 1);
    }

    /* 航向角(度) + 线位置(mm) */
    p = PutStr(buf, "Y");
    p = PutInt(p, (int32_t)(F_Wrap(ps->yaw) * 57.29578f), 4, 1);
    p = PutStr(p, " P");
    PutInt(p, (int32_t)Gray_Pos(), 3, 1);
    OLED_Str(0, 4, buf);

    /* PWM 左右 + 故障名 */
    p = PutInt(buf, (int32_t)Motor_GetOutL(), 3, 0);
    *p++ = ' ';
    p = PutInt(p, (int32_t)Motor_GetOutR(), 3, 0);
    *p++ = ' ';
    PutStr(p, Control_FaultName(Control_Fault()));
    OLED_Str(0, 6, buf);
}

/*---------------------------------------------------------------------------
 * 接口
 *---------------------------------------------------------------------------*/
void UI_Init(void)
{
    OLED_Init();
    OLED_Clear();
    DrawMain();
    OLED_Flush();
}

void UI_NextPage(void)
{
    s_page = (uint8_t)((s_page + 1) % PAGE_N);
    s_t_draw = 0;
}

void UI_Prompt(uint16_t ms)
{
    s_inv_until = Sys_Millis() + ms;
    if (!s_inv) { OLED_Invert(1); s_inv = 1; }
}

void UI_Task(void)
{
    uint32_t now = Sys_Millis();

    if (s_inv && (int32_t)(now - s_inv_until) >= 0)
    {
        OLED_Invert(0);
        s_inv = 0;
    }

    if (now - s_t_draw >= UI_PERIOD_MS)
    {
        s_t_draw = now;
        OLED_Clear();
        if (s_page == 0) DrawMain(); else DrawDebug();
        OLED_Flush();
    }
    OLED_Task();
}
