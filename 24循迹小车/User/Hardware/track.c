/**
 ******************************************************************************
 * @file    track.c
 * @brief   路线生成 / 位姿积分 / 分段到点判断
 ******************************************************************************
 */
#include "track.h"
#include "params.h"
#include "imu.h"
#include "gray.h"
#include <string.h>

#define PI_F    3.14159265f
#define TWO_PI  6.28318531f

/*============================================================================
 * 轻量数学函数 (误差 < 1e-4, 够用; 不链接 libm, 省 Flash)
 *============================================================================*/
float F_Wrap(float a)
{
    while (a >  PI_F) a -= TWO_PI;
    while (a < -PI_F) a += TWO_PI;
    return a;
}

float F_Sin(float x)
{
    float x2;
    x = F_Wrap(x);
    if (x >  PI_F * 0.5f) x =  PI_F - x;     /* 折到 [-pi/2, pi/2] */
    if (x < -PI_F * 0.5f) x = -PI_F - x;
    x2 = x * x;
    /* 泰勒到 x^9 */
    return x * (1.0f - x2 / 6.0f * (1.0f - x2 / 20.0f * (1.0f - x2 / 42.0f * (1.0f - x2 / 72.0f))));
}

float F_Cos(float x) { return F_Sin(x + PI_F * 0.5f); }

float F_Atan2(float y, float x)
{
    float ax = (x < 0) ? -x : x, ay = (y < 0) ? -y : y;
    float z, z2, a;
    if (ax < 1e-9f && ay < 1e-9f) return 0.0f;
    z  = (ax > ay) ? ay / ax : ax / ay;
    z2 = z * z;
    a  = z * (0.9998660f + z2 * (-0.3302995f + z2 * (0.1801410f +
             z2 * (-0.0851330f + z2 * 0.0208351f))));
    if (ay > ax) a = PI_F * 0.5f - a;
    if (x < 0)   a = PI_F - a;
    if (y < 0)   a = -a;
    return a;
}

float F_Sqrt(float x)
{
    union { float f; uint32_t i; } u;
    float r;
    if (x <= 0.0f) return 0.0f;
    u.f = x;
    u.i = 0x1FBD1DF5UL + (u.i >> 1);            /* 初值 */
    r = u.f;
    r = 0.5f * (r + x / r);                     /* 牛顿迭代 3 次 */
    r = 0.5f * (r + x / r);
    r = 0.5f * (r + x / r);
    return r;
}

/*============================================================================
 * 位姿 (里程计)
 *============================================================================*/
static Pose_t s_pose;

void Pose_Reset(float yaw0)
{
    memset(&s_pose, 0, sizeof(s_pose));
    s_pose.yaw = yaw0;
}

void Pose_Update(float dl, float dr, float dyaw)
{
    float ds  = 0.5f * (dl + dr);
    float mid = s_pose.yaw + 0.5f * dyaw;      /* 中点积分, 比欧拉法准 */
    s_pose.x    += ds * F_Cos(mid);
    s_pose.y    += ds * F_Sin(mid);
    s_pose.yaw  += dyaw;
    s_pose.dist += (ds > 0) ? ds : -ds;
}

const Pose_t *Pose_Get(void) { return &s_pose; }

/*============================================================================
 * 路线
 *============================================================================*/
#define MAX_SEG 4

static Seg_t   s_seg[MAX_SEG];
static uint8_t s_nseg = 0, s_idx = 0, s_mode = 2, s_lap = 1, s_laps = 1;
static float   s_seg_s = 0.0f;          /* 本段已走 mm */
static float   s_seg_d0 = 0.0f;         /* 本段起点时的总里程 */
static float   s_seg_yaw0 = 0.0f;       /* 本段起点时的航向 (估 FR 用) */
static float   s_fr_s1 = 0, s_fr_s2 = 0, s_fr_t1 = 0, s_fr_t2 = 0;   /* 弧中段 30~150 度的里程/转角 */
static uint8_t s_fr_m = 0;              /* bit0 = 过了 30 度, bit1 = 过了 150 度 */
static float   s_lost_ms = 0.0f;
static uint8_t s_acquired = 0, s_done = 0;
static uint8_t s_left_line = 0;         /* 直线: 1 = 已经离开起点的黑线 (见过全白) */
static uint8_t s_hit_n = 0;             /* 直线: 连续压线帧数 */
static float   s_left_at = 0.0f;        /* 直线: 离开起点线时本段已走 mm */

static void PointXY(char p, float *x, float *y)
{
    float W = g_par.field_w, R = g_par.field_r;
    switch (p)
    {
        case 'A': *x = 0; *y = 0;     break;
        case 'B': *x = W; *y = 0;     break;
        case 'C': *x = W; *y = 2 * R; break;
        default : *x = 0; *y = 2 * R; break;   /* D */
    }
}

