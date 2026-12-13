/**
 ******************************************************************************
 * @file    params.c
 * @brief   参数默认值 / 范围表 / Flash 读写
 *
 *  ★ CH32V203 擦除后的 Flash 读出来不是 0xFF (是 0xE339 花样),
 *    所以用 魔数 + 版本 + 校验和 判断有效, 不能用"是不是 0xFFFFFFFF".
 ******************************************************************************
 */
#include "params.h"
#include <string.h>

#define PAR_MAGIC    0x58484431UL        /* "XHD1" 嘻哈队 */
#define PAR_VERSION  8UL
#define PAR_V5_SIZE  (sizeof(Params_t) - 4 * sizeof(float))   /* 旧版没有末尾 4 个 float */
#define PAR_ADDR     (0x08000000UL + 64UL * 1024UL - 4096UL)   /* 最后 4K 页 */

Params_t g_par;

/* 2026-11-06 measured baseline; also used when old calibration is invalid. */
static const uint16_t s_white[GRAY_N] = {431, 1081, 544, 564, 658, 350, 664, 504};
static const uint16_t s_black[GRAY_N] = {138, 150, 144, 146, 145, 146, 148, 144};

static void RestoreFieldCalibration(void)
{
    memcpy(g_par.white, s_white, sizeof(s_white));
    memcpy(g_par.black, s_black, sizeof(s_black));
    g_par.field_w = DEF_FIELD_W_MM;
}

static const ParamItem_t s_tab[] = {
    { "VS",   &g_par.v_str,   50,  V_ABS_MAX, "直线速度 mm/s" },
    { "VA",   &g_par.v_arc,   50,  V_ABS_MAX, "圆弧速度 mm/s" },
    { "VP",   &g_par.v_appr,  50,  600,  "进弧减速 mm/s" },
    { "LKP",  &g_par.lkp,     0,   0.5f, "循线P rad/s/mm" },
    { "LKD",  &g_par.lkd,     0,   0.05f,"循线D" },
    { "AFF",  &g_par.arc_ff,  0,   2.0f, "弧曲率前馈" },
    { "HKP",  &g_par.hkp,     0,   30,   "航向P 1/s" },
    { "HKD",  &g_par.hkd,     0,   3,    "航向D" },
    { "LOS",  &g_par.los,     30,  600,  "前视距离 mm" },
    { "SKP",  &g_par.skp,     0,   1,    "速度P %/(mm/s)" },
    { "SKI",  &g_par.ski,     0,   10,   "速度I %/mm" },
    { "SFF",  &g_par.sff,     0,   0.2f, "速度前馈 %/(mm/s)" },
    { "PWM",  &g_par.pwm_lim, 10,  PWM_LIMIT_CEIL, "PWM上限 %" },
    { "DZL",  &g_par.dead_l,  0,   DEAD_MAX, "左死区 %" },
    { "DZR",  &g_par.dead_r,  0,   DEAD_MAX, "右死区 %" },
    { "SLEW", &g_par.slew,    0.5f,20,   "PWM斜率 %/10ms" },
    { "WD",   &g_par.wheel_d, 20,  200,  "轮径 mm" },
    { "PIT",  &g_par.pitch,   3,   30,   "灰度间距 mm" },
    { "AHD",  &g_par.ahead,   0,   300,  "灰度前伸 mm" },
    { "FW",   &g_par.field_w, 300, 3000, "AB长 mm" },
    { "FR",   &g_par.field_r, 100, 1000, "弧半径 mm" },
    { "LAPS", &g_par.laps,    1,   9,    "题4圈数" },
    { "AIM",  &g_par.aim,     0,   150,  "终点内收 mm" },
    { "YSN",  &g_par.yaw_snap,0,   1,    "出弧航向校正比例" },
    { "GDM",  &g_par.guide,   0,   1,    "直线导航 0=锁航向 1=LOS" },
    { "T1",   &g_par.trim1,  -15,  15,   "第1条直线航向微调 度" },
    { "T2",   &g_par.trim2,  -15,  15,   "第2条直线航向微调 度" },
    { "LT",   &g_par.trim_lap,-5,  5,    "题4每圈追加微调 度" },
};
#define TAB_N  (sizeof(s_tab) / sizeof(s_tab[0]))

static uint32_t CheckSumLen(const void *p, uint32_t bytes)
{
    const uint32_t *w = (const uint32_t *)p;
    uint32_t n = bytes / 4;
    uint32_t s = 0x12345678UL, i;
    for (i = 0; i < n; i++) s = (s ^ w[i]) * 16777619UL + i;
    return s;
}

static uint32_t CheckSum(const Params_t *p) { return CheckSumLen(p, sizeof(Params_t) - 4); }

