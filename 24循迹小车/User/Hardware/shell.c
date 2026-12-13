/**
 ******************************************************************************
 * @file    shell.c
 * @brief   蓝牙命令解析 + 遥测
 ******************************************************************************
 */
#include "shell.h"
#include "bt.h"
#include "params.h"
#include "control.h"
#include "timer.h"
#include "gray.h"
#include "imu.h"
#include "encoder.h"
#include "motor.h"
#include "track.h"
#include <string.h>

#define LINE_MAX    40

static char     s_line[LINE_MAX];
static uint8_t  s_len = 0;
static uint32_t s_t_last_char = 0;
static uint8_t  s_tel = 0;
static uint32_t s_t_tel = 0;
static uint8_t  s_list = 0xFF;      /* GET 分批发送: 下一个要发的参数序号, 0xFF = 没在发 */
static uint8_t  s_gscan = 0;
static uint32_t s_t_gscan0 = 0, s_t_gscan = 0;

/*---------------------------------------------------------------------------
 * 字符串 -> float (不用 atof, 省空间; 支持 -1.25 / .5 / 3)
 *---------------------------------------------------------------------------*/
static uint8_t ParseFloat(const char *s, float *out)
{
    float v = 0, frac = 0.1f;
    uint8_t neg = 0, any = 0, dot = 0;

    while (*s == ' ') s++;
    if (*s == '-') { neg = 1; s++; } else if (*s == '+') s++;
    for (; *s; s++)
    {
        if (*s >= '0' && *s <= '9')
        {
            any = 1;
            if (!dot) v = v * 10 + (*s - '0');
            else { v += (*s - '0') * frac; frac *= 0.1f; }
        }
        else if (*s == '.' && !dot) dot = 1;
        else break;
    }
    if (!any) return 0;
    *out = neg ? -v : v;
    return 1;
}

static void PrintParam(const ParamItem_t *it)
{
    BT_Puts(it->name);
    BT_PutChar(':');
    BT_PutFloat(*it->val, (*it->val != 0 && (*it->val < 0.1f && *it->val > -0.1f)) ? 4 : 3);
    BT_Puts("  ");
    BT_Puts(it->note);
    BT_Puts("\r\n");
}

static void Help(void)
{
    BT_Puts("== 嘻哈队 循迹小车 CH32V203 ==\r\n"
            "GO/STOP  M1~M4  CAL  SAVE LOAD DEF\r\n"
            "GET 参数表  TEL:1 曲线  SPD:100 速度档%  STAT 状态\r\n"
            "ODO 编码器  ZERO 清零  IMU  GRAY  MT:30 电机测试(架空)  FIELD 场地尺寸\r\n"
            "GSCAN:1 start gray scan / GSCAN:0 stop (5Hz, 120s max)\r\n"
            "GWB:1,431,138 set CH1 white/black in RAM; GRAY readback\r\n"
            "改参数: LKP:0.03  HKP:4  VS:400 ...\r\n");
}

/* 9600 波特率每秒只能发 ~960 字节, 一次全塞进发送缓冲会被截断.
 * 改成分批: 每次 Shell_Task 只在缓冲有空间时发一行, 发完为止; 期间暂停曲线回传 */
static void ListParams(void) { s_list = 0; }

static void ListTask(void)
{
    if (s_list == 0xFF) return;
    while (s_list < Params_Count() && BT_TxFree() > 80) PrintParam(Params_Item(s_list++));
    if (s_list >= Params_Count() && BT_TxFree() > 20) { BT_Puts("GET END\r\n"); s_list = 0xFF; }
}

