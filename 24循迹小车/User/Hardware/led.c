/**
 ******************************************************************************
 * @file    led.c
 * @brief   LED 灯效状态机 + 按键消抖
 ******************************************************************************
 */
#include "led.h"
#include "timer.h"

static uint8_t  s_ev = LED_EV_IDLE;
static uint32_t s_t0 = 0;

static void LedWrite(uint8_t on)
{
    if (on == LED_ON_LEVEL) PIN_LED_PORT->BSHR = PIN_LED;
    else                    PIN_LED_PORT->BCR  = PIN_LED;
}

void Led_Init(void)
{
    GPIO_InitTypeDef g = {0};
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
    g.GPIO_Pin = PIN_LED; g.GPIO_Mode = GPIO_Mode_Out_PP; g.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(PIN_LED_PORT, &g);
    LedWrite(!LED_ON_LEVEL);
}

void Led_Event(uint8_t ev)
{
    s_ev = ev;
    s_t0 = Sys_Millis();
}

void Led_Task(void)
{
    uint32_t t = Sys_Millis() - s_t0;
    uint8_t on = 0;

    switch (s_ev)
    {
        case LED_EV_POINT:
            on = (t < 400);
            if (t >= 400) s_ev = LED_EV_IDLE;
            break;
        case LED_EV_START:
            on = (t < 120) || (t >= 240 && t < 360);
            if (t >= 480) s_ev = LED_EV_IDLE;
            break;
        case LED_EV_STOP:  on = (t < 2000); break;              /* 停车后一直保持到下次事件 */
        case LED_EV_FAULT: on = ((t / 80) & 1); break;
        case LED_EV_ARM:   on = ((t / 150) & 1); break;
        case LED_EV_CAL:   on = ((t / 50) & 1); break;
        default:           on = ((Sys_Millis() % 2000) < 60); break;   /* 心跳 */
    }
    LedWrite(on ? LED_ON_LEVEL : !LED_ON_LEVEL);
}

/*============================================================================
 * 按键: 内部上拉, 按下接地. 20ms 消抖, 800ms 长按
 *============================================================================*/
typedef struct { GPIO_TypeDef *port; uint16_t pin; } KeyPin_t;

static const KeyPin_t s_kp[4] = {
    { PIN_KEY1_PORT, PIN_KEY1 }, { PIN_KEY2_PORT, PIN_KEY2 },
    { PIN_KEY3_PORT, PIN_KEY3 }, { PIN_KEY4_PORT, PIN_KEY4 },
};
static uint16_t s_hold[4];
static uint8_t  s_evk[4], s_long_sent[4];

void Key_Init(void)
{
    GPIO_InitTypeDef g = {0};
    uint8_t i;
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB, ENABLE);
    g.GPIO_Mode = GPIO_Mode_IPU;            /* ★ 只做输入: 按键另一端是 GND */
    g.GPIO_Speed = GPIO_Speed_2MHz;
    for (i = 0; i < 4; i++)
    {
        g.GPIO_Pin = s_kp[i].pin;
        GPIO_Init(s_kp[i].port, &g);
    }
}

void Key_Scan(void)
{
    uint8_t i;
    for (i = 0; i < 4; i++)
    {
        uint8_t down = ((s_kp[i].port->INDR & s_kp[i].pin) == 0);
        if (down)
        {
            if (s_hold[i] < 60000) s_hold[i] += CONTROL_MS;
            if (s_hold[i] >= 800 && !s_long_sent[i])
            {
                s_long_sent[i] = 1;
                s_evk[i] = KEY_LONG;
            }
        }
        else
        {
            if (s_hold[i] >= 20 && !s_long_sent[i]) s_evk[i] = KEY_SHORT;
            s_hold[i] = 0;
            s_long_sent[i] = 0;
        }
    }
}

uint8_t Key_Get(uint8_t idx)
{
    uint8_t e;
    if (idx > 3) return KEY_NONE;
    e = s_evk[idx];
    s_evk[idx] = KEY_NONE;
    return e;
}
