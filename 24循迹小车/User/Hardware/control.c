/**
 ******************************************************************************
 * @file    control.c
 * @brief   控制核心实现
 ******************************************************************************
 */
#include "control.h"
#include "params.h"
#include "timer.h"
#include "motor.h"
#include "encoder.h"
#include "gray.h"
#include "imu.h"
#include "pid.h"
#include "track.h"
#include "led.h"
#include "bt.h"
#include "ui.h"

static uint8_t  s_state = ST_IDLE, s_fault = F_NONE, s_mode = 2;
static uint8_t  s_speed_pct = 80;        /* 上电默认速度档: 22:25 题3 通过时用 80% */
static uint32_t s_t_state = 0, s_t_run0 = 0, s_run_ms = 0, s_last_ms = 0;
static uint8_t  s_points = 0;
static char     s_last_pt = 'A';

static PID_t    s_pid_head, s_pid_line, s_pid_l, s_pid_r;
static float    s_v = 0.0f;                     /* 斜坡后的车速命令 */
static float    s_seg_bmax = 0.0f, s_seg_bmin = 1.0f;   /* 本段灰度最黑度的最大/最小 (诊断) */
static float    s_seg_emax = 0.0f;                      /* 本段灰度最大突变量 (诊断) */
static float    s_tl = 0, s_tr = 0, s_omega = 0, s_head_err = 0;
static uint8_t  s_steer = STEER_HEADING, s_prev_steer = 0xFF;

/* 安全计时 */
static uint16_t s_stall_l = 0, s_stall_r = 0, s_wrong_l = 0, s_wrong_r = 0;
static uint16_t s_head_bad = 0;
static uint8_t  s_noise = 0;

/* 陀螺方向自检 + 在线零偏 */
static float    s_yaw_enc = 0.0f;
static float    s_gbias = 0.0f;                 /* rad/s, 直线段用编码器在线估计 */
/* 陀螺诊断 (IMU 命令): 停车时同时积分 3 个轴的转角, 并记录重力方向, 用来判断模块怎么装的 */
static float    s_chk_ang[3], s_chk_bias[3], s_chk_sum[3];
static int16_t  s_chk_acc[3];
static uint8_t  s_chk_cal = 0;                  /* >0: 正在标定零偏, 剩余拍数 */
static float    s_chk_ctrl = 0.0f;              /* 诊断: 停车时按控制实际路径 (Imu_ReadRate) 积分的航向 */

static float Absf(float v) { return (v < 0) ? -v : v; }
static float Clampf(float v, float lo, float hi) { return (v < lo) ? lo : ((v > hi) ? hi : v); }

/*============================================================================
 * 状态切换
 *============================================================================*/
static void Enter(uint8_t st)
{
    s_state = st;
    s_t_state = Sys_Millis();
}

static void ResetLoops(void)
{
    PID_Reset(&s_pid_head);
    PID_Reset(&s_pid_line);
    PID_Reset(&s_pid_l);
    PID_Reset(&s_pid_r);
    s_v = 0; s_tl = s_tr = 0; s_omega = 0;
    s_stall_l = s_stall_r = s_wrong_l = s_wrong_r = 0;
    s_head_bad = 0; s_noise = 0;
    s_prev_steer = 0xFF;
}

static void Fault(uint8_t f)
{
    /* 断电前先记下现场, 排查用: 哪个轮子给了多少 PWM, 实际测到多少速度/计数 */
    int32_t pl = (int32_t)Motor_GetOutL(), pr = (int32_t)Motor_GetOutR();
    int32_t vl = (int32_t)Encoder_GetRawVL(), vr = (int32_t)Encoder_GetRawVR();
    int32_t cl = Encoder_GetTotalL(), cr = Encoder_GetTotalR();

    Motor_HardOff();                    /* ★ 故障一律先断 STBY */
    BT_Puts("\r\n   现场: PWM L="); BT_PutInt(pl);
    BT_Puts("% R=");               BT_PutInt(pr);
    BT_Puts("%  速度 L=");          BT_PutInt(vl);
    BT_Puts(" R=");                BT_PutInt(vr);
    BT_Puts("mm/s  累计计数 L=");   BT_PutInt(cl);
    BT_Puts(" R=");                BT_PutInt(cr);
    BT_Puts("  航向源=");
    BT_Puts(Imu_Ok() ? "MPU6050" : "编码器");
    ResetLoops();
    s_fault = f;
    if (s_state == ST_RUN) s_run_ms = Sys_Millis() - s_t_run0;
    Enter(ST_FAULT);
    Led_Event(LED_EV_FAULT);
    UI_Prompt(1000);
    BT_Puts("\r\n!! FAULT ");
    BT_PutInt(f);
    BT_Puts(" ");
    BT_Puts(Control_FaultName(f));
    BT_Puts("  (KEY2 / GO 重新发车)\r\n");
}

