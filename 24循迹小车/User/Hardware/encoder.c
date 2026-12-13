/**
 ******************************************************************************
 * @file    encoder.c
 * @brief   定时器编码器模式 (TI12, 4 倍频), 输入数字滤波
 ******************************************************************************
 */
#include "encoder.h"
#include "params.h"

#define SPEED_LPF   0.5f    /* 速度一阶低通系数 */

static uint16_t s_prev_l = 0, s_prev_r = 0;
static int32_t  s_total_l = 0, s_total_r = 0;
static float    s_dl = 0, s_dr = 0;
static float    s_vl = 0, s_vr = 0, s_raw_vl = 0, s_raw_vr = 0;

static void InitOne(TIM_TypeDef *tim)
{
    TIM_TimeBaseInitTypeDef tb = {0};
    TIM_ICInitTypeDef ic = {0};

    tb.TIM_Prescaler     = 0;
    tb.TIM_Period        = 0xFFFF;
    tb.TIM_CounterMode   = TIM_CounterMode_Up;
    tb.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseInit(tim, &tb);

    TIM_EncoderInterfaceConfig(tim, TIM_EncoderMode_TI12,
                               TIM_ICPolarity_Rising, TIM_ICPolarity_Rising);
    TIM_ICStructInit(&ic);
    ic.TIM_ICFilter = 6;            /* 滤掉电机 PWM 耦合进来的毛刺 */
    ic.TIM_Channel  = TIM_Channel_1; TIM_ICInit(tim, &ic);
    ic.TIM_Channel  = TIM_Channel_2; TIM_ICInit(tim, &ic);

    TIM_SetCounter(tim, 0);
    TIM_Cmd(tim, ENABLE);
}

void Encoder_Init(void)
{
    GPIO_InitTypeDef g = {0};

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2 | RCC_APB1Periph_TIM3, ENABLE);

    g.GPIO_Speed = GPIO_Speed_10MHz;
    g.GPIO_Mode  = GPIO_Mode_IPU;                       /* 霍尔开漏输出, 开内部上拉 */
    g.GPIO_Pin   = GPIO_Pin_0 | GPIO_Pin_1;             /* 右: TIM2 CH1/CH2 */
    GPIO_Init(GPIOA, &g);
    g.GPIO_Pin   = GPIO_Pin_6 | GPIO_Pin_7;             /* 左: TIM3 CH1/CH2 */
    GPIO_Init(GPIOA, &g);

    InitOne(ENC_L_TIM);
    InitOne(ENC_R_TIM);
    s_prev_l = 0;
    s_prev_r = 0;
}

/* 每个轮子单独换算: 两个电机减速比不同 (board.h ENC_CPR_L / ENC_CPR_R) */
float Encoder_MmPerCountL(void) { return 3.14159265f * g_par.wheel_d / ENC_CPR_L; }
float Encoder_MmPerCountR(void) { return 3.14159265f * g_par.wheel_d / ENC_CPR_R; }

void Encoder_Update(float dt)
{
    uint16_t cl = (uint16_t)ENC_L_TIM->CNT;
    uint16_t cr = (uint16_t)ENC_R_TIM->CNT;
    int16_t  nl = (int16_t)(cl - s_prev_l) * ENC_DIR_L;  /* 16 位回绕自动正确 */
    int16_t  nr = (int16_t)(cr - s_prev_r) * ENC_DIR_R;
    float    kl = Encoder_MmPerCountL(), kr = Encoder_MmPerCountR();

    s_prev_l = cl;
    s_prev_r = cr;
    s_total_l += nl;
    s_total_r += nr;

    s_dl = nl * kl;
    s_dr = nr * kr;
    if (dt < 0.001f) dt = 0.001f;
    s_raw_vl = s_dl / dt;
    s_raw_vr = s_dr / dt;
    s_vl += SPEED_LPF * (s_raw_vl - s_vl);
    s_vr += SPEED_LPF * (s_raw_vr - s_vr);
}

float   Encoder_GetDL(void)     { return s_dl; }
float   Encoder_GetDR(void)     { return s_dr; }
float   Encoder_GetVL(void)     { return s_vl; }
float   Encoder_GetVR(void)     { return s_vr; }
float   Encoder_GetRawVL(void)  { return s_raw_vl; }
float   Encoder_GetRawVR(void)  { return s_raw_vr; }
int32_t Encoder_GetTotalL(void) { return s_total_l; }
int32_t Encoder_GetTotalR(void) { return s_total_r; }
void    Encoder_ClearTotal(void){ s_total_l = 0; s_total_r = 0; }