static void PrintGray(void)
{
    const uint16_t *r = Gray_Raw();
    const float *b = Gray_Black();
    uint8_t i;
    BT_Puts("raw:");
    for (i = 0; i < GRAY_N; i++) { BT_PutChar(' '); BT_PutInt(r[i]); }
    BT_Puts("\r\nblk:");
    for (i = 0; i < GRAY_N; i++) { BT_PutChar(' '); BT_PutInt((int32_t)(b[i] * 100)); }
    BT_Puts("\r\nW/B:");
    for (i = 0; i < GRAY_N; i++)
    {
        BT_PutChar(' '); BT_PutInt(g_par.white[i]); BT_PutChar('/'); BT_PutInt(g_par.black[i]);
    }
    BT_Puts("\r\npos=");
    BT_PutFloat(Gray_Pos(), 1);
    BT_Puts("mm on=");
    BT_PutInt(Gray_OnLine());
    BT_Puts("\r\n");
}

/* S:状态,模式,用时ms,圈,总圈,已过点数,故障码,速度档%  —— 上位机解析用 */
static void Status(void)
{
    BT_Puts("S:");
    BT_PutInt(Control_State());     BT_PutChar(',');
    BT_PutInt(Control_GetMode());   BT_PutChar(',');
    BT_PutInt((int32_t)Control_RunMs()); BT_PutChar(',');
    BT_PutInt(Track_Lap());         BT_PutChar(',');
    BT_PutInt(Track_LapTotal());    BT_PutChar(',');
    BT_PutInt(Control_Points());    BT_PutChar(',');
    BT_PutInt(Control_Fault());     BT_PutChar(',');
    BT_PutInt(Control_GetSpeedPct());
    BT_Puts("\r\n");
}

static uint8_t Busy(void)
{
    uint8_t st = Control_State();
    if (st == ST_RUN || st == ST_ARM || st == ST_CAL || st == ST_TEST || st == ST_SPIN)
    {
        BT_Puts("ERR 运行中, 先 STOP\r\n");
        return 1;
    }
    return 0;
}

static void GrayScanStop(void)
{
    if (!s_gscan) return;
    s_gscan = 0;
    BT_Puts("GSCAN END\r\n");
}

/* At 9600 baud, a <=100-byte frame at 5Hz leaves room for command replies. */
static void GrayScanTask(void)
{
    uint32_t now = Sys_Millis();
    uint8_t i, st = Control_State();
    const uint16_t *r;
    const float *b;
    if (!s_gscan) return;
    if (st == ST_RUN || st == ST_ARM || st == ST_CAL || st == ST_TEST ||
        st == ST_SPIN || Control_Fault() == F_ADC || now - s_t_gscan0 >= 120000)
    {
        GrayScanStop();
        return;
    }
    if (now - s_t_gscan < 200 || s_list != 0xFF || BT_TxFree() < 128) return;
    s_t_gscan = now;
    r = Gray_Raw();
    b = Gray_Black();
    BT_Puts("G:");
    BT_PutInt((int32_t)(now - s_t_gscan0));
    for (i = 0; i < GRAY_N; i++) { BT_PutChar(','); BT_PutInt(r[i]); }
    for (i = 0; i < GRAY_N; i++) { BT_PutChar(','); BT_PutInt((int32_t)(b[i] * 100)); }
    BT_PutChar(','); BT_PutInt(Gray_OnLine());
    BT_Puts("\r\n");
}

/*---------------------------------------------------------------------------
 * 执行一行
 *---------------------------------------------------------------------------*/
static uint8_t ParseGrayCalibration(const char *s, uint16_t values[3])
{
    uint8_t i;
    if (!s) return 0;
    for (i = 0; i < 3; i++)
    {
        uint32_t value = 0;
        while (*s == ' ') s++;
        if (*s < '0' || *s > '9') return 0;
        while (*s >= '0' && *s <= '9')
        {
            value = value * 10 + (uint8_t)(*s++ - '0');
            if (value > 4095) return 0;
        }
        values[i] = (uint16_t)value;
        while (*s == ' ') s++;
        if (i < 2)
        {
            if (*s != ',') return 0;
            s++;
        }
    }
    return *s == 0;
}