/*----------------------------------------------------------------------------
 * 直线段 a -> b, 终点向下一段弧的圆心 (cx, cy) 内收 aim mm.
 *
 * 为什么要内收: 直线到达的点 (B/C/D/A) 都是弧的端点, 弧从这里"拐走".
 *   车稍微偏到圆外一点点, 灰度就永远碰不到线 (仿真里题3 在 D 点就这么丢的).
 *   瞄准点往圆里收一点, 车一定是从圆内"切进"黑线, 一定能看到.
 *   对角线(题3/4) 用 aim, 沿切线进弧(题1/2) 只收 0.4*aim (不然见线会太晚).
 *--------------------------------------------------------------------------*/
static uint8_t s_line_cnt = 0;

static void AddLine(char a, char b, float cx, float cy, float aim)
{
    Seg_t *s = &s_seg[s_nseg++];
    float dx, dy, k;
    memset(s, 0, sizeof(*s));
    s->type = SEG_LINE; s->from = a; s->to = b;
    PointXY(a, &s->x0, &s->y0);
    PointXY(b, &s->x1, &s->y1);
    dx = cx - s->x1; dy = cy - s->y1;
    k = F_Sqrt(dx * dx + dy * dy);
    if (k > 1.0f) { s->x1 += aim * dx / k; s->y1 += aim * dy / k; }
    dx = s->x1 - s->x0; dy = s->y1 - s->y0;
    s->len = F_Sqrt(dx * dx + dy * dy);
    s->dir = F_Atan2(dy, dx);
    s->line_no = ++s_line_cnt;
}

static void AddArc(char a, char b, int8_t turn, float exit_yaw)
{
    Seg_t *s = &s_seg[s_nseg++];
    memset(s, 0, sizeof(*s));
    s->type = SEG_ARC; s->from = a; s->to = b;
    PointXY(a, &s->x0, &s->y0);
    PointXY(b, &s->x1, &s->y1);
    s->len = PI_F * g_par.field_r;
    s->turn = turn;
    s->exit_yaw = exit_yaw;
}

void Track_Begin(uint8_t mode)
{
    float W = g_par.field_w, R = g_par.field_r;
    float aim_t = 0.4f * g_par.aim;     /* 切线进弧 */
    float aim_d = g_par.aim;            /* 对角线进弧 */

    if (mode < 1 || mode > 4) mode = 2;
    s_mode = mode;
    s_nseg = 0;
    s_line_cnt = 0;

    /* 右弧圆心 (W, R), 左弧圆心 (0, R) */
    if (mode == 1)
    {
        AddLine('A', 'B', W, R, aim_t);
    }
    else if (mode == 2)
    {
        AddLine('A', 'B', W, R, aim_t);
        AddArc ('B', 'C', +1, PI_F);    /* 右边的弧, 右转, 出口朝左 */
        AddLine('C', 'D', 0, R, aim_t);
        AddArc ('D', 'A', +1, 0.0f);    /* 左边的弧, 右转, 出口朝右 */
    }
    else
    {
        AddLine('A', 'C', W, R, aim_d); /* 对角线 */
        AddArc ('C', 'B', -1, PI_F);    /* 右边的弧, 但这次是左转 */
        AddLine('B', 'D', 0, R, aim_d); /* 对角线 */
        AddArc ('D', 'A', +1, 0.0f);    /* 左边的弧, 右转 */
    }

    s_laps = (mode == 4) ? (uint8_t)(g_par.laps + 0.5f) : 1;
    if (s_laps < 1) s_laps = 1;
    s_idx = 0; s_lap = 1; s_seg_s = 0; s_seg_d0 = 0; s_lost_ms = 0;
    s_acquired = 0; s_done = 0;
    s_left_line = 0; s_hit_n = 0; s_left_at = 0;
    Gray_EdgeReset();

    Pose_Reset(0.0f);                   /* 车放在 A 点, 车头朝 B */
    s_seg_yaw0 = 0.0f;
    s_fr_m = 0;
}

/* 本段结束 -> 切下一段; 返回到达的点 */
static char NextSeg(void)
{
    char reached = s_seg[s_idx].to;

    s_seg_s = 0; s_lost_ms = 0; s_acquired = 0;
    s_left_line = 0; s_hit_n = 0; s_left_at = 0;
    s_seg_yaw0 = s_pose.yaw;
    s_fr_m = 0;
    Gray_EdgeReset();
    s_seg_d0 = s_pose.dist;
    s_idx++;
    if (s_idx >= s_nseg)
    {
        if (s_lap >= s_laps) { s_done = 1; s_idx = s_nseg - 1; }
        else { s_idx = 0; s_lap++; }
    }
    return reached;
}

