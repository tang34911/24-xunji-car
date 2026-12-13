/**
 ******************************************************************************
 * @file    gray.c
 * @brief   8 路灰度采集 + 归一化 + 质心定位
 *
 *  时序: 切通道 -> 等 25us -> 丢 1 次 -> 平均 2 次  (单帧约 0.8ms)
 *  ADC : ADC1 通道 5, 12 位, 采样 239.5 周期 (源阻抗高必须拉长), ADCCLK=12MHz
 ******************************************************************************
 */
#include "gray.h"
#include "params.h"
#include "timer.h"
#include "bt.h"

static uint16_t s_raw[GRAY_N];
static float    s_b[GRAY_N];
static float    s_pos = 0.0f;
static uint8_t  s_on = 0, s_white = 1, s_cnt = 0;
static uint16_t s_cal_min[GRAY_N], s_cal_max[GRAY_N];
static float    s_bg[GRAY_N];          /* 边沿检测: 每路的背景黑度 */
static uint8_t  s_bg_ok = 0, s_edge_hit = 0;
static float    s_edge = 0.0f;         /* 本帧 8 路里最大的 (黑度 - 背景) */

void Gray_Init(void)
{
    GPIO_InitTypeDef g = {0};
    ADC_InitTypeDef  a = {0};
    uint32_t t0;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB |
                           RCC_APB2Periph_ADC1, ENABLE);
    RCC_ADCCLKConfig(RCC_PCLK2_Div8);                   /* 96/8 = 12MHz */

    g.GPIO_Speed = GPIO_Speed_10MHz;
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Pin   = PIN_GRAY_AD0 | PIN_GRAY_AD1 | PIN_GRAY_AD2;
    GPIO_Init(PIN_GRAY_AD_PORT, &g);
    PIN_GRAY_AD_PORT->BCR = PIN_GRAY_AD0 | PIN_GRAY_AD1 | PIN_GRAY_AD2;

    g.GPIO_Mode = GPIO_Mode_AIN;
    g.GPIO_Pin  = PIN_GRAY_OUT;
    GPIO_Init(PIN_GRAY_OUT_PORT, &g);

    ADC_DeInit(ADC1);
    a.ADC_Mode               = ADC_Mode_Independent;
    a.ADC_ScanConvMode       = DISABLE;
    a.ADC_ContinuousConvMode = DISABLE;
    a.ADC_ExternalTrigConv   = ADC_ExternalTrigConv_None;
    a.ADC_DataAlign          = ADC_DataAlign_Right;
    a.ADC_NbrOfChannel       = 1;
    ADC_Init(ADC1, &a);
    ADC_Cmd(ADC1, ENABLE);

    /* 校准 (带超时, 绝不死等) */
    ADC_BufferCmd(ADC1, DISABLE);
    ADC_ResetCalibration(ADC1);
    t0 = Sys_Millis();
    while (ADC_GetResetCalibrationStatus(ADC1) && (Sys_Millis() - t0) < 10);
    ADC_StartCalibration(ADC1);
    t0 = Sys_Millis();
    while (ADC_GetCalibrationStatus(ADC1) && (Sys_Millis() - t0) < 10);
    ADC_BufferCmd(ADC1, ENABLE);

    ADC_RegularChannelConfig(ADC1, GRAY_ADC_CH, 1, ADC_SampleTime_239Cycles5);
}

/* 单次转换, 约 21us; 超时返回 0xFFFF */
static uint16_t AdcOnce(void)
{
    uint16_t guard = 0;
    ADC_ClearFlag(ADC1, ADC_FLAG_EOC);
    ADC_SoftwareStartConvCmd(ADC1, ENABLE);
    while (!ADC_GetFlagStatus(ADC1, ADC_FLAG_EOC))
    {
        if (++guard > 20000) return 0xFFFF;
    }
    return (uint16_t)ADC_GetConversionValue(ADC1);
}

static void Select(uint8_t ch)
{
    uint32_t set = 0, clr = 0;
    if (ch & 1) set |= PIN_GRAY_AD0; else clr |= PIN_GRAY_AD0;
    if (ch & 2) set |= PIN_GRAY_AD1; else clr |= PIN_GRAY_AD1;
    if (ch & 4) set |= PIN_GRAY_AD2; else clr |= PIN_GRAY_AD2;
    /* BSHR 高 16 位清零, 低 16 位置位: 三根线同一拍切换, 不出现中间通道 */
    PIN_GRAY_AD_PORT->BSHR = set | (clr << 16);
}