static void Prompt(char pt, uint8_t final)
{
    s_points++;
    s_last_pt = pt;
    Led_Event(final ? LED_EV_STOP : LED_EV_POINT);
    UI_Prompt(final ? 1500 : 400);
    BT_Puts(final ? "STOP @ " : "PT ");
    BT_PutChar(pt);
    BT_Puts("  t=");
    BT_PutFloat((Sys_Millis() - s_t_run0) / 1000.0f, 2);
    BT_Puts("s lap=");
    BT_PutInt(Track_Lap());
    BT_Puts("\r\n");
}

/*============================================================================
 * 公共接口
 *============================================================================*/
void Control_Init(void)
{
    PID_Init(&s_pid_head, DEF_HEAD_KP, HEAD_KI, DEF_HEAD_KD, HEAD_I_MAX, OMEGA_MAX);
    s_pid_head.d_lpf = 0.5f;
    PID_Init(&s_pid_line, DEF_LINE_KP, 0, DEF_LINE_KD, 0, OMEGA_MAX);
    s_pid_line.d_lpf = 0.5f;
    PID_Init(&s_pid_l, DEF_SPD_KP, DEF_SPD_KI, 0, SPD_I_MAX, 100.0f);
    PID_Init(&s_pid_r, DEF_SPD_KP, DEF_SPD_KI, 0, SPD_I_MAX, 100.0f);
    s_pid_l.deadband = 2.0f;            /* 速度误差 < 2mm/s 不积分, 静止不爬 */
    s_pid_r.deadband = 2.0f;
    s_last_ms = Sys_Millis();
    Enter(ST_IDLE);
}

void Control_Start(uint8_t mode)
{
    if (s_state == ST_RUN || s_state == ST_ARM || s_state == ST_CAL) return;
    if (mode >= 1 && mode <= 4) s_mode = mode;
    s_fault = F_NONE;
    ResetLoops();
    Imu_BiasBegin();
    Enter(ST_ARM);
    Led_Event(LED_EV_ARM);
    BT_Puts("ARM M");
    BT_PutInt(s_mode);
    BT_Puts(" 1s, 别碰车 (标定陀螺零偏)\r\n");
}

void Control_Stop(void)
{
    if (s_state == ST_RUN || s_state == ST_ARM) Fault(F_USER);
    else if (s_state == ST_TEST || s_state == ST_SPIN) { ResetLoops(); Enter(ST_IDLE); BT_Puts("已停止\r\n"); }
    else if (s_state == ST_CAL) { Enter(ST_IDLE); Led_Event(LED_EV_IDLE); }
    Motor_HardOff();
}

/*----------------------------------------------------------------------------
 * 电机开环测试: 不经过任何控制环, 两轮直接给固定 PWM, 1.5s 后打印编码器计数.
 *   轮子转 + 计数正常  -> 电机/编码器都好
 *   轮子转 + 计数为 0  -> 编码器没信号 (3V3/GND/A/B 线)
 *   轮子不转           -> 电机没电 (12V 开关 / 驱动板开关 / VM / STBY)
 * 仍受电机层限幅/死区/斜率保护, 并且 PWM 最多 40%; 堵转 400ms 照样断电.
 *--------------------------------------------------------------------------*/
static float    s_test_pct = 0;
static int32_t  s_test_l0 = 0, s_test_r0 = 0;

void Control_MotorTest(float pct)
{
    if (s_state == ST_RUN || s_state == ST_ARM || s_state == ST_CAL || s_state == ST_TEST || s_state == ST_SPIN) return;
    s_test_pct = Clampf(pct, 0, 40);
    s_test_l0 = Encoder_GetTotalL();
    s_test_r0 = Encoder_GetTotalR();
    ResetLoops();
    s_fault = F_NONE;
    Motor_Enable(1);
    Enter(ST_TEST);
    Led_Event(LED_EV_ARM);
    BT_Puts("MT ");
    BT_PutInt((int32_t)s_test_pct);
    BT_Puts("% 1.5s, 车要架空!\r\n");
}

