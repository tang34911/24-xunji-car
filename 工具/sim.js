// 闭环仿真: 逐行对照 track.c / control.c(RunStep) / pid.c 翻译, 参数取 board.h 默认值
// 用法: node sim.js [mode] [speedPct] [seed]
'use strict';
const PI = Math.PI, TWO_PI = 2 * PI;
const P = {
  v_str: 400, v_arc: 300, v_appr: 220, lkp: 0.030, lkd: 0.0020, arc_ff: 1.0,
  hkp: 4.0, hkd: 0.15, los: 150, skp: 0.05, ski: 0.6, sff: 0.075,
  pwm_lim: 80, dead_l: 8, dead_r: 8, slew: 4,
  wheel_d: 65, track_w: 158.8, cpr: 1560, pitch: 12, ahead: 100,
  field_w: +(process.env.FWPAR || 1600), field_r: 400, laps: 4, aim: 50,
};
const C = { CONTROL_MS: 10, APPROACH_MM: +(process.env.APPR || 300), ACCEL: 1200, V_ABS_MAX: 900, OMEGA_MAX: 3.0,
  STRAIGHT_OVER: 250, ARC_ACQ: 350, SEARCH: 1.5, LOST_HOLD: 500, LINE_ON: 0.55, LINE_OFF: 0.30, LINE_W: 0.15,
  HEAD_ERR_MAX: 1.75, STALL_PWM: 35, SPD_I_MAX: 30 };

const args = process.argv.slice(2);
const MODE = +(args[0] || 3), SPD = +(args[1] || 100);
let seed = +(args[2] || 1);
const rnd = () => { seed = (seed * 1103515245 + 12345) & 0x7fffffff; return seed / 0x7fffffff; };
const gauss = () => { let s = 0; for (let i = 0; i < 6; i++) s += rnd(); return s - 3; };

const wrap = a => { while (a > PI) a -= TWO_PI; while (a < -PI) a += TWO_PI; return a; };
const clamp = (v, lo, hi) => v < lo ? lo : v > hi ? hi : v;

// ---------------- PID (pid.c) ----------------
function pidNew(kp, ki, kd, imax, omax) { return { kp, ki, kd, i_max: imax, out_max: omax, deadband: 0, d_lpf: 1, i: 0, prev: 0, d: 0, first: 1 }; }
function pidReset(p) { p.i = 0; p.prev = 0; p.d = 0; p.first = 1; }
function pidUpdate(p, e, dt) {
  if (e < p.deadband && e > -p.deadband) e = 0;
  const rd = p.first ? 0 : (e - p.prev) / dt;
  p.d += p.d_lpf * (rd - p.d); p.prev = e; p.first = 0;
  const inew = clamp(p.i + p.ki * e * dt, -p.i_max, p.i_max);
  let out = p.kp * e + inew + p.kd * p.d;
  if ((out > p.out_max && e > 0) || (out < -p.out_max && e < 0)) out = p.kp * e + p.i + p.kd * p.d; else p.i = inew;
  return clamp(out, -p.out_max, p.out_max);
}

// ---------------- 赛道几何 ----------------
const W = +(process.env.REALW || 1600), R = +(process.env.FRPAR || P.field_r);  // 固件以为的半径
const RR = +(process.env.REALR || 400);  // 真实场地半径
const WP = P.field_w;  // 固件以为的场地
const PT = { A: [0, 0], B: [WP, 0], C: [WP, 2 * R], D: [0, 2 * R] };
// 黑线: 右弧 圆心(W,R) x>=W, 左弧 圆心(0,R) x<=0
function distToLine(x, y) {
  let d = 1e9;
  if (x >= W) d = Math.min(d, Math.abs(Math.hypot(x - W, y - RR) - RR));
  else d = Math.min(d, Math.hypot(x - W, y - 0), Math.hypot(x - W, y - 2 * RR));
  if (x <= 0) d = Math.min(d, Math.abs(Math.hypot(x, y - RR) - RR));
  else d = Math.min(d, Math.hypot(x, y), Math.hypot(x, y - 2 * RR));
  return d;
}

