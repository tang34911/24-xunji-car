/**
 ******************************************************************************
 * @file    motor.c
 * @brief   TB6612FNG 驱动: TIM1 CH1(PA8)=PWMA 左, CH2(PA9)=PWMB 右, 20kHz
 *
 *  方向约定沿用参考平衡车 (同一底盘):
 *    左(A) 前进: AIN1=0 AIN2=1      右(B) 前进: BIN1=1 BIN2=0
 *  某个轮子转反了 -> 对调该电机两根线, 或改下面 L_FWD_* / R_FWD_* 宏
 ******************************************************************************
 */
#include "motor.h"
#include "params.h"

#define L_FWD_IN1   0
#define L_FWD_IN2   1
#define R_FWD_IN1   1
#define R_FWD_IN2   0

static uint16_t s_arr = 4799;           /* 定时器重装值, Init 里按时钟算 */
static volatile uint8_t s_enabled = 0;
static float s_out_l = 0.0f, s_out_r = 0.0f;   /* 当前实际输出 % (带符号) */
static int8_t s_dir_l = 0, s_dir_r = 0;         /* 当前方向 1/-1/0 */
static uint8_t s_braking = 0;                   /* 1 = 正在短路制动 */

static void PinWrite(GPIO_TypeDef *port, uint16_t pin, uint8_t v)
{
    if (v) port->BSHR = pin; else port->BCR = pin;
}

static float Clamp(float v, float lo, float hi)
{
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

void Motor_Init(void)
{
    GPIO_InitTypeDef g = {0};
    TIM_TimeBaseInitTypeDef tb = {0};
    TIM_OCInitTypeDef oc = {0};
    RCC_ClocksTypeDef clk;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB |
                           RCC_APB2Periph_TIM1, ENABLE);

    /* ★ 第一步: STBY 先输出低, 再配其它脚 -> 上电过程中电机绝不会动 */
    PIN_STBY_PORT->BCR = PIN_STBY;
    g.GPIO_Speed = GPIO_Speed_10MHz;
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Pin   = PIN_STBY;  GPIO_Init(PIN_STBY_PORT, &g);
    s_enabled = 0;

    /* 方向脚全部拉低 (= 停止) */
    PIN_AIN1_PORT->BCR = PIN_AIN1; PIN_AIN2_PORT->BCR = PIN_AIN2;
    PIN_BIN1_PORT->BCR = PIN_BIN1; PIN_BIN2_PORT->BCR = PIN_BIN2;
    g.GPIO_Pin = PIN_AIN1; GPIO_Init(PIN_AIN1_PORT, &g);
    g.GPIO_Pin = PIN_AIN2; GPIO_Init(PIN_AIN2_PORT, &g);
    g.GPIO_Pin = PIN_BIN1; GPIO_Init(PIN_BIN1_PORT, &g);
    g.GPIO_Pin = PIN_BIN2; GPIO_Init(PIN_BIN2_PORT, &g);

    /* TIM1 时钟 = PCLK2 (APB2 不分频) */
    RCC_GetClocksFreq(&clk);
    s_arr = (uint16_t)(clk.PCLK2_Frequency / 20000UL - 1);    /* 96MHz -> 4799 -> 20kHz */

    tb.TIM_Prescaler         = 0;
    tb.TIM_Period            = s_arr;
    tb.TIM_CounterMode       = TIM_CounterMode_Up;
    tb.TIM_ClockDivision     = TIM_CKD_DIV1;
    tb.TIM_RepetitionCounter = 0;
    TIM_TimeBaseInit(TIM1, &tb);

    oc.TIM_OCMode      = TIM_OCMode_PWM1;
    oc.TIM_OutputState = TIM_OutputState_Enable;
    oc.TIM_Pulse       = 0;                     /* 占空比 0 起步 */
    oc.TIM_OCPolarity  = TIM_OCPolarity_High;
    oc.TIM_OCIdleState = TIM_OCIdleState_Reset;
    TIM_OC1Init(TIM1, &oc);
    TIM_OC2Init(TIM1, &oc);
    TIM_OC1PreloadConfig(TIM1, TIM_OCPreload_Enable);
    TIM_OC2PreloadConfig(TIM1, TIM_OCPreload_Enable);
    TIM_ARRPreloadConfig(TIM1, ENABLE);

    /* CCR 已是 0, 这时才把 PA8/PA9 切成复用输出 */
    g.GPIO_Mode = GPIO_Mode_AF_PP;
    g.GPIO_Pin  = PIN_PWMA; GPIO_Init(PIN_PWMA_PORT, &g);
    g.GPIO_Pin  = PIN_PWMB; GPIO_Init(PIN_PWMB_PORT, &g);

    TIM_CtrlPWMOutputs(TIM1, ENABLE);           /* 高级定时器必须开 MOE */
    TIM_Cmd(TIM1, ENABLE);
}

void Motor_Enable(uint8_t on)
{
    if (on)
    {
        PIN_STBY_PORT->BSHR = PIN_STBY;
        s_enabled = 1;
    }
    else
    {
        Motor_HardOff();
    }
}

uint8_t Motor_IsEnabled(void) { return s_enabled; }