static void TestStep(void)
{
    float ol = Motor_GetOutL(), orr = Motor_GetOutR();
    float rvl = Encoder_GetRawVL(), rvr = Encoder_GetRawVR();
    uint32_t t = Sys_Millis() - s_t_state;

    Motor_Set(s_test_pct, s_test_pct);
    s_stall_l = (ol >= STALL_PWM && Absf(rvl) < STALL_SPEED) ? (uint16_t)(s_stall_l + CONTROL_MS) : 0;
    s_stall_r = (orr >= STALL_PWM && Absf(rvr) < STALL_SPEED) ? (uint16_t)(s_stall_r + CONTROL_MS) : 0;

    if (t >= 1500 || s_stall_l >= STALL_MS || s_stall_r >= STALL_MS)
    {
        int32_t dl = Encoder_GetTotalL() - s_test_l0, dr = Encoder_GetTotalR() - s_test_r0;
        uint8_t stalled = (t < 1500);
        Motor_HardOff();
        BT_Puts(stalled ? "MT 提前停止(堵转保护)" : "MT 结束");
        BT_Puts("  PWM L="); BT_PutInt((int32_t)ol);
        BT_Puts("% R=");     BT_PutInt((int32_t)orr);
        BT_Puts("%  计数 L="); BT_PutInt(dl);
        BT_Puts(" R=");      BT_PutInt(dr);
        BT_Puts("\r\n");
        BT_Puts("  -> 轮子转了但计数≈0: 编码器没信号;  轮子没转: 电机没电;  计数为负: 方向反了\r\n");
        ResetLoops();
        Enter(ST_IDLE);
        Led_Event(LED_EV_IDLE);
    }
}

/*----------------------------------------------------------------------------
 * 自动测轮距 TW —— 用陀螺仪当"量角器", 编码器当"尺子"
 *
 *   CPR 已实测写死 (1560), 所以编码器路程是准的; 未知的是轮距.
 *   只转左轮、右轮停: 车绕右轮原地画圈, 转到 360 度停.
 *   差速运动学: 航向变化 = (左轮路程 - 右轮路程) / 轮距
 *     => 轮距 TW = 计数差 * (pi*D/CPR) / 航向
 *   再只转右轮做一遍反方向, 两次取平均, 抵消陀螺比例误差和左右不对称.
 *   用计数"差"而不是单轮计数: 停着的那个轮子被拖动的一点也算进去.
 *   测的是轮胎真正接地的位置, 比看图纸准. 车放地上, 留 60cm 空地.
 *--------------------------------------------------------------------------*/
#define SPIN_TARGET     (6.2831853f * 0.97f)   /* 转到约 349 度松开, 惯性滑到 360 附近 */
#define SPIN_SETTLE_MS  700
#define SPIN_TIMEOUT_MS 12000

static uint8_t  s_spin_ph = 0;
static float    s_spin_pct = 30, s_spin_yaw = 0, s_spin_est[2];
static int32_t  s_spin_l0 = 0, s_spin_r0 = 0;
static uint32_t s_spin_t = 0;

void Control_SpinCal(float pct)
{
    if (s_state == ST_RUN || s_state == ST_ARM || s_state == ST_CAL ||
        s_state == ST_TEST || s_state == ST_SPIN) return;
    if (!Imu_Ok()) { BT_Puts("ERR 没有 MPU6050, 不能自动测\r\n"); return; }
    s_spin_pct = Clampf(pct, 20, 40);
    s_spin_ph = 0;
    s_spin_t = Sys_Millis();
    ResetLoops();
    s_fault = F_NONE;
    Imu_BiasBegin();
    Enter(ST_SPIN);
    Led_Event(LED_EV_ARM);
    BT_Puts("SPIN 测轮距: 车放地上, 周围留 60cm. 先静止 1 秒标定陀螺...\r\n");
}

static void SpinAbort(const char *why)
{
    Motor_HardOff();
    ResetLoops();
    BT_Puts("SPIN 中止: ");
    BT_Puts(why);
    BT_Puts("\r\n");
    Enter(ST_IDLE);
    Led_Event(LED_EV_FAULT);
}

static void SpinMark(void)
{
    s_spin_l0 = Encoder_GetTotalL();
    s_spin_r0 = Encoder_GetTotalR();
    s_spin_yaw = 0;
    s_spin_t = Sys_Millis();
}