// ---------------- track.c ----------------
let leftLine = 0, hitN = 0, leftAt = 0, lineCnt = 0;
const bg = new Array(8).fill(0); let bgOk = 0, edgeHit = 0;
const OLD = !!process.env.OLD, OLDARC = !!process.env.OLDARC;
const GDM = +(process.env.GDM || 0), T1 = +(process.env.T1 || 0), T2 = +(process.env.T2 || 0), LT = +(process.env.LT || 0);
let seg = [], idx = 0, lap = 1, laps = 1, segD0 = 0, lostMs = 0, acquired = 0, done = 0;
const pose = { x: 0, y: 0, yaw: 0, dist: 0 };
function addLine(a, b, cx, cy, aim) { const [x0, y0] = PT[a]; let [x1, y1] = PT[b]; { const dx = cx - x1, dy = cy - y1, k = Math.hypot(dx, dy); x1 += aim * dx / k; y1 += aim * dy / k; } lineCnt++; seg.push({ type: 0, from: a, to: b, x0, y0, x1, y1, len: Math.hypot(x1 - x0, y1 - y0), dir: Math.atan2(y1 - y0, x1 - x0), no: lineCnt }); }
function addArc(a, b, turn, ey) { const [x0, y0] = PT[a], [x1, y1] = PT[b]; seg.push({ type: 1, from: a, to: b, x0, y0, x1, y1, len: PI * R, turn, exit_yaw: ey }); }
function trackBegin(m) { bgOk = 0;
  seg = []; lineCnt = 0;
  const at = 0.4 * P.aim, ad = P.aim;
  if (m === 1) addLine('A', 'B', W, R, at);
  else if (m === 2) { addLine('A', 'B', W, R, at); addArc('B', 'C', +1, PI); addLine('C', 'D', 0, R, at); addArc('D', 'A', +1, 0); }
  else { addLine('A', 'C', W, R, ad); addArc('C', 'B', -1, PI); addLine('B', 'D', 0, R, ad); addArc('D', 'A', +1, 0); }
  laps = m === 4 ? P.laps : 1; idx = 0; lap = 1; segD0 = 0; lostMs = 0; acquired = 0; done = 0;
  Object.assign(pose, { x: 0, y: 0, yaw: 0, dist: 0 });
}
function nextSeg() {
  segYaw0 = pose.yaw; frM = 0; const r = seg[idx].to; lostMs = 0; acquired = 0; leftLine = 0; hitN = 0; leftAt = 0; bgOk = 0; segD0 = pose.dist; idx++;
  if (idx >= seg.length) { if (lap >= laps) { done = 1; idx = seg.length - 1; } else { idx = 0; lap++; } }
  return r;
}
const IMU_OK = !process.env.NOIMU; const exitErr = [];
function snap(s) {
  const L = P.ahead, delta = Math.asin(L / R), want = s.exit_yaw - s.turn * delta;
  const ey = pose.yaw + wrap(want - pose.yaw);
  const k = IMU_OK ? +(process.env.SNAPK || (OLDARC ? 0.5 : 0)) : 1;
  exitErr.push((wrap(car.yaw - want) * 57.3).toFixed(1) + '/' + (wrap(pose.yaw - want) * 57.3).toFixed(1));
  pose.yaw += k * (ey - pose.yaw);
  pose.x = s.x1 - L * Math.cos(pose.yaw); pose.y = s.y1 - L * Math.sin(pose.yaw);
}
function trackStep(onLine, allWhite, dt) {
  const s = seg[idx], last = idx === seg.length - 1 && lap >= laps;
  const g = { steer: 0, yaw_ref: 0, omega_ff: 0, v_ref: 0, event: 0, done: 0, fault: 0 };
  if (done) { g.done = 1; return g; }
  const segS = pose.dist - segD0;
  if (s.type === 0) {
    const ux = (s.x1 - s.x0) / s.len, uy = (s.y1 - s.y0) / s.len;
    const along = (pose.x - s.x0) * ux + (pose.y - s.y0) * uy, la = along + P.los;
    const tx = s.x0 + ux * la, ty = s.y0 + uy * la;
    const trim = ((s.no === 1 ? T1 : T2) + LT * (lap - 1)) * PI / 180;
    const err = GDM ? wrap(Math.atan2(ty - pose.y, tx - pose.x) + trim - pose.yaw)
                    : wrap(s.dir + trim - pose.yaw);
    const sensor = along + P.ahead;
    g.steer = 0; g.yaw_ref = pose.yaw + err;
    { const rem = s.len - sensor, k = rem >= C.APPROACH_MM ? 1 : rem <= 0 ? 0 : rem / C.APPROACH_MM;
      g.v_ref = process.env.STEP ? (sensor > s.len - C.APPROACH_MM ? P.v_appr : P.v_str) : P.v_appr + (P.v_str - P.v_appr) * k; }
    g.v_ref *= Math.max(0.3, 1 - Math.abs(err));
    if (OLD) {
      if (!leftLine && (allWhite || (!onLine && segS >= 150))) { leftLine = 1; leftAt = segS; }
      hitN = (onLine && leftLine && sensor >= 0.5 * s.len) ? hitN + 1 : 0;
    } else {
      if (!leftLine && (allWhite || segS >= 150)) { leftLine = 1; leftAt = segS; }
      hitN = (edgeHit && leftLine && sensor >= 0.5 * s.len) ? hitN + 1 : 0;
    }
    if ((hitN >= 2 && segS - leftAt >= 200) || sensor >= (OLD ? s.len * 1.15 + 250 : (last ? s.len + 100 : s.len * 1.05 + 150))) {
      g.blind = hitN < 2; g.event = nextSeg(); if (last) g.done = 1;
    }
  } else {
    let v = P.v_arc; if (segS < 150 && P.v_appr < v) v = P.v_appr;
    g.steer = 1; g.v_ref = v; g.omega_ff = s.turn * v / R * P.arc_ff;
    if (!OLDARC) {
      { const th = Math.abs(pose.yaw - segYaw0); if (!(frM & 1) && th >= 0.5236) { frM |= 1; frS1 = segS; frT1 = th; } if (!(frM & 2) && th >= 2.618) { frM |= 2; frS2 = segS; frT2 = th; } }
      if (allWhite) {
        lostMs += dt * 1000;
        if (segS >= 400 && lostMs >= 100) { const th = Math.abs(pose.yaw - segYaw0); if (frM === 3) { const r = (frS2 - frS1) / (frT2 - frT1); frEst.push(Math.round(Math.hypot(r, P.ahead)) + '@' + Math.round(th*57.3) + 'deg'); } snap(s); g.event = nextSeg(); if (last) g.done = 1; }
        else if (lostMs > C.LOST_HOLD) g.fault = acquired ? 1 : 2;
        else g.steer = 2;
      } else { lostMs = 0; if (onLine) acquired = 1; }
      return g;
    }
    if (allWhite) {
      lostMs += dt * 1000;
      const want = s.exit_yaw - s.turn * Math.asin(P.ahead / R), yerr = wrap(pose.yaw - want);
      const yawOk = Math.abs(yerr) < 0.61;
      if (acquired && lostMs >= 30 && ((yawOk && segS >= 0.6 * s.len) || segS >= 0.95 * s.len)) { snap(s); g.event = nextSeg(); if (last) g.done = 1; }
      else if (!acquired && segS > C.ARC_ACQ) g.fault = 2;
      else if (!acquired) { g.steer = 2; g.omega_ff *= C.SEARCH; }
      else if (acquired && lostMs > C.LOST_HOLD) g.fault = 1;
      else g.steer = 2;
    } else { lostMs = 0; if (onLine) acquired = 1; }
    if (!g.event && !g.fault && segS > 1.4 * s.len) { snap(s); g.event = nextSeg(); if (last) g.done = 1; }
  }
  return g;
}

