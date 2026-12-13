/**
 ******************************************************************************
 * @file    timer.c
 * @brief   TIM4 1ms 系统节拍 + 心跳保护 + 独立看门狗
 ******************************************************************************
 */
#include "timer.h"
#include "motor.h"

static volatile uint32_t s_ms = 0;
static volatile uint8_t  s_ctrl_flag = 0;
static volatile uint32_t s_last_beat = 0;
static uint8_t           s_ctrl_div = 0;

void TIM4_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));

void Sys_Init(void)
{
    TIM_TimeBaseInitTypeDef tb = {0};
    NVIC_InitTypeDef nv = {0};
    RCC_ClocksTypeDef clk;
    uint32_t tclk;

    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM4, ENABLE);
    RCC_GetClocksFreq(&clk);
    /* APB1 分频不为 1 时, 定时器时钟 = PCLK1 x 2 */
    tclk = (clk.PCLK1_Frequency == clk.HCLK_Frequency) ? clk.PCLK1_Frequency
                                                       : clk.PCLK1_Frequency * 2;

    tb.TIM_Prescaler     = (uint16_t)(tclk / 1000000UL - 1);   /* 1MHz */
    tb.TIM_Period        = 1000 - 1;                           /* 1ms */
    tb.TIM_CounterMode   = TIM_CounterMode_Up;
    tb.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseInit(TIM4, &tb);

    TIM_ClearITPendingBit(TIM4, TIM_IT_Update);
    TIM_ITConfig(TIM4, TIM_IT_Update, ENABLE);

    nv.NVIC_IRQChannel                   = TIM4_IRQn;
    nv.NVIC_IRQChannelPreemptionPriority = 1;
    nv.NVIC_IRQChannelSubPriority        = 0;
    nv.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&nv);

    TIM_Cmd(TIM4, ENABLE);
}

void TIM4_IRQHandler(void)
{
    if (TIM_GetITStatus(TIM4, TIM_IT_Update) != RESET)
    {
        TIM_ClearITPendingBit(TIM4, TIM_IT_Update);
        s_ms++;

        if (++s_ctrl_div >= CONTROL_MS)
        {
            s_ctrl_div = 0;
            s_ctrl_flag = 1;
        }

        /* ★ 心跳保护: 主循环卡死(比如 I2C 死等)时, 电机不能带着最后一次 PWM 一直冲 */
        if (Motor_IsEnabled() && (uint32_t)(s_ms - s_last_beat) > CTRL_HEARTBEAT_MS)
        {
            Motor_HardOff();
        }
    }
}

uint32_t Sys_Millis(void) { return s_ms; }

void Sys_DelayUs(uint16_t us)
{
    uint16_t start = (uint16_t)TIM4->CNT;
    uint16_t pass  = 0;
    uint16_t now;

    if (us >= 1000) us = 999;
    while (pass < us)
    {
        now = (uint16_t)TIM4->CNT;
        pass = (now >= start) ? (now - start) : (uint16_t)(now + 1000 - start);
    }
}

void Sys_DelayMs(uint32_t ms)
{
    uint32_t t0 = s_ms;
    while ((uint32_t)(s_ms - t0) < ms)
    {
        Sys_Heartbeat();
        Sys_WatchdogFeed();
    }
}

uint8_t Sys_TakeCtrlFlag(void)
{
    if (!s_ctrl_flag) return 0;
    s_ctrl_flag = 0;
    return 1;
}

void Sys_Heartbeat(void) { s_last_beat = s_ms; }

void Sys_WatchdogInit(void)
{
    /* LSI ~40kHz / 64 = 625Hz, 重装 625 -> 约 1s */
    IWDG_WriteAccessCmd(IWDG_WriteAccess_Enable);
    IWDG_SetPrescaler(IWDG_Prescaler_64);
    IWDG_SetReload(625);
    IWDG_ReloadCounter();
    IWDG_Enable();
}

void Sys_WatchdogFeed(void) { IWDG_ReloadCounter(); }