/*----------------------------------------------------------------------------
 * 弧出口校正: 用已知几何把里程计/陀螺的累计误差清掉
 *
 *   循线时是"探头"压在半径 R 的线上, 轮轴在它后面 L(=ahead) mm, 走的是内圈.
 *   所以探头离开线尾那一刻, 车头并不沿线尾切线, 而是差了 delta = asin(L/R)
 *   (L=100, R=400 时约 14.5°, 仿真实测 12°). 期望航向 = 切线 - turn*delta.
 *
 *   - 没有 MPU6050: 直接采用期望航向 (编码器航向漂得快)
 *   - 有 MPU6050  : 按 YSN 系数往期望航向拉一点, 抑制陀螺零偏的累计
 *   位置: 探头在线尾端点, 轮轴 = 端点 - L * (车头方向)
 *--------------------------------------------------------------------------*/
static float ArcExitYaw(const Seg_t *s)
{
    float L = g_par.ahead, R = g_par.field_r;
    float delta = (L < R) ? F_Atan2(L, F_Sqrt(R * R - L * L)) : 0.0f;
    return s->exit_yaw - (float)s->turn * delta;
}

static void SnapAtArcExit(const Seg_t *s)
{
    float L = g_par.ahead;
    float want = ArcExitYaw(s);
    float ey = s_pose.yaw + F_Wrap(want - s_pose.yaw);         /* 展开到当前 yaw 附近 */
    float k = Imu_Ok() ? g_par.yaw_snap : 1.0f;

    s_pose.yaw += k * (ey - s_pose.yaw);
    s_pose.x = s->x1 - L * F_Cos(s_pose.yaw);
    s_pose.y = s->y1 - L * F_Sin(s_pose.yaw);
}