// ---------------- 车辆真值模型 ----------------
const car = { x: +(process.env.X0 || 0), y: 0, yaw: 0, vl: 0, vr: 0, cntL: 0, cntR: 0 };
const SLIP = +(process.env.SLIP || 0.985);
const ODO = +(process.env.ODO || 1);   // 真实轮径 / 固件以为的轮径
const TAU = 0.08, VMAX100 = 1150;           // 100% PWM 稳态 ~1150mm/s, 电机时间常数 80ms
const DEAD_REAL = 6;                        // 真实死区 6%
const mmPerCnt = PI * P.wheel_d / P.cpr;
const gyroBias = +(process.env.BIAS || 0.004);                     // 残余零偏 rad/s (~0.23°/s)
function motorStep(pwm, v, dt) {
  const eff = Math.max(0, Math.abs(pwm) - DEAD_REAL) / (100 - DEAD_REAL) * VMAX100 * Math.sign(pwm);
  return v + (eff - v) * dt / TAU;
}
function grayRead() {
  const b = []; const cx = car.x + P.ahead * Math.cos(car.yaw), cy = car.y + P.ahead * Math.sin(car.yaw);
  const nx = -Math.sin(car.yaw), ny = Math.cos(car.yaw);   // 车右侧方向 (y 向下坐标系)
  for (let i = 0; i < 8; i++) {
    const off = (i - 3.5) * P.pitch;
    const sx = cx + nx * off, sy = cy + ny * off;
    const d = distToLine(sx, sy);
    let v = clamp((9 + 4 - d) / 8, 0, 1);  // 线半宽 9mm, 光斑边缘 4mm 软过渡
    v = clamp(v + gauss() * 0.03 + (+(process.env.DARK || 0)) + (i === 5 ? +(process.env.CH6 || 0) : 0), 0, 1);
    b.push(v);
  }
  let sum = 0, ws = 0, bmax = 0;
  for (let i = 0; i < 8; i++) { if (b[i] > bmax) bmax = b[i]; if (b[i] > C.LINE_W) { const x = (i - 3.5) * P.pitch; sum += b[i]; ws += b[i] * x; } }
  return { b, bmax, pos: sum > 0.05 ? ws / sum : null };
}