uint8_t Gray_Update(void)
{
    uint8_t i;
    float sum = 0.0f, wsum = 0.0f, bmax = 0.0f;
    uint8_t cnt = 0;

    for (i = 0; i < GRAY_N; i++)
    {
        uint16_t v1, v2;
        Select(i);
        Sys_DelayUs(GRAY_SETTLE_US);
        if (AdcOnce() == 0xFFFF) return 0;      /* 丢第一次: 采样电容残留上一路 */
        v1 = AdcOnce();
        v2 = AdcOnce();
        if (v1 == 0xFFFF || v2 == 0xFFFF) return 0;
        s_raw[i] = (uint16_t)((v1 + v2) >> 1);
    }

    for (i = 0; i < GRAY_N; i++)
    {
        float w = (float)g_par.white[i];
        float k = (float)g_par.black[i];
        float span = w - k;
        float b;
        float x;

        if (span < 50.0f) span = 50.0f;         /* 防除零 */
        b = (w - (float)s_raw[i]) / span;       /* 黑线电压低 -> b 大 */
        if (b < 0.0f) b = 0.0f;
        if (b > 1.0f) b = 1.0f;
        s_b[i] = b;

        if (b > bmax) bmax = b;
        if (b > LINE_ON_TH) cnt++;
        if (b > LINE_WEIGHT_TH)
        {
            x = ((float)i - 3.5f) * g_par.pitch * (float)GRAY_DIR;
            sum  += b;
            wsum += b * x;
        }
    }

    s_cnt = cnt;
    if (sum > 0.05f) s_pos = wsum / sum;

    /* 迟滞: 进线要 > ON, 出线要所有路 < OFF, 中间保持 */
    if (bmax > LINE_ON_TH)       s_on = 1;
    else if (bmax < LINE_OFF_TH) s_on = 0;
    s_white = (bmax < LINE_OFF_TH);

    /* 边沿检测: 背景往下快跟 (离开线马上更新), 往上慢跟 (压到线时不会被"吃掉") */
    {
        float e = 0.0f;
        uint8_t hit = 0;
        for (i = 0; i < GRAY_N; i++)
        {
            float d;
            if (!s_bg_ok) s_bg[i] = s_b[i];
            d = s_b[i] - s_bg[i];
            if (d > e) e = d;
            if (d > GRAY_EDGE_DELTA && s_b[i] > GRAY_EDGE_ABS) hit = 1;
            if (d < 0.0f)                 s_bg[i] += 0.30f * d;
            else if (d < GRAY_EDGE_DELTA) s_bg[i] += 0.01f * d;
        }
        s_bg_ok = 1;
        s_edge = e;
        s_edge_hit = hit;
    }
    return 1;
}

void    Gray_EdgeReset(void) { s_bg_ok = 0; s_edge = 0.0f; s_edge_hit = 0; }
uint8_t Gray_EdgeHit(void)   { return s_edge_hit; }
float   Gray_Edge(void)      { return s_edge; }

const uint16_t *Gray_Raw(void)   { return s_raw; }
const float    *Gray_Black(void) { return s_b; }
float   Gray_Pos(void)      { return s_pos; }
uint8_t Gray_OnLine(void)   { return s_on; }
uint8_t Gray_AllWhite(void) { return s_white; }
uint8_t Gray_Count(void)    { return s_cnt; }

void Gray_CalBegin(void)
{
    uint8_t i;
    for (i = 0; i < GRAY_N; i++) { s_cal_min[i] = 4095; s_cal_max[i] = 0; }
}

void Gray_CalFeed(void)
{
    uint8_t i;
    for (i = 0; i < GRAY_N; i++)
    {
        if (s_raw[i] < s_cal_min[i]) s_cal_min[i] = s_raw[i];
        if (s_raw[i] > s_cal_max[i]) s_cal_max[i] = s_raw[i];
    }
}

/* 每一路都打印结果; 白黑差太小或白底太暗的一路不采用, 保留原来的值 */
uint8_t Gray_CalEnd(void)
{
    uint8_t i, ok = 0;
    for (i = 0; i < GRAY_N; i++)
    {
        uint16_t mx = s_cal_max[i], mn = s_cal_min[i];
        uint16_t span = (mx > mn) ? (uint16_t)(mx - mn) : 0;
        uint8_t  good = (span >= GRAY_MIN_SPAN) && (mx >= GRAY_MIN_WHITE);

        BT_Puts("  CH"); BT_PutInt(i + 1);
        BT_Puts(" 白="); BT_PutInt(mx);
        BT_Puts(" 黑="); BT_PutInt(mn);
        BT_Puts(" 差="); BT_PutInt(span);
        if (good)
        {
            g_par.white[i] = mx;
            g_par.black[i] = mn;
            ok++;
            BT_Puts("  OK\r\n");
        }
        else
        {
            BT_Puts(mx < GRAY_MIN_WHITE ? "  X 白底低于 250 (探头太高? 这一路没接好?)\r\n"
                                        : "  X 黑白差小于 120 (这一路没扫到黑线?)\r\n");
        }
    }
    return ok;
}
