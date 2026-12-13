/**
 ******************************************************************************
 * @file    bt.c
 * @brief   USART2 中断收发
 ******************************************************************************
 */
#include "bt.h"

#define RX_SZ   128
#define TX_SZ   512

static volatile uint8_t  s_rx[RX_SZ];
static volatile uint16_t s_rx_h = 0, s_rx_t = 0;
static volatile uint8_t  s_tx[TX_SZ];
static volatile uint16_t s_tx_h = 0, s_tx_t = 0;

void USART2_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));

void BT_Init(void)
{
    GPIO_InitTypeDef  g = {0};
    USART_InitTypeDef u = {0};
    NVIC_InitTypeDef  n = {0};

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART2, ENABLE);

    g.GPIO_Speed = GPIO_Speed_10MHz;
    g.GPIO_Pin   = GPIO_Pin_2;  g.GPIO_Mode = GPIO_Mode_AF_PP;  GPIO_Init(GPIOA, &g);
    g.GPIO_Pin   = GPIO_Pin_3;  g.GPIO_Mode = GPIO_Mode_IPU;    GPIO_Init(GPIOA, &g);

    u.USART_BaudRate            = BT_BAUDRATE;
    u.USART_WordLength          = USART_WordLength_8b;
    u.USART_StopBits            = USART_StopBits_1;
    u.USART_Parity              = USART_Parity_No;
    u.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    u.USART_Mode                = USART_Mode_Tx | USART_Mode_Rx;
    USART_Init(USART2, &u);

    USART_ITConfig(USART2, USART_IT_RXNE, ENABLE);

    n.NVIC_IRQChannel                   = USART2_IRQn;
    n.NVIC_IRQChannelPreemptionPriority = 1;     /* 和 TIM4 同级, 不嵌套 */
    n.NVIC_IRQChannelSubPriority        = 1;
    n.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&n);

    USART_Cmd(USART2, ENABLE);
}

void USART2_IRQHandler(void)
{
    if (USART_GetITStatus(USART2, USART_IT_RXNE) != RESET)
    {
        uint8_t c = (uint8_t)USART_ReceiveData(USART2);   /* 读 DATAR 同时清标志 */
        uint16_t nh = (uint16_t)((s_rx_h + 1) % RX_SZ);
        if (nh != s_rx_t) { s_rx[s_rx_h] = c; s_rx_h = nh; }
    }
    if (USART_GetITStatus(USART2, USART_IT_TXE) != RESET)
    {
        if (s_tx_t != s_tx_h)
        {
            USART_SendData(USART2, s_tx[s_tx_t]);
            s_tx_t = (uint16_t)((s_tx_t + 1) % TX_SZ);
        }
        else
        {
            USART_ITConfig(USART2, USART_IT_TXE, DISABLE);
        }
    }
    /* 溢出错误: 读一次 DATAR 清掉, 否则会一直进中断 */
    if (USART_GetFlagStatus(USART2, USART_FLAG_ORE) != RESET)
    {
        (void)USART_ReceiveData(USART2);
    }
}

int BT_GetChar(void)
{
    uint8_t c;
    if (s_rx_t == s_rx_h) return -1;
    c = s_rx[s_rx_t];
    s_rx_t = (uint16_t)((s_rx_t + 1) % RX_SZ);
    return c;
}

uint16_t BT_TxFree(void)
{
    uint16_t used = (uint16_t)((s_tx_h + TX_SZ - s_tx_t) % TX_SZ);
    return (uint16_t)(TX_SZ - 1 - used);
}

void BT_PutChar(char c)
{
    uint16_t nh = (uint16_t)((s_tx_h + 1) % TX_SZ);
    if (nh == s_tx_t) return;                   /* 满了就丢, 不等 */
    s_tx[s_tx_h] = (uint8_t)c;
    s_tx_h = nh;
    USART_ITConfig(USART2, USART_IT_TXE, ENABLE);
}

void BT_Puts(const char *s)
{
    while (*s) BT_PutChar(*s++);
}

void BT_PutInt(int32_t v)
{
    char buf[12];
    int8_t i = 0;
    uint32_t u;

    if (v < 0) { BT_PutChar('-'); u = (uint32_t)(-v); }
    else u = (uint32_t)v;
    do { buf[i++] = (char)('0' + u % 10); u /= 10; } while (u && i < 11);
    while (i > 0) BT_PutChar(buf[--i]);
}

void BT_PutFloat(float v, uint8_t dec)
{
    uint32_t scale = 1, frac;
    int32_t  ip;
    uint8_t  i;

    if (!(v == v)) { BT_Puts("nan"); return; }
    if (v < 0) { BT_PutChar('-'); v = -v; }
    for (i = 0; i < dec; i++) scale *= 10;
    v += 0.5f / (float)scale;                   /* 四舍五入 */
    if (v > 2.0e9f) { BT_Puts("big"); return; }
    ip = (int32_t)v;
    BT_PutInt(ip);
    if (dec == 0) return;
    BT_PutChar('.');
    frac = (uint32_t)((v - (float)ip) * (float)scale);
    for (i = dec; i > 0; i--)
    {
        uint32_t d = scale / 10;
        BT_PutChar((char)('0' + (frac / d) % 10));
        scale = d;
    }
}