static void SpinStep(float dyaw)
{
    uint32_t t = Sys_Millis() - s_spin_t;
    int32_t  dcl = Encoder_GetTotalL() - s_spin_l0, dcr = Encoder_GetTotalR() - s_spin_r0;

    if (s_spin_ph != 0) s_spin_yaw += dyaw;

    switch (s_spin_ph)
    {
        case 0:                                         /* 静止标定陀螺零偏 */
            Motor_Set(0, 0);
            if (t >= 1000)
            {
                Imu_BiasEnd();
                s_gbias = 0;
                Motor_Enable(1);
                SpinMark();
                s_spin_ph = 1;
                BT_Puts("  第 1 圈: 只转左轮 (车向右转)\r\n");
            }
            break;

        case 1:
        case 3:                                         /* 单轮转圈 */
        {
            uint8_t left = (s_spin_ph == 1);
            float   prog = left ? s_spin_yaw : -s_spin_yaw;
            int32_t moving = left ? dcl : dcr;

            Motor_Set(left ? s_spin_pct : 0, left ? 0 : s_spin_pct);
            if (t > 1500 && moving < 100 && moving > -100)
            { SpinAbort(left ? "左轮没转或没编码器信号" : "右轮没转或没编码器信号"); return; }
            if (t > 1500 && prog < 0.2f)
            { SpinAbort("车没在转 (是不是架空了? 要放地上)"); return; }
            if (t > SPIN_TIMEOUT_MS)
            { SpinAbort("超时 (打滑? 地面太滑或 PWM 太小)"); return; }
            if (prog >= SPIN_TARGET)
            {
                Motor_Set(0, 0);
                s_spin_ph++;
                s_spin_t = Sys_Millis();    /* 计数和航向不清零: 惯性滑行也要算进去 */
            }
            break;
        }

        case 2:
        case 4:                                         /* 停稳后结算 */
            Motor_Set(0, 0);
            if (t >= SPIN_SETTLE_MS)
            {
                uint8_t k = (s_spin_ph == 2) ? 0 : 1;
                float   ang  = (k == 0) ? s_spin_yaw : -s_spin_yaw;
                float   dmm  = (float)dcl * Encoder_MmPerCountL() - (float)dcr * Encoder_MmPerCountR();
                float   est  = (ang > 0.5f) ? ((k == 0) ? dmm : -dmm) / ang : 0;   /* 轮距 mm */

                s_spin_est[k] = est;
                BT_Puts(k == 0 ? "  左轮: 转了 " : "  右轮: 转了 ");
                BT_PutFloat(ang * 57.29578f, 1);
                BT_Puts(" 度, 计数 L="); BT_PutInt(dcl);
                BT_Puts(" R=");         BT_PutInt(dcr);
                BT_Puts("  -> 轮距约 "); BT_PutFloat(est, 1); BT_Puts("mm");
                BT_Puts("\r\n");

                if (k == 0)
                {
                    SpinMark();
                    s_spin_ph = 3;
                    BT_Puts("  第 2 圈: 只转右轮 (车向左转)\r\n");
                }
                else
                {
                    float a = s_spin_est[0], b = s_spin_est[1];
                    float avg = 0.5f * (a + b);
                    float dif = (avg > 1.0f) ? Absf(a - b) / avg * 100.0f : 100.0f;

                    Motor_HardOff();
                    ResetLoops();
                    BT_Puts("SPIN 完成: 轮距平均 ");
                    BT_PutFloat(avg, 1);
                    BT_Puts("mm  左右两次相差 ");
                    BT_PutFloat(dif, 1);
                    BT_Puts("%\r\n");
                    {
                        float err = (avg - TRACK_W_MM) / TRACK_W_MM * 100.0f;
                        BT_Puts("  固件写死 TW=");
                        BT_PutFloat(TRACK_W_MM, 1);
                        BT_Puts("mm, 实测差 ");
                        BT_PutFloat(err, 1);
                        BT_Puts("%  (两次相差 >3% 或实测差 >5% 告诉 AI)\r\n");
                        Led_Event((dif > 3.0f || err > 5.0f || err < -5.0f) ? LED_EV_FAULT : LED_EV_POINT);
                    }
                    Enter(ST_IDLE);
                }
            }
            break;

        default:
            SpinAbort("内部状态错误");
            break;
    }
}

void Control_CalStart(void)
{
    if (s_state == ST_RUN || s_state == ST_ARM) return;
    Motor_HardOff();
    Gray_CalBegin();
    Enter(ST_CAL);
    Led_Event(LED_EV_CAL);
    BT_Puts("CAL 4s: 把灰度在白底和黑线上来回扫\r\n");
}

void Control_SetMode(uint8_t mode)
{
    if (s_state == ST_RUN || s_state == ST_ARM) return;
    if (mode >= 1 && mode <= 4) s_mode = mode;
}