static void Exec(char *line)
{
    char *name = line, *val = 0, *p;
    float v = 0;
    uint8_t has_v;
    const ParamItem_t *it;

    while (*name == ' ') name++;
    if (!*name) return;

    /* 拆 "名字:值" / "名字=值" / "名字 值", 名字转大写.
     * 也认中文全角冒号 "：" (UTF-8 = EF BC 9A) 和全角等号 "＝" (EF BC 9D) */
    for (p = name; *p; p++)
    {
        if ((uint8_t)p[0] == 0xEF && (uint8_t)p[1] == 0xBC &&
            ((uint8_t)p[2] == 0x9A || (uint8_t)p[2] == 0x9D))
        { *p = 0; val = p + 3; break; }
        if (*p == ':' || *p == '=' || *p == ' ') { *p = 0; val = p + 1; break; }
        if (*p >= 'a' && *p <= 'z') *p = (char)(*p - 32);
    }
    has_v = val ? ParseFloat(val, &v) : 0;

    /* 兼容 "M3" 写法 */
    if (name[0] == 'M' && name[1] >= '1' && name[1] <= '4' && name[2] == 0)
    {
        v = (float)(name[1] - '0'); has_v = 1; name = "MODE";
    }

    /*---------- 不带参数的命令 ----------*/
    if (!strcmp(name, "?") || !strcmp(name, "HELP")) { Help(); return; }
    if (!strcmp(name, "GET"))  { ListParams(); return; }
    if (!strcmp(name, "STOP") || !strcmp(name, "X")) { GrayScanStop(); Control_Stop(); BT_Puts("OK STOP\r\n"); return; }
    if (!strcmp(name, "GWB"))
    {
        uint16_t values[3];
        uint8_t ch;
        if (Busy()) return;
        if (s_gscan) { BT_Puts("ERR GSCAN active, send GSCAN:0\r\n"); return; }
        if (!ParseGrayCalibration(val, values))
        { BT_Puts("ERR GWB:channel,white,black (integers)\r\n"); return; }
        if (values[0] < 1 || values[0] > GRAY_N ||
            values[1] < GRAY_MIN_WHITE || values[2] >= values[1] ||
            values[1] - values[2] < GRAY_MIN_SPAN)
        { BT_Puts("ERR GWB channel/range/span\r\n"); return; }
        if (s_list != 0xFF || BT_TxFree() < 64)
        { BT_Puts("ERR TX busy, retry GWB\r\n"); return; }
        ch = (uint8_t)(values[0] - 1);
        g_par.white[ch] = values[1];
        g_par.black[ch] = values[2];
        Gray_EdgeReset();
        BT_Puts("OK GWB:"); BT_PutInt(values[0]);
        BT_PutChar(','); BT_PutInt(g_par.white[ch]);
        BT_PutChar(','); BT_PutInt(g_par.black[ch]);
        BT_Puts(" RAM\r\n");
        return;
    }
    if (!strcmp(name, "GSCAN"))
    {
        if (!has_v || (v != 0 && v != 1)) { BT_Puts("ERR GSCAN:1 / GSCAN:0\r\n"); return; }
        if (v == 0) { GrayScanStop(); BT_Puts("OK GSCAN:0\r\n"); return; }
        if (Busy()) return;
        if (Control_Fault() == F_ADC) { BT_Puts("ERR ADC\r\n"); return; }
        if (s_list != 0xFF || BT_TxFree() < 384) { BT_Puts("ERR TX busy, retry GSCAN:1\r\n"); return; }
        s_tel = 0;
        s_gscan = 1;
        s_t_gscan0 = s_t_gscan = Sys_Millis();
        BT_Puts("GSCAN BEGIN 5Hz raw1..8 blk1..8 on\r\n");
        PrintGray();
        return;
    }
    if (!strcmp(name, "GO") || !strcmp(name, "START"))
    {
        /* GO:3 = 选模式3并发车;  START:1 (平衡车旧工具的写法) 只表示发车, 不改模式 */
        if (Busy()) return;
        Control_Start((has_v && !strcmp(name, "GO")) ? (uint8_t)v : Control_GetMode());
        return;
    }
    if (!strcmp(name, "STAT")) { Status(); return; }
    if (!strcmp(name, "MODE"))
    {
        if (Busy()) return;
        Control_SetMode((uint8_t)v);
        BT_Puts("OK M"); BT_PutInt(Control_GetMode()); BT_Puts("\r\n");
        Status();
        return;
    }
    if (!strcmp(name, "CAL"))  { if (!Busy()) Control_CalStart(); return; }
    if (!strcmp(name, "MT"))   { if (!Busy()) Control_MotorTest(has_v ? v : 30.0f); return; }
    if (!strcmp(name, "SPIN")) { if (!Busy()) Control_SpinCal(has_v ? v : 30.0f); return; }
    if (!strcmp(name, "SAVE"))
    {
        if (Busy()) return;
        BT_Puts(Params_Save() ? "OK SAVED\r\n" : "ERR FLASH\r\n");
        return;
    }
    if (!strcmp(name, "LOAD"))
    {
        if (Busy()) return;
        BT_Puts(Params_Load() ? "OK LOADED\r\n" : "ERR 没有保存过\r\n");
        return;
    }
    if (!strcmp(name, "DEF"))
    {
        if (Busy()) return;
        Params_Default();
        BT_Puts("OK 恢复默认 (未保存)\r\n");
        return;
    }
    if (!strcmp(name, "TEL"))
    {
        /* TEL:0 关 / TEL:1 T 帧 10Hz (曲线) / TEL:2 R 帧 8Hz (FR 解算 + 上位机调参) */
        uint8_t m = has_v ? (uint8_t)v : 1;
        if (!has_v || v == 0 || v == 1 || v == 2) { s_tel = m; s_t_tel = 0; }
        else { BT_Puts("ERR TEL:0/1/2\r\n"); return; }
        BT_Puts("OK TEL:"); BT_PutInt(s_tel); BT_Puts("\r\n");
        return;
    }
    if (!strcmp(name, "SPD"))
    {
        if (has_v) Control_SetSpeedPct((uint8_t)v);
        BT_Puts("SPD:"); BT_PutInt(Control_GetSpeedPct()); BT_Puts("%\r\n");
        Status();
        return;
    }
    if (!strcmp(name, "ODO"))
    {
        BT_Puts("cnt L="); BT_PutInt(Encoder_GetTotalL());
        BT_Puts(" R=");    BT_PutInt(Encoder_GetTotalR());
        BT_Puts("  距离 L=");
        BT_PutInt((int32_t)(Encoder_GetTotalL() * Encoder_MmPerCountL()));
        BT_Puts(" R=");
        BT_PutInt((int32_t)(Encoder_GetTotalR() * Encoder_MmPerCountR()));
        BT_Puts("mm (按 WD=");
        BT_PutFloat(g_par.wheel_d, 1);
        BT_Puts(")\r\n");
        return;
    }
    if (!strcmp(name, "ZERO")) { Encoder_ClearTotal(); BT_Puts("OK\r\n"); return; }
    if (!strcmp(name, "IMU"))
    {
        static const char hx[] = "0123456789ABCDEF";
        static const char ax[] = "XYZ";
        uint8_t w = Imu_WhoAmI(), i, up = 0, busy;
        float ang[3];
        int16_t acc[3];

        if (has_v && v == 0)                            /* IMU:0 = 清零 + 0.5s 标定零偏 */
        {
            Control_CheckZero();
            BT_Puts("清零中: 车别动, 1 秒后再转, 转完发 IMU\r\n");
            return;
        }
        busy = Control_CheckGet(ang, acc);
        BT_Puts(Imu_Ok() ? "MPU6050 OK who=0x" : "MPU6050 NONE who=0x");
        BT_PutChar(hx[w >> 4]); BT_PutChar(hx[w & 15]);
        BT_Puts("  航向轴=");
        BT_PutChar(ax[IMU_YAW_AXIS]);
        BT_Puts(" 方向=");
        BT_PutInt((int32_t)GYRO_DIR);
        BT_Puts(" (写死)");
        BT_Puts(busy ? "  (还在标定零偏, 等 1 秒再发)\r\n" : "\r\n");
        BT_Puts("  控制用航向=");
        BT_PutFloat(Control_CheckCtrlYaw(), 1);
        BT_Puts(" 度  <- 右转应为 +90 左右, 左转 -90\r\n");

        BT_Puts("  转角(度) X=");  BT_PutFloat(ang[0], 1);
        BT_Puts(" Y=");            BT_PutFloat(ang[1], 1);
        BT_Puts(" Z=");            BT_PutFloat(ang[2], 1);
        BT_Puts("\r\n  重力(g)  X="); BT_PutFloat(acc[0] / 16384.0f, 2);
        BT_Puts(" Y=");            BT_PutFloat(acc[1] / 16384.0f, 2);
        BT_Puts(" Z=");            BT_PutFloat(acc[2] / 16384.0f, 2);
        for (i = 1; i < 3; i++)
        {
            int32_t a = acc[i] < 0 ? -acc[i] : acc[i], b = acc[up] < 0 ? -acc[up] : acc[up];
            if (a > b) up = i;
        }
        BT_Puts("  -> 朝上的轴: ");
        BT_PutChar(ax[up]);
        BT_PutChar(acc[up] >= 0 ? '+' : '-');
        BT_Puts("\r\n");
        return;
    }
    if (!strcmp(name, "GRAY")) { PrintGray(); return; }
    if (!strcmp(name, "FIELD"))
    {
        float W = g_par.field_w, R = g_par.field_r, H = 2.0f * R;
        float diag = F_Sqrt(W * W + H * H);
        BT_Puts("场地: FW="); BT_PutInt((int32_t)W);
        BT_Puts(" FR=");      BT_PutInt((int32_t)R);
        BT_Puts("  (AB 长 / 弧半径 mm)\r\n");
        BT_Puts("  对角线 A->C / B->D 长 "); BT_PutInt((int32_t)diag);
        BT_Puts("mm, 和 AB 的夹角 ");        BT_PutFloat(F_Atan2(H, W) * 57.29578f, 1);
        BT_Puts(" 度\r\n  每段弧长 ");    BT_PutInt((int32_t)(3.14159265f * R));
        BT_Puts("mm, 一圈(题2) 约 ");      BT_PutInt((int32_t)(2.0f * W + 6.2831853f * R));
        BT_Puts("mm\r\n");
        return;
    }

    /*---------- 别名 ----------*/
    if (!strcmp(name, "KP"))  name = "LKP";
    if (!strcmp(name, "KD"))  name = "LKD";
    if (!strcmp(name, "TKP")) name = "HKP";
    if (!strcmp(name, "TKD")) name = "HKD";
    if (!strcmp(name, "V"))   name = "VS";
    if (!strcmp(name, "DZ"))
    {
        if (!has_v) { BT_Puts("ERR 缺数值\r\n"); return; }
        Params_Set(Params_Find("DZL"), v);
        Params_Set(Params_Find("DZR"), v);
        PrintParam(Params_Find("DZL"));
        PrintParam(Params_Find("DZR"));
        return;
    }

    /*---------- 参数表 ----------*/
    it = Params_Find(name);
    if (it)
    {
        if (has_v)
        {
            float real = Params_Set(it, v);
            BT_Puts("OK ");
            if (real != v) BT_Puts("(已夹到范围内) ");
        }
        PrintParam(it);
        return;
    }

    BT_Puts("ERR 未知命令: ");
    BT_Puts(name);
    BT_Puts("  (发 ? 看帮助)\r\n");
}