void Motor_HardOff(void)
{
    TIM1->CH1CVR = 0;
    TIM1->CH2CVR = 0;
    PIN_STBY_PORT->BCR = PIN_STBY;
    PIN_AIN1_PORT->BCR = PIN_AIN1; PIN_AIN2_PORT->BCR = PIN_AIN2;
    PIN_BIN1_PORT->BCR = PIN_BIN1; PIN_BIN2_PORT->BCR = PIN_BIN2;
    s_dir_l = s_dir_r = 0;
    s_braking = 0;
    s_enabled = 0;
    s_out_l = s_out_r = 0.0f;
}

/*----------------------------------------------------------------------------
 * 短路制动 (TB6612 真值表):
 *   IN1=1 IN2=1             -> 电机两端短路, 反电动势产生制动力, 车立刻停 (急刹)
 *   IN1/IN2 一高一低 PWM=0  -> 线圈断开, 车自由滑行 (旧版就是这样, 滑了 600mm)
 *   制动电流由电机自己的反电动势产生, 不从电池取电, 不会烧驱动;
 *   STBY 必须保持高电平, 否则 TB6612 输出高阻, 照样滑行.
 *--------------------------------------------------------------------------*/
void Motor_Brake(void)
{
    TIM1->CH1CVR = 0;
    TIM1->CH2CVR = 0;
    PIN_AIN1_PORT->BSHR = PIN_AIN1; PIN_AIN2_PORT->BSHR = PIN_AIN2;
    PIN_BIN1_PORT->BSHR = PIN_BIN1; PIN_BIN2_PORT->BSHR = PIN_BIN2;
    s_dir_l = s_dir_r = 0;              /* 下次再给 PWM 时会重新写方向 */
    s_out_l = s_out_r = 0.0f;
    s_braking = 1;
}

uint8_t Motor_IsBraking(void) { return s_braking; }

/* 一个轮子: 命令 % -> 限幅/死区/斜率 -> 实际输出 % */
static float Shape(float cmd, float prev, float dead)
{
    float lim  = Clamp(g_par.pwm_lim, 0.0f, PWM_LIMIT_CEIL);
    float slew = Clamp(g_par.slew, 0.5f, 20.0f);
    float mag, out;

    dead = Clamp(dead, 0.0f, DEAD_MAX);
    if (dead > lim) dead = lim;

#if !MOTOR_ALLOW_REVERSE
    if (cmd < 0.0f) cmd = 0.0f;
#endif
    cmd = Clamp(cmd, -lim, lim);
    mag = (cmd < 0.0f) ? -cmd : cmd;

    /* 死区补偿: (0, lim] 线性映射到 [dead, lim]; 太小的命令直接给 0 */
    if (mag < PWM_MIN_OUT) out = 0.0f;
    else out = dead + (lim - dead) * mag / ((lim > 0.0f) ? lim : 1.0f);
    if (cmd < 0.0f) out = -out;

    /* 斜率: 只限制 "绝对值变大", 减小立即生效 (保护优先) */
    if (out > 0.0f && prev >= 0.0f && out > prev + slew) out = prev + slew;
    if (out < 0.0f && prev <= 0.0f && out < prev - slew) out = prev - slew;
    /* 换向: 先回 0 一个周期 */
    if ((out > 0.0f && prev < 0.0f) || (out < 0.0f && prev > 0.0f)) out = 0.0f;

    return Clamp(out, -lim, lim);
}

static void Apply(uint8_t left, float out)
{
    int8_t dir = (out > 0.0f) ? 1 : ((out < 0.0f) ? -1 : 0);
    float  mag = (out < 0.0f) ? -out : out;
    uint16_t ccr = (uint16_t)(mag * (float)(s_arr + 1) / 100.0f);

    if (ccr > s_arr) ccr = s_arr;

    if (left)
    {
        if (dir != s_dir_l && dir != 0)
        {
            uint8_t fwd = (dir > 0);
            PinWrite(PIN_AIN1_PORT, PIN_AIN1, fwd ? L_FWD_IN1 : !L_FWD_IN1);
            PinWrite(PIN_AIN2_PORT, PIN_AIN2, fwd ? L_FWD_IN2 : !L_FWD_IN2);
            s_dir_l = dir;
        }
        TIM1->CH1CVR = ccr;
    }
    else
    {
        if (dir != s_dir_r && dir != 0)
        {
            uint8_t fwd = (dir > 0);
            PinWrite(PIN_BIN1_PORT, PIN_BIN1, fwd ? R_FWD_IN1 : !R_FWD_IN1);
            PinWrite(PIN_BIN2_PORT, PIN_BIN2, fwd ? R_FWD_IN2 : !R_FWD_IN2);
            s_dir_r = dir;
        }
        TIM1->CH2CVR = ccr;
    }
}

void Motor_Set(float left_pct, float right_pct)
{
    if (!s_enabled)
    {
        TIM1->CH1CVR = 0;
        TIM1->CH2CVR = 0;
        s_out_l = s_out_r = 0.0f;
        return;
    }
    if (s_braking)
    {
        if (left_pct < PWM_MIN_OUT && right_pct < PWM_MIN_OUT) return;   /* 保持刹车 */
        s_braking = 0;
    }
    s_out_l = Shape(left_pct,  s_out_l, g_par.dead_l);
    s_out_r = Shape(right_pct, s_out_r, g_par.dead_r);
    Apply(1, s_out_l);
    Apply(0, s_out_r);
}

float Motor_GetOutL(void) { return s_out_l; }
float Motor_GetOutR(void) { return s_out_r; }