uint8_t Control_GetMode(void) { return s_mode; }

void Control_SpeedStep(void)
{
    s_speed_pct = (uint8_t)(s_speed_pct + 20);
    if (s_speed_pct > 140) s_speed_pct = 60;
}

void Control_SetSpeedPct(uint8_t pct)
{
    s_speed_pct = (uint8_t)Clampf(pct, 20, 160);
}

uint8_t Control_GetSpeedPct(void) { return s_speed_pct; }

/*============================================================================
 * 控制周期
 *============================================================================*/

/* 弧段曲率前馈按"实际车速"缩放.
 *   track.c 给的 omega_ff = turn x VA / FR x AFF, 用的是没乘速度档的 VA;
 *   车实际速度是 s_v (速度档 + 加速度限制以后), 前馈应是 s_v / FR.
 *   不缩放的话 60% 档前馈大 1.67 倍 -> 车往弧内切 (仿真: 偏内 8.9mm) */
static float ArcFF(const Guide_t *g)
{
    if (g->v_ref < 1.0f) return 0.0f;
    return g->omega_ff * Clampf(s_v / g->v_ref, 0.0f, 2.0f);
}

static void RunStep(float dt, float dl, float dr)
{
    Guide_t g;
    const Pose_t *ps = Pose_Get();
    float W = TRACK_W_MM;
    float vl_meas = Encoder_GetVL(), vr_meas = Encoder_GetVR();
    float rvl = Encoder_GetRawVL(), rvr = Encoder_GetRawVR();
    float v_tgt, dv, pl, pr;
    (void)dl; (void)dr;

    /*---------- 1. 路线状态机 ----------*/
    {   /* 每段灰度统计 (诊断用): 8 路里最黑那一路的黑度, 记它的最大值和最小值 */
        const float *bk = Gray_Black();
        float bm = 0;
        uint8_t i;
        for (i = 0; i < GRAY_N; i++) if (bk[i] > bm) bm = bk[i];
        if (bm > s_seg_bmax) s_seg_bmax = bm;
        if (bm < s_seg_bmin) s_seg_bmin = bm;
        if (Gray_Edge() > s_seg_emax) s_seg_emax = Gray_Edge();
    }
    Track_Step(Gray_OnLine(), Gray_AllWhite(), dt, &g);

    if (g.fault) { Fault(g.fault == TRK_F_LOST ? F_LOST : F_NOARC); return; }

    if (g.event)
    {
        Prompt(g.event, g.done);
        if (!g.blind && g.seg_mm > 0)
        {
            BT_Puts("   碰到黑线到点, 本段走了 ");
            BT_PutInt((int32_t)g.seg_mm);
            BT_Puts("mm\r\n");
            if (s_mode == 1 || (s_mode == 2 && Track_SegIndex() == 1 && Track_Lap() == 1))
            {
                BT_Puts("   >> FW 建议值 ");
                BT_PutInt((int32_t)g.seg_mm);
                BT_Puts("  (起步时灰度压在 A 点线上才准; 发 FW:");
                BT_PutInt((int32_t)g.seg_mm);
                BT_Puts(" 再 SAVE)\r\n");
            }
        }
        if (g.arc_r > 0 && s_mode == 2)        /* 题3/4 斜线入弧, 30~135 度窗口含入弧过渡, 估计不准 */
        {
            BT_Puts("   >> 本段弧转了 ");
            BT_PutInt((int32_t)g.arc_deg);
            BT_Puts(" 度, FR 估计值 ");
            BT_PutInt((int32_t)g.arc_r);
            BT_Puts("mm (当前 FR=");
            BT_PutInt((int32_t)g_par.field_r);
            BT_Puts("; 两段弧都差不多再发 FR:xxx SAVE)\r\n");
        }
        if (g.blind)
        {
            BT_Puts("   ! 走了 ");
            BT_PutInt((int32_t)g.seg_mm);
            BT_Puts("mm 还没碰到黑线, 兜底停/到点. 当前 FW=");
            BT_PutInt((int32_t)g_par.field_w);
            BT_Puts("\r\n");
        }
        BT_Puts("   灰度本段: 最黑 ");
        BT_PutInt((int32_t)(s_seg_bmax * 100));
        BT_Puts("% 最白 ");
        BT_PutInt((int32_t)(s_seg_bmin * 100));
        BT_Puts("% 最大突变 ");
        BT_PutInt((int32_t)(s_seg_emax * 100));
        BT_Puts("% (>=30 才算碰线)");
        if (g.arc_deg == 0.0f)                  /* 只有直线段才有"离开起点线"这一说 */
        {
            BT_Puts("  离开过起点线=");
            BT_Puts(g.left_line ? "是" : "否 (还没走够 15cm?)");
        }
        BT_Puts("\r\n");
        s_seg_bmax = 0.0f;
        s_seg_bmin = 1.0f;
        s_seg_emax = 0.0f;
    }

    if (g.done)
    {
        Motor_Brake();                  /* PWM=0 -> TB6612 短路制动, 停得准 */
        s_run_ms = Sys_Millis() - s_t_run0;
        ResetLoops();
        Enter(ST_DONE);
        BT_Puts("FINISH  M");
        BT_PutInt(s_mode);
        BT_Puts("  T=");
        BT_PutFloat(s_run_ms / 1000.0f, 2);
        BT_Puts("s\r\n");
        return;
    }

    /*---------- 2. 转向: 输出角速度 omega (rad/s, 右转为正) ----------*/
    s_steer = g.steer;
    if (s_steer != s_prev_steer) { PID_Reset(&s_pid_head); PID_Reset(&s_pid_line); }
    s_prev_steer = s_steer;

    s_pid_head.kp = g_par.hkp; s_pid_head.kd = g_par.hkd;
    s_pid_line.kp = g_par.lkp; s_pid_line.kd = g_par.lkd;

    if (s_steer == STEER_HEADING)
    {
        s_head_err = g.yaw_ref - ps->yaw;
        /* 门控积分: 误差大时 ki=0 (积分冻结, 不清零), 回到 5 度以内才继续积 */
        s_pid_head.ki = (Absf(s_head_err) < HEAD_I_GATE_DEG * 0.01745329f) ? HEAD_KI : 0.0f;
        s_omega = PID_Update(&s_pid_head, s_head_err, dt);
        s_head_bad = (Absf(s_head_err) > HEADING_ERR_MAX) ? (uint16_t)(s_head_bad + CONTROL_MS) : 0;
        if (s_head_bad > 500) { Fault(F_HEADING); return; }
    }
    else if (s_steer == STEER_LINE)
    {
        s_head_err = 0;
        s_omega = ArcFF(&g) + PID_Update(&s_pid_line, Gray_Pos(), dt);
    }
    else
    {
        /* 短暂没线: 保持上一拍的转向 (s_omega 不变) 继续找线, 和参考 A 的做法一样.
         * 前馈只在上一拍还没转向时兜底 */
        if (s_omega == 0.0f) s_omega = ArcFF(&g);
    }
    s_omega = Clampf(s_omega, -OMEGA_MAX, OMEGA_MAX);

    /*---------- 3. 车速: 档位 + 加速度限制 ----------*/
    v_tgt = Clampf(g.v_ref * (float)s_speed_pct / 100.0f, 0, V_ABS_MAX);
    dv = ACCEL_MMPS2 * dt;
    if (s_v < v_tgt - dv)      s_v += dv;
    else if (s_v > v_tgt + dv) s_v -= dv * 1.5f;
    else                       s_v = v_tgt;

    /*---------- 4. 差速分配, 只许前进 ----------*/
    s_tl = s_v + s_omega * W * 0.5f;
    s_tr = s_v - s_omega * W * 0.5f;
    if (s_tr < 0) { s_tl -= s_tr; s_tr = 0; }     /* 保持差值 = 原地绕右轮转 */
    if (s_tl < 0) { s_tr -= s_tl; s_tl = 0; }
    s_tl = Clampf(s_tl, 0, V_ABS_MAX);
    s_tr = Clampf(s_tr, 0, V_ABS_MAX);

    /*---------- 5. 速度环: 前馈 + PI ----------*/
    s_pid_l.kp = s_pid_r.kp = g_par.skp;
    s_pid_l.ki = s_pid_r.ki = g_par.ski;
    s_pid_l.out_max = s_pid_r.out_max = g_par.pwm_lim;

    if (s_tl > 1.0f) pl = g_par.sff * s_tl + PID_Update(&s_pid_l, s_tl - vl_meas, dt);
    else { PID_Reset(&s_pid_l); pl = 0; }         /* 目标 0 就真给 0, 不让积分顶着 */
    if (s_tr > 1.0f) pr = g_par.sff * s_tr + PID_Update(&s_pid_r, s_tr - vr_meas, dt);
    else { PID_Reset(&s_pid_r); pr = 0; }

    Motor_Set(pl, pr);                  /* 电机层再做 限幅/死区/斜率/禁反转 */

    /*---------- 6. 安全 ----------*/
    {
        float ol = Motor_GetOutL(), orr = Motor_GetOutR();

        /* 堵转: PWM 不小却几乎不转 */
        s_stall_l = (ol >= STALL_PWM && Absf(rvl) < STALL_SPEED) ? (uint16_t)(s_stall_l + CONTROL_MS) : 0;
        s_stall_r = (orr >= STALL_PWM && Absf(rvr) < STALL_SPEED) ? (uint16_t)(s_stall_r + CONTROL_MS) : 0;
        if (s_stall_l >= STALL_MS || s_stall_r >= STALL_MS) { Fault(F_STALL); return; }

        /* 编码器方向反: 正 PWM 往后转 -> 速度环会越推越大, 必须马上停 */
        s_wrong_l = (ol >= 20.0f && rvl < -80.0f) ? (uint16_t)(s_wrong_l + CONTROL_MS) : 0;
        s_wrong_r = (orr >= 20.0f && rvr < -80.0f) ? (uint16_t)(s_wrong_r + CONTROL_MS) : 0;
        if (s_wrong_l >= ENC_WRONG_MS || s_wrong_r >= ENC_WRONG_MS) { Fault(F_ENCDIR); return; }

        if (Absf(rvl) > ENC_MAX_SPEED || Absf(rvr) > ENC_MAX_SPEED)
        {
            if (++s_noise >= 3) { Fault(F_ENCNOISE); return; }
        }
        else s_noise = 0;

        if (Sys_Millis() - s_t_run0 > RUN_TIMEOUT_MS) { Fault(F_TIMEOUT); return; }
    }
}