void Track_Step(uint8_t on_line, uint8_t all_white, float dt, Guide_t *g)
{
    const Seg_t *s = &s_seg[s_idx];
    uint8_t last = (s_idx == s_nseg - 1) && (s_lap >= s_laps);

    memset(g, 0, sizeof(*g));
    if (s_done) { g->done = 1; return; }

    s_seg_s = s_pose.dist - s_seg_d0;

    if (s->type == SEG_LINE)
    {
        /*------------------------------------------------------------
         * 直线: LOS 制导. 取轨迹上"投影点前方 los mm"那个点, 车头对准它.
         * 横向偏了会自动斜着切回来, 比单纯"锁航向"抗干扰得多.
         *----------------------------------------------------------*/
        float ux = (s->x1 - s->x0) / s->len, uy = (s->y1 - s->y0) / s->len;
        float along = (s_pose.x - s->x0) * ux + (s_pose.y - s->y0) * uy;
        float trim = ((s->line_no == 1) ? g_par.trim1 : g_par.trim2) +
                     g_par.trim_lap * (float)(s_lap - 1);
        float err, sensor, scale;

        trim *= 0.01745329f;                    /* 度 -> rad */
        if (g_par.guide < 0.5f)
        {
            /* 锁绝对航向 (参考代码做法): 目标 = 本段几何方向 + 微调, 和里程准不准无关 */
            err = F_Wrap(s->dir + trim - s_pose.yaw);
        }
        else
        {
            /* LOS: 瞄准轨迹上投影点前方 los mm 的点, 横向偏了会斜着切回来 (要求里程准) */
            float la = along + g_par.los;
            float tx = s->x0 + ux * la, ty = s->y0 + uy * la;
            err = F_Wrap(F_Atan2(ty - s_pose.y, tx - s_pose.x) + trim - s_pose.yaw);
        }
        sensor = along + g_par.ahead;           /* 探头沿轨迹的位置 */

        g->steer   = STEER_HEADING;
        g->yaw_ref = s_pose.yaw + err;
        /* 末端线性减速: 离终点 APPROACH_MM 开始从 v_str 平滑降到 v_appr, 不再一步跳变 */
        {
            float remain = s->len - sensor;
            float k = (remain >= APPROACH_MM) ? 1.0f : ((remain <= 0.0f) ? 0.0f : remain / APPROACH_MM);
            g->v_ref = g_par.v_appr + (g_par.v_str - g_par.v_appr) * k;
        }
        /* 航向偏得多先减速, 转过来再加速 */
        scale = 1.0f - ((err < 0) ? -err : err);
        if (scale < 0.3f) scale = 0.3f;
        g->v_ref *= scale;

        /*------------------------------------------------------------
         * 到点判断 (事件驱动, 不依赖 FW 量得准不准):
         *   1. 起点可能压在弧线端点上 -> 先等灰度全白, 记"已离开起点线"
         *   2. 离线后至少走 LINE_MIN_TRAVEL_MM, 再连续 LINE_HIT_FRAMES 帧压线 = 到点
         *   3. 兜底: 走到 FW + STRAIGHT_OVER_MM 还没见线, 也判到点 (题1/最后一段就停车)
         *----------------------------------------------------------*/
        /* 离开起点线: 见过全白, 或者走够 LINE_LEAVE_MM (不再要求"不压线", 场地偏暗也能过) */
        if (!s_left_line && (all_white || s_seg_s >= LINE_LEAVE_MM))
        { s_left_line = 1; s_left_at = s_seg_s; }
        /* 碰到新线: 用边沿检测, 不用固定门槛 */
        s_hit_n = (Gray_EdgeHit() && s_left_line && sensor >= LINE_ARM_FRAC * s->len)
                ? (uint8_t)(s_hit_n < 250 ? s_hit_n + 1 : 250) : 0;
        (void)on_line;

        if ((s_hit_n >= LINE_HIT_FRAMES && s_seg_s - s_left_at >= LINE_MIN_TRAVEL_MM) ||
            sensor >= (last ? s->len + STRAIGHT_LAST_MM
                            : s->len * STRAIGHT_OVER_FRAC + STRAIGHT_OVER_MM))
        {
            g->blind  = (s_hit_n < LINE_HIT_FRAMES);
            g->left_line = s_left_line;
            g->seg_mm = s_seg_s;
            g->event = NextSeg();
            if (last) g->done = 1;
        }
    }
    else
    {
        /*------------------------------------------------------------
         * 弧: 循线 + 曲率前馈 omega = v / R (右转为正)
         *----------------------------------------------------------*/
        float v = g_par.v_arc;
        if (s_seg_s < 150.0f && g_par.v_appr < v) v = g_par.v_appr;   /* 入弧先慢 */

        g->steer    = STEER_LINE;
        g->v_ref    = v;
        g->omega_ff = (float)s->turn * v / g_par.field_r * g_par.arc_ff;   /* 只是辅助, AFF:0 可关掉 */

        {   /* 估 FR: 记录车头转过 30 度和 150 度时的里程 (只用稳定转弯的中段) */
            float th = s_pose.yaw - s_seg_yaw0;
            if (th < 0) th = -th;
            if (!(s_fr_m & 1) && th >= 0.5236f) { s_fr_m |= 1; s_fr_s1 = s_seg_s; s_fr_t1 = th; }
            if (!(s_fr_m & 2) && th >= 2.3562f)   /* 135 度: D->A 弧实测出弧时只转 145 度 */ { s_fr_m |= 2; s_fr_s2 = s_seg_s; s_fr_t2 = th; }
        }

        {   /* 转过头保护: 半圆只该转 180 度; 超过 ARC_MAX_TURN_DEG 就是在空白处绕圈 */
            float th = s_pose.yaw - s_seg_yaw0;
            if (th < 0) th = -th;
            if (th > ARC_MAX_TURN_DEG * 0.01745329f) { g->fault = TRK_F_LOST; return; }
        }

        if (all_white)
        {
            s_lost_ms += dt * 1000.0f;
            if (s_seg_s >= ARC_MIN_MM && s_lost_ms >= ARC_EXIT_WHITE_MS)
            {
                /* 估半径: 循线时轮轴走内圈, 半径 r = 里程 / 转角;
                 * 灰度探头在轮轴前 L 处压着线, 所以线的半径 R = sqrt(r^2 + L^2) */
                {
                    float th = s_pose.yaw - s_seg_yaw0;
                    if (th < 0) th = -th;
                    g->arc_deg = th * 57.29578f;
                    if (s_fr_m == 3 && s_fr_t2 > s_fr_t1 + 0.5f)
                    {
                        float r = (s_fr_s2 - s_fr_s1) / (s_fr_t2 - s_fr_t1), L = g_par.ahead;
                        g->arc_r = F_Sqrt(r * r + L * L);
                    }
                }
                SnapAtArcExit(s);               /* 线尾 = 到点 */
                g->event = NextSeg();
                if (last) g->done = 1;
            }
            else if (s_lost_ms > LINE_LOST_HOLD_MS)
            {
                g->fault = s_acquired ? TRK_F_LOST : TRK_F_NOARC;   /* 找不回线: 停车, 不原地转圈 */
            }
            else
            {
                g->steer = STEER_HOLD;          /* 暂时没线: 保持上一次的转向继续找 */
            }
        }
        else
        {
            s_lost_ms = 0;
            if (on_line) s_acquired = 1;
        }
    }
}

uint8_t      Track_Mode(void)        { return s_mode; }
uint8_t      Track_Lap(void)         { return s_lap; }
uint8_t      Track_LapTotal(void)    { return s_laps; }
uint8_t      Track_SegIndex(void)    { return s_idx; }
uint8_t      Track_SegCount(void)    { return s_nseg; }
const Seg_t *Track_Seg(void)         { return &s_seg[s_idx]; }
float        Track_SegProgress(void) { return s_seg_s; }
char         Track_NextPoint(void)   { return s_seg[s_idx].to; }
