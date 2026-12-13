/**
 ******************************************************************************
 * @file    oled.c
 * @brief   SSD1306 驱动 + 显存绘图
 ******************************************************************************
 */
#define OLED_CN_FONT_IMPL
#include "oled.h"
#include "i2c_soft.h"
#include "oledfont.h"

#define OLED_ADDR   0x78

static SI2C_t  s_bus = { PIN_OLED_PORT, PIN_OLED_A, PIN_OLED_B, 6 };
static uint8_t s_fb[8][128];
static uint8_t s_dirty = 0;         /* bit i = 第 i 页需要刷 */
static uint8_t s_ok = 0;
static uint8_t s_addr = OLED_ADDR;

static void Cmd(const uint8_t *c, uint8_t n)
{
    uint8_t i;
    SI2C_Start(&s_bus);
    SI2C_Write(&s_bus, s_addr);
    SI2C_Write(&s_bus, 0x00);               /* 后面全是命令 */
    for (i = 0; i < n; i++) SI2C_Write(&s_bus, c[i]);
    SI2C_Stop(&s_bus);
}

static void SendPage(uint8_t p)
{
    uint8_t i;
    uint8_t c[3];
    c[0] = (uint8_t)(0xB0 + p);
    c[1] = (uint8_t)(0x00 | (OLED_COL_OFFSET & 0x0F));
    c[2] = (uint8_t)(0x10 | (OLED_COL_OFFSET >> 4));
    Cmd(c, 3);

    SI2C_Start(&s_bus);
    SI2C_Write(&s_bus, s_addr);
    SI2C_Write(&s_bus, 0x40);               /* 后面全是数据 */
    for (i = 0; i < 128; i++) SI2C_Write(&s_bus, s_fb[p][i]);
    SI2C_Stop(&s_bus);
}

/* 依次试: 默认接法 / SCL-SDA 互换, 地址 0x78 / 0x7A */
static uint8_t Detect(void)
{
    uint8_t swap, a;
    for (swap = 0; swap < 2; swap++)
    {
        s_bus.scl = swap ? PIN_OLED_B : PIN_OLED_A;
        s_bus.sda = swap ? PIN_OLED_A : PIN_OLED_B;
        SI2C_Init(&s_bus);
        for (a = 0; a < 2; a++)
        {
            uint8_t addr = a ? 0x7A : 0x78;
            if (SI2C_Probe(&s_bus, addr)) { s_addr = addr; return 1; }
        }
    }
    /* 都没应答: 回到默认接法 (照样发, 万一模块没有上拉也许能亮) */
    s_bus.scl = PIN_OLED_A;
    s_bus.sda = PIN_OLED_B;
    SI2C_Init(&s_bus);
    s_addr = OLED_ADDR;
    return 0;
}

uint8_t OLED_Init(void)
{
    static const uint8_t init[] = {
        0xAE,               /* 关显示 */
        0xD5, 0x80,         /* 时钟 */
        0xA8, 0x3F,         /* 64 行 */
        0xD3, 0x00,         /* 无偏移 */
        0x40,               /* 起始行 0 */
        0x8D, 0x14,         /* 开电荷泵 */
        0x20, 0x02,         /* 页寻址 */
        0xA1, 0xC8,         /* 左右/上下翻转: 正常方向 */
        0xDA, 0x12,
        0x81, 0xCF,         /* 对比度 */
        0xD9, 0xF1,
        0xDB, 0x40,
        0xA4, 0xA6,         /* 正常显示, 不反色 */
        0xAF                /* 开显示 */
    };
    volatile uint32_t d;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
    for (d = 0; d < 200000; d++) { __asm volatile ("nop"); }   /* 等屏上电 */

    s_ok = Detect();
    Cmd(init, sizeof(init));
    OLED_Clear();
    for (d = 0; d < 8; d++) SendPage((uint8_t)d);
    s_dirty = 0;
    return s_ok;
}

uint8_t OLED_Ok(void) { return s_ok; }

void OLED_Clear(void)
{
    uint16_t i;
    uint8_t *p = &s_fb[0][0];
    for (i = 0; i < sizeof(s_fb); i++) p[i] = 0;
}

void OLED_Pixel(int16_t x, int16_t y, uint8_t on)
{
    if (x < 0 || x > 127 || y < 0 || y > 63) return;
    if (on) s_fb[y >> 3][x] |=  (uint8_t)(1 << (y & 7));
    else    s_fb[y >> 3][x] &= (uint8_t)~(1 << (y & 7));
}