/*---------------------------------------------------------------------------
 * 遥测: TEL:1 后每 100ms 一行, 手机 APP 可直接画曲线
 *   T:左实测,右实测,左目标,右目标,线位置mm,航向deg,PWM左,PWM右
 *---------------------------------------------------------------------------*/
/*---------------------------------------------------------------------------
 * R 帧 (TEL:2, 8Hz): 给上位机离线解算 FR 和闭环调参用, 全部整数
 *   R:时间ms,状态,模式,段号,圈,转向方式,总里程mm,航向0.01度(连续不回绕),
 *     左计数,右计数,线位置0.1mm,压线,全白,左速,右速
 *   T 帧格式不变 (采集弧半径.ps1 依赖它)
 *---------------------------------------------------------------------------*/
static void TelemetryR(void)
{
    const Pose_t *ps = Pose_Get();
    if (BT_TxFree() < 110) return;              /* 一帧约 70 字节, 发不过来就跳过 */
    BT_Puts("R:");
    BT_PutInt((int32_t)Sys_Millis());             BT_PutChar(',');
    BT_PutInt(Control_State());                   BT_PutChar(',');
    BT_PutInt(Control_GetMode());                 BT_PutChar(',');
    BT_PutInt(Track_SegIndex());                  BT_PutChar(',');
    BT_PutInt(Track_Lap());                       BT_PutChar(',');
    BT_PutInt(Control_Steer());                   BT_PutChar(',');
    BT_PutInt((int32_t)ps->dist);                 BT_PutChar(',');
    BT_PutInt((int32_t)(ps->yaw * 5729.578f));    BT_PutChar(',');
    BT_PutInt(Encoder_GetTotalL());               BT_PutChar(',');
    BT_PutInt(Encoder_GetTotalR());               BT_PutChar(',');
    BT_PutInt((int32_t)(Gray_Pos() * 10.0f));     BT_PutChar(',');
    BT_PutInt(Gray_OnLine());                     BT_PutChar(',');
    BT_PutInt(Gray_AllWhite());                   BT_PutChar(',');
    BT_PutInt((int32_t)Control_VL());             BT_PutChar(',');
    BT_PutInt((int32_t)Control_VR());
    BT_Puts("\r\n");
}