void Params_Default(void)
{
    memset(&g_par, 0, sizeof(g_par));
    g_par.magic   = PAR_MAGIC;
    g_par.version = PAR_VERSION;
    g_par.v_str   = DEF_V_STRAIGHT;
    g_par.v_arc   = DEF_V_ARC;
    g_par.v_appr  = DEF_V_APPROACH;
    g_par.lkp     = DEF_LINE_KP;
    g_par.lkd     = DEF_LINE_KD;
    g_par.arc_ff  = DEF_ARC_FF;
    g_par.hkp     = DEF_HEAD_KP;
    g_par.hkd     = DEF_HEAD_KD;
    g_par.los     = DEF_LOOKAHEAD_MM;
    g_par.skp     = DEF_SPD_KP;
    g_par.ski     = DEF_SPD_KI;
    g_par.sff     = DEF_SPD_FF;
    g_par.pwm_lim = DEF_PWM_LIMIT;
    g_par.dead_l  = DEF_DEAD_L;
    g_par.dead_r  = DEF_DEAD_R;
    g_par.slew    = DEF_PWM_SLEW;
    g_par.wheel_d = DEF_WHEEL_D_MM;
    g_par.reserved2 = 0;
    g_par.reserved1 = 0;
    g_par.pitch   = DEF_GRAY_PITCH_MM;
    g_par.ahead   = DEF_GRAY_AHEAD_MM;
    g_par.reserved0 = 0;
    g_par.field_w = DEF_FIELD_W_MM;
    g_par.field_r = DEF_FIELD_R_MM;
    g_par.laps    = DEF_LAPS;
    g_par.aim     = DEF_AIM_MM;
    g_par.yaw_snap= DEF_YAW_SNAP;
    g_par.guide   = DEF_GUIDE_MODE;
    g_par.trim1   = 0;
    g_par.trim2   = 0;
    g_par.trim_lap= 0;
    RestoreFieldCalibration();
}

void Params_Sanitize(void)
{
    uint8_t i;
    for (i = 0; i < TAB_N; i++)
    {
        float v = *s_tab[i].val;
        if (!(v == v)) v = s_tab[i].min;           /* NaN */
        if (v < s_tab[i].min) v = s_tab[i].min;
        if (v > s_tab[i].max) v = s_tab[i].max;
        *s_tab[i].val = v;
    }
    for (i = 0; i < GRAY_N; i++)
    {
        if (g_par.white[i] > 4095 || g_par.black[i] >= g_par.white[i] ||
            (g_par.white[i] - g_par.black[i]) < 50)
        {
            g_par.white[i] = s_white[i];
            g_par.black[i] = s_black[i];
        }
    }
}

uint8_t Params_Load(void)
{
    const Params_t *f = (const Params_t *)PAR_ADDR;

    /* v5 lacks four trailing floats. Keep tuning, replace obsolete field calibration. */
    if (f->magic == PAR_MAGIC && f->version == 5UL &&
        *(const uint32_t *)(PAR_ADDR + PAR_V5_SIZE - 4) == CheckSumLen(f, PAR_V5_SIZE - 4))
    {
        memcpy(&g_par, f, PAR_V5_SIZE - 4);
        g_par.version  = PAR_VERSION;
        g_par.guide    = DEF_GUIDE_MODE;
        g_par.trim1    = 0;
        g_par.trim2    = 0;
        g_par.trim_lap = 0;
        RestoreFieldCalibration();
        Params_Sanitize();
        return 3;
    }
    if (f->magic == PAR_MAGIC && f->version == 6UL && f->sum == CheckSum(f))
    {
        memcpy(&g_par, f, sizeof(Params_t));
        g_par.version = PAR_VERSION;
        RestoreFieldCalibration();
        Params_Sanitize();
        return 3;
    }
    /* v7: 结构完全相同. 保留所有调参, 但场地 FR 换成 22:25 题3 通过时的 360, 灰度恢复实测值 */
    if (f->magic == PAR_MAGIC && f->version == 7UL && f->sum == CheckSum(f))
    {
        memcpy(&g_par, f, sizeof(Params_t));
        g_par.version = PAR_VERSION;
        g_par.field_r = DEF_FIELD_R_MM;
        RestoreFieldCalibration();
        Params_Sanitize();
        return 3;
    }
    if (f->magic != PAR_MAGIC || f->version != PAR_VERSION) return 0;
    if (f->sum != CheckSum(f)) return 0;
    memcpy(&g_par, f, sizeof(Params_t));
    Params_Sanitize();
    return 1;
}

uint8_t Params_Save(void)
{
    const uint32_t *w;
    uint32_t i, n;
    FLASH_Status st;

    Params_Sanitize();
    g_par.magic   = PAR_MAGIC;
    g_par.version = PAR_VERSION;
    g_par.sum     = CheckSum(&g_par);

    w = (const uint32_t *)&g_par;
    n = sizeof(Params_t) / 4;

    FLASH_Unlock();
    st = FLASH_ErasePage(PAR_ADDR);
    for (i = 0; i < n && st == FLASH_COMPLETE; i++)
    {
        st = FLASH_ProgramWord(PAR_ADDR + i * 4, w[i]);
    }
    FLASH_Lock();

    if (st != FLASH_COMPLETE) return 0;
    return memcmp((const void *)PAR_ADDR, &g_par, sizeof(Params_t)) == 0;
}

uint8_t Params_Count(void) { return (uint8_t)TAB_N; }

const ParamItem_t *Params_Item(uint8_t i)
{
    return (i < TAB_N) ? &s_tab[i] : 0;
}

const ParamItem_t *Params_Find(const char *name)
{
    uint8_t i;
    for (i = 0; i < TAB_N; i++)
        if (strcmp(name, s_tab[i].name) == 0) return &s_tab[i];
    return 0;
}

float Params_Set(const ParamItem_t *it, float v)
{
    if (!(v == v)) v = it->min;
    if (v < it->min) v = it->min;
    if (v > it->max) v = it->max;
    *it->val = v;
    return v;
}