void Control_Step(void)
{
    uint32_t now = Sys_Millis();
    float dt = (now - s_last_ms) * 0.001f;
    float dl, dr, dyaw_enc, dyaw;

    s_last_ms = now;
    if (dt < 0.001f) dt = 0.001f;
    if (dt > 0.05f)  dt = 0.05f;

    /*---------- 采样 ----------*/
    Encoder_Update(dt);
    dl = Encoder_GetDL();
    dr = Encoder_GetDR();
    dyaw_enc = (dl - dr) / TRACK_W_MM;           /* 左轮走得多 = 右转 = 正 */

    if (!Gray_Update() && s_state == ST_RUN) { Fault(F_ADC); Sys_Heartbeat(); return; }

    if (s_state == ST_ARM || (s_state == ST_SPIN && s_spin_ph == 0))
    {
        Imu_BiasFeed();                             /* 静止时累计陀螺零偏 */
        dyaw = 0;
    }
    else if (Imu_Ok())
    {
        float rate = Imu_ReadRate();
        float enc_rate = dyaw_enc / dt;

        /* 在线零偏: 直线段轮子不打滑, 编码器角速度可信. 车基本直行时,
         * 陀螺和编码器之差就是残余零偏, 用 3s 时间常数慢慢跟踪 */
        if (GYRO_ONLINE_BIAS && s_state == ST_RUN && s_steer == STEER_HEADING &&
            Absf(enc_rate) < 0.15f && s_v > 100.0f)
        {
            s_gbias += (dt / 3.0f) * ((rate - enc_rate) - s_gbias);
            s_gbias = Clampf(s_gbias, -0.02f, 0.02f);
        }
        rate -= s_gbias;
        dyaw = rate * dt;
        /* 陀螺方向已实测写死 (board.h GYRO_DIR), 不再运行中自动翻转 */
        if (s_state != ST_RUN && !s_chk_cal) s_chk_ctrl += dyaw;
    }
    else
    {
        dyaw = dyaw_enc;                            /* 没有 MPU6050: 编码器算航向 */
    }

    s_yaw_enc += dyaw_enc;
    if (s_state != ST_RUN && s_state != ST_ARM && s_state != ST_SPIN && Imu_Ok())
    {
        int16_t a[3], gr[3];
        uint8_t i;
        if (Imu_ReadRaw6(a, gr))
        {
            for (i = 0; i < 3; i++)
            {
                s_chk_acc[i] = a[i];
                if (s_chk_cal) s_chk_sum[i] += gr[i];
                else s_chk_ang[i] += ((float)gr[i] - s_chk_bias[i]) / 65.5f * dt;   /* 度 */
            }
            if (s_chk_cal)
            {
                Imu_BiasFeed();                 /* 控制路径的零偏也一起标定 */
                if (--s_chk_cal == 0)
                {
                    for (i = 0; i < 3; i++) s_chk_bias[i] = s_chk_sum[i] / 50.0f;
                    Imu_BiasEnd();
                    s_chk_ctrl = 0;
                }
            }
        }
    }
    if (s_state == ST_RUN) Pose_Update(dl, dr, dyaw);   /* 只在跑的时候积分, 空闲时航向不会因零偏慢慢漂 */

    /*---------- 状态机 ----------*/
    switch (s_state)
    {
        case ST_CAL:
            Gray_CalFeed();
            if (now - s_t_state >= 4000)
            {
                uint8_t n = Gray_CalEnd();
                BT_Puts("CAL done, ");
                BT_PutInt(n);
                BT_Puts("/8 路更新 (发 SAVE 保存)\r\n");
                Led_Event(n == 8 ? LED_EV_POINT : LED_EV_FAULT);
                Enter(ST_IDLE);
            }
            Motor_Set(0, 0);
            break;

        case ST_ARM:
            Motor_Set(0, 0);
            if (now - s_t_state >= 1000)
            {
                Imu_BiasEnd();
                Track_Begin(s_mode);
                ResetLoops();
                s_yaw_enc = 0;
                s_gbias = 0;
                s_points = 0; s_last_pt = 'A';
                s_t_run0 = now;
                s_run_ms = 0;
                Motor_Enable(1);
                Enter(ST_RUN);
                Led_Event(LED_EV_START);
                UI_Prompt(300);
                BT_Puts("GO  M");
                BT_PutInt(s_mode);
                BT_Puts(Imu_Ok() ? "  heading=MPU6050" : "  heading=ENCODER");
                BT_Puts("  FW="); BT_PutInt((int32_t)g_par.field_w);
                BT_Puts(" WD=");  BT_PutFloat(g_par.wheel_d, 1);
                BT_Puts("\r\n");
                s_seg_bmax = 0.0f;
                s_seg_bmin = 1.0f;
            }
            break;

        case ST_RUN:
            RunStep(dt, dl, dr);
            break;

        case ST_TEST:
            TestStep();
            break;

        case ST_SPIN:
            SpinStep(dyaw);
            break;

        case ST_DONE:
            /* 终点: 保持短路刹车 1.5s (车完全停住), 再断 STBY 待机 */
            if (Motor_IsEnabled() && now - s_t_state > 1500) Motor_HardOff();
            break;

        default:
            Motor_Set(0, 0);
            break;
    }

    Sys_Heartbeat();
}