static void Telemetry(void)
{
    if (!s_tel || s_gscan || s_list != 0xFF) return;
    if (s_tel == 2)
    {
        if (Sys_Millis() - s_t_tel < 125) return;
        s_t_tel = Sys_Millis();
        TelemetryR();
        return;
    }
    if (Sys_Millis() - s_t_tel < 100) return;
    if (BT_TxFree() < 80) return;               /* 蓝牙发不过来就跳过这一帧 */
    s_t_tel = Sys_Millis();
    BT_Puts("T:");
    BT_PutInt((int32_t)Control_VL()); BT_PutChar(',');
    BT_PutInt((int32_t)Control_VR()); BT_PutChar(',');
    BT_PutInt((int32_t)Control_TL()); BT_PutChar(',');
    BT_PutInt((int32_t)Control_TR()); BT_PutChar(',');
    BT_PutInt((int32_t)Gray_Pos());   BT_PutChar(',');
    BT_PutInt((int32_t)(F_Wrap(Pose_Get()->yaw) * 57.29578f)); BT_PutChar(',');
    BT_PutInt((int32_t)Motor_GetOutL()); BT_PutChar(',');
    BT_PutInt((int32_t)Motor_GetOutR());
    BT_Puts("\r\n");
    {   /* 每 5 帧带一次状态行, 上位机靠它刷新模式/用时/圈数 */
        static uint8_t n = 0;
        if (++n >= 5) { n = 0; Status(); }
    }
}

void Shell_Init(void)
{
    s_len = 0;
    s_tel = 0;
    s_gscan = 0;
}

void Shell_Task(void)
{
    int c;
    while ((c = BT_GetChar()) >= 0)
    {
        s_t_last_char = Sys_Millis();
        if (c == '\r' || c == '\n' || c == ';' || c == '!')
        {
            s_line[s_len] = 0;
            if (s_len) Exec(s_line);
            s_len = 0;
        }
        else if (s_len < LINE_MAX - 1)
        {
            s_line[s_len++] = (char)c;
        }
    }
    /* 有的 APP 不发换行: 停顿 30ms 当作一行结束 */
    if (s_len && Sys_Millis() - s_t_last_char > 30)
    {
        s_line[s_len] = 0;
        Exec(s_line);
        s_len = 0;
    }
    ListTask();
    GrayScanTask();
    Telemetry();
}