// ---------------- control.c RunStep ----------------
const head = pidNew(P.hkp, 0, P.hkd, 0, C.OMEGA_MAX); head.d_lpf = 0.5;
const line = pidNew(P.lkp, 0, P.lkd, 0, C.OMEGA_MAX); line.d_lpf = 0.5;
const pl = pidNew(P.skp, P.ski, 0, C.SPD_I_MAX, P.pwm_lim), pr = pidNew(P.skp, P.ski, 0, C.SPD_I_MAX, P.pwm_lim);
pl.deadband = pr.deadband = 2;
let segYaw0 = 0, frM = 0, frS1 = 0, frS2 = 0, frT1 = 0, frT2 = 0; const frEst = [];
let lastOmega = 0, gb = 0, vCmd = 0, prevSteer = -1, outL = 0, outR = 0, lastPos = 0, onLine = 0, measVL = 0, measVR = 0;
function shape(cmd, prev, dead) {
  const lim = P.pwm_lim; if (cmd < 0) cmd = 0; cmd = clamp(cmd, -lim, lim);
  let out = cmd < 0.5 ? 0 : dead + (lim - dead) * cmd / lim;
  if (out > prev + P.slew) out = prev + P.slew;
  return clamp(out, 0, lim);
}

trackBegin(MODE);
const dt = C.CONTROL_MS / 1000;
let stopInfo = '';
let t = 0, events = [], maxOff = 0, maxOffArc = 0, fault = 0, finished = 0, blind = 0;
let maxPwm = 0, stallMs = 0;
const trace = [];
while (t < 200) {
  // --- 真值推进 (1ms 子步) ---
  for (let k = 0; k < 10; k++) {
    const h = dt / 10;
    car.vl = motorStep(outL, car.vl, h); car.vr = motorStep(outR, car.vr, h);
    const v = (car.vl + car.vr) / 2, w = (car.vl - car.vr) / P.track_w * SLIP; // 轮距误差/打滑 1.5%
    car.x += v * Math.cos(car.yaw) * h; car.y += v * Math.sin(car.yaw) * h; car.yaw += w * h;
    car.cntL += car.vl * h / mmPerCnt; car.cntR += car.vr * h / mmPerCnt;
  }
  t += dt;
  // --- 编码器 (量化) ---
  const nl = Math.floor(car.cntL), nr = Math.floor(car.cntR);
  const dl = (nl - (car.pl || 0)) * mmPerCnt / ODO, dr = (nr - (car.pr || 0)) * mmPerCnt / ODO; car.pl = nl; car.pr = nr;
  measVL += 0.5 * (dl / dt - measVL); measVR += 0.5 * (dr / dt - measVR);
  // --- 陀螺 ---
  const trueRate = (car.vl - car.vr) / P.track_w * SLIP;
  let rate = trueRate + gyroBias + gauss() * 0.01;
  { const er = (dl - dr) / P.track_w / dt;
    if (!process.env.NOGB && prevSteer === 0 && Math.abs(er) < 0.15 && vCmd > 100) { gb += (dt / 3) * ((rate - er) - gb); gb = clamp(gb, -0.02, 0.02); }
    rate -= gb; }
  // --- 位姿 ---
  { const dyaw = IMU_OK ? rate * dt : (dl - dr) / P.track_w, ds = (dl + dr) / 2, mid = pose.yaw + dyaw / 2; pose.x += ds * Math.cos(mid); pose.y += ds * Math.sin(mid); pose.yaw += dyaw; pose.dist += Math.abs(ds); }
  // --- 灰度 ---
  const gr = grayRead();
  { let e = 0, hit = 0;
    for (let i = 0; i < 8; i++) {
      if (!bgOk) bg[i] = gr.b[i];
      const d = gr.b[i] - bg[i]; if (d > e) e = d;
      if (d > 0.30 && gr.b[i] > 0.45) hit = 1;
      if (d < 0) bg[i] += 0.30 * d; else if (d < 0.30) bg[i] += 0.01 * d;
    }
    bgOk = 1; edgeHit = hit; }
  if (gr.bmax > C.LINE_ON) onLine = 1; else if (gr.bmax < C.LINE_OFF) onLine = 0;
  const allWhite = gr.bmax < C.LINE_OFF;
  if (gr.pos !== null) lastPos = gr.pos;
  // --- 路线 ---
  const g = trackStep(onLine, allWhite, dt);
  if (g.fault) { fault = g.fault; break; }
  if (g.event) { events.push({ pt: g.event, t: +t.toFixed(2), x: Math.round(car.x), y: Math.round(car.y), blind: !!g.blind }); if (g.blind) blind++; }
  if (g.done) {
    finished = 1;
    const hitX = car.x + P.ahead * Math.cos(car.yaw), hitY = car.y + P.ahead * Math.sin(car.yaw);
    const v0 = (car.vl + car.vr) / 2;
    const coast = !!process.env.COAST;
    for (let k = 0; k < 3000; k++) {          // 1ms 步长
      const h = 0.001;
      const decel = coast ? 300 : 0;           // 滑行: 只有摩擦, 约 300mm/s^2
      for (const w of ['vl', 'vr']) {
        if (coast) car[w] = Math.max(0, car[w] - decel * h);
        else car[w] += (0 - car[w]) * h / (TAU / 3);   // 短路制动: 反电动势电流制动, 比开路快约 3 倍
      }
      const v = (car.vl + car.vr) / 2; car.x += v * Math.cos(car.yaw) * h; car.y += v * Math.sin(car.yaw) * h;
      if (v < 1) break;
    }
    const fx = car.x + P.ahead * Math.cos(car.yaw), fy = car.y + P.ahead * Math.sin(car.yaw);
    stopInfo = `碰线时速度 ${v0.toFixed(0)}mm/s, 碰线后又走了 ${Math.hypot(fx - hitX, fy - hitY).toFixed(0)}mm (${coast ? '滑行' : '急刹'})`;
    break;
  }
  // --- 转向 ---
  if (g.steer !== prevSteer) { pidReset(head); pidReset(line); } prevSteer = g.steer;
  let omega;
  if (g.steer === 0) { const e = g.yaw_ref - pose.yaw; omega = pidUpdate(head, e, dt); if (Math.abs(e) > C.HEAD_ERR_MAX) { fault = 6; break; } }
  else if (g.steer === 1) omega = g.omega_ff + pidUpdate(line, lastPos, dt);
  else { if (lastOmega === 0) lastOmega = g.omega_ff; omega = OLDARC ? g.omega_ff : lastOmega; }
  omega = clamp(omega, -C.OMEGA_MAX, C.OMEGA_MAX); lastOmega = omega;
  // --- 速度 ---
  const vt = clamp(g.v_ref * SPD / 100, 0, C.V_ABS_MAX), dv = C.ACCEL * dt;
  if (vCmd < vt - dv) vCmd += dv; else if (vCmd > vt + dv) vCmd -= dv * 1.5; else vCmd = vt;
  let tl = vCmd + omega * P.track_w / 2, tr = vCmd - omega * P.track_w / 2;
  if (tr < 0) { tl -= tr; tr = 0; } if (tl < 0) { tr -= tl; tl = 0; }
  tl = clamp(tl, 0, C.V_ABS_MAX); tr = clamp(tr, 0, C.V_ABS_MAX);
  const cl = tl > 1 ? P.sff * tl + pidUpdate(pl, tl - measVL, dt) : (pidReset(pl), 0);
  const cr = tr > 1 ? P.sff * tr + pidUpdate(pr, tr - measVR, dt) : (pidReset(pr), 0);
  outL = shape(cl, outL, P.dead_l); outR = shape(cr, outR, P.dead_r);
  maxPwm = Math.max(maxPwm, outL, outR);
  // --- 记录离线距离(轮轴中心到"理想路线") ---
  const s = seg[idx];
  if (s.type === 1) { const cx = s.turn > 0 ? (s.from === 'B' ? W : 0) : W; const off = Math.abs(Math.hypot(car.x - cx, car.y - R) - R); if (pose.dist - segD0 > 200) maxOffArc = Math.max(maxOffArc, off); }
  if ((Math.round(t * 100) % 10) === 0) trace.push([+t.toFixed(1), Math.round(car.x), Math.round(car.y), Math.round(car.yaw * 57.3), Math.round(outL), Math.round(outR), s.type ? 'ARC' : 'LIN', s.to]);
}
// 终点位置误差
const endPt = MODE === 1 ? PT.B : PT.A;
const front = [car.x + P.ahead * Math.cos(car.yaw), car.y + P.ahead * Math.sin(car.yaw)];
console.log(`MODE ${MODE} SPD ${SPD}% seed ${args[2] || 1}: ${finished ? 'FINISHED' : 'FAULT ' + fault} t=${t.toFixed(2)}s`);
console.log('exit yaw err true/est (deg):', exitErr.join(' '));
if (stopInfo) console.log(stopInfo);
if (frEst.length) console.log('FR 估计:', frEst.join('  '));
console.log('events:', events.map(e => `${e.pt}@${e.t}s(${e.x},${e.y})${e.blind ? '!blind' : ''}`).join('  '));
console.log(`end axle=(${Math.round(car.x)},${Math.round(car.y)}) front=(${Math.round(front[0])},${Math.round(front[1])}) target=${endPt} maxArcOff=${maxOffArc.toFixed(1)}mm maxPWM=${maxPwm.toFixed(1)}% blind=${blind}`);
if (process.env.TRACE) for (const r of trace) console.log(r.join('\t'));