void OLED_Line(int16_t x0, int16_t y0, int16_t x1, int16_t y1)
{
    int16_t dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);
    int16_t dy = (y1 > y0) ? (y0 - y1) : (y1 - y0);
    int16_t sx = (x0 < x1) ? 1 : -1, sy = (y0 < y1) ? 1 : -1;
    int16_t err = dx + dy, e2;
    for (;;)
    {
        OLED_Pixel(x0, y0, 1);
        if (x0 == x1 && y0 == y1) break;
        e2 = (int16_t)(2 * err);
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void OLED_Circle(int16_t cx, int16_t cy, int16_t r)
{
    int16_t x = r, y = 0, e = (int16_t)(1 - r);
    while (x >= y)
    {
        OLED_Pixel(cx + x, cy + y, 1); OLED_Pixel(cx - x, cy + y, 1);
        OLED_Pixel(cx + x, cy - y, 1); OLED_Pixel(cx - x, cy - y, 1);
        OLED_Pixel(cx + y, cy + x, 1); OLED_Pixel(cx - y, cy + x, 1);
        OLED_Pixel(cx + y, cy - x, 1); OLED_Pixel(cx - y, cy - x, 1);
        y++;
        if (e < 0) e += (int16_t)(2 * y + 1);
        else { x--; e += (int16_t)(2 * (y - x) + 1); }
    }
}

void OLED_FillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t on)
{
    int16_t i, j;
    for (j = y; j < y + h; j++)
        for (i = x; i < x + w; i++) OLED_Pixel(i, j, on);
}

void OLED_Rect(int16_t x, int16_t y, int16_t w, int16_t h)
{
    OLED_Line(x, y, (int16_t)(x + w - 1), y);
    OLED_Line(x, (int16_t)(y + h - 1), (int16_t)(x + w - 1), (int16_t)(y + h - 1));
    OLED_Line(x, y, x, (int16_t)(y + h - 1));
    OLED_Line((int16_t)(x + w - 1), y, (int16_t)(x + w - 1), (int16_t)(y + h - 1));
}

/* 返回写完后的 x */
uint8_t OLED_Str(uint8_t x, uint8_t page, const char *s)
{
    uint8_t i;
    if (page > 6) return x;
    while (*s)
    {
        uint8_t c = (uint8_t)*s++;
        if (c >= 1 && c <= CN_COUNT)                /* 汉字 16x16 */
        {
            const uint8_t *g = CN_FONT[c - 1];
            if (x > 112) break;
            for (i = 0; i < 16; i++)
            {
                s_fb[page][x + i]     = g[i];
                s_fb[page + 1][x + i] = g[16 + i];
            }
            x += 16;
        }
        else                                        /* ASCII 8x16 */
        {
            const uint8_t *g;
            if (c < 0x20 || c > 0x7E) c = '?';
            if (x > 120) break;
            g = &F8X16[(c - 0x20) * 16];
            for (i = 0; i < 8; i++)
            {
                s_fb[page][x + i]     = g[i];
                s_fb[page + 1][x + i] = g[8 + i];
            }
            x += 8;
        }
    }
    return x;
}

void OLED_Num(uint8_t x, uint8_t page, int32_t v, uint8_t width, uint8_t sign)
{
    char buf[12];
    int8_t i = (int8_t)width;
    uint32_t u;
    uint8_t neg = (v < 0);

    if (width > 10) width = 10;
    u = neg ? (uint32_t)(-v) : (uint32_t)v;
    buf[width] = 0;
    i = (int8_t)(width - 1);
    do { buf[i--] = (char)('0' + u % 10); u /= 10; } while (u && i >= 0);
    while (i >= 0) buf[i--] = ' ';
    if (sign)
    {
        /* 把符号放在最高位前面一格 */
        for (i = 0; i < (int8_t)width && buf[i] == ' '; i++) {}
        if (i > 0) buf[i - 1] = neg ? '-' : '+';
        else buf[0] = neg ? '-' : '+';
    }
    OLED_Str(x, page, buf);
}

void OLED_Invert(uint8_t on)
{
    uint8_t c = on ? 0xA7 : 0xA6;
    Cmd(&c, 1);
}

void OLED_Flush(void) { s_dirty = 0xFF; }

void OLED_Task(void)
{
    uint8_t p;
    if (!s_dirty) return;
    for (p = 0; p < 8; p++)
    {
        if (s_dirty & (1 << p))
        {
            SendPage(p);
            s_dirty &= (uint8_t)~(1 << p);
            return;                                 /* 一次只推一页 */
        }
    }
}