/*============================================================================
 * 观测
 *============================================================================*/
uint8_t  Control_State(void)  { return s_state; }
uint8_t  Control_Fault(void)  { return s_fault; }
uint32_t Control_RunMs(void)  { return (s_state == ST_RUN) ? (Sys_Millis() - s_t_run0) : s_run_ms; }
uint8_t  Control_Points(void) { return s_points; }
char     Control_LastPoint(void) { return s_last_pt; }
float    Control_VL(void)     { return Encoder_GetVL(); }
float    Control_VR(void)     { return Encoder_GetVR(); }
float    Control_TL(void)     { return s_tl; }
float    Control_TR(void)     { return s_tr; }
float    Control_Omega(void)  { return s_omega; }
float    Control_HeadErr(void){ return s_head_err; }
void Control_CheckZero(void)
{
    uint8_t i;
    for (i = 0; i < 3; i++) { s_chk_ang[i] = 0; s_chk_sum[i] = 0; }
    s_chk_ctrl = 0;
    Imu_BiasBegin();
    s_chk_cal = 50;                     /* 先静止 0.5s 标定 3 个轴的零偏 */
}
float Control_CheckCtrlYaw(void) { return s_chk_ctrl * 57.29578f; }
uint8_t Control_CheckGet(float ang[3], int16_t acc[3])
{
    uint8_t i;
    for (i = 0; i < 3; i++) { ang[i] = s_chk_ang[i]; acc[i] = s_chk_acc[i]; }
    return s_chk_cal;
}
uint8_t  Control_Steer(void)  { return s_steer; }

const char *Control_FaultName(uint8_t f)
{
    switch (f)
    {
        case F_NONE:     return "OK";
        case F_USER:     return "USER";
        case F_STALL:    return "STALL";
        case F_ENCDIR:   return "ENC-DIR";
        case F_LOST:     return "LOST";
        case F_NOARC:    return "NO-ARC";
        case F_HEADING:  return "HEADING";
        case F_TIMEOUT:  return "TIMEOUT";
        case F_ADC:      return "ADC";
        case F_ENCNOISE: return "ENC-NOISE";
        default:         return "?";
    }
}
