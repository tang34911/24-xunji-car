# -*- coding: utf-8 -*-
"""
生成《嘻哈队 循迹小车 · 接线总图》SVG。
数据源：F:\\24电赛\\接线\\Netlist_Schematic1_2026-11-05.tel
       F:\\24电赛\\24循迹小车\\24循迹小车\\User\\Hardware\\board.h
"""
from pathlib import Path
from html import escape

W, H = 2200, 1580
FONT = "Microsoft YaHei, Segoe UI, Noto Sans SC, sans-serif"
MONO = "Consolas, Cascadia Mono, monospace"

INK = "#1f2937"
MUTED = "#6b7280"
FAINT = "#9ca3af"
LINE = "#e5e7eb"
PAPER = "#ffffff"

GREEN = "#2f6b4f"
GREEN_L = "#f3faf6"
RED = "#dc2626"
RED_L = "#fef2f2"
ORANGE = "#ea580c"
ORANGE_L = "#fff7ed"
PURPLE = "#7c3aed"
PURPLE_L = "#f5f3ff"
BLUE = "#2563eb"
BLUE_L = "#eff6ff"
TEAL = "#0d9488"
AMBER = "#d97706"
AMBER_L = "#fffbeb"
SLATE = "#475569"

parts = []


def add(s):
    parts.append(s)


def text(x, y, s, fs=12, fill=INK, weight="400", anchor="start",
         opacity=1.0, family=FONT, style="", letter_spacing=None):
    s = escape(str(s))
    extra = f' letter-spacing="{letter_spacing}"' if letter_spacing else ""
    style_attr = f' font-style="{style}"' if style else ""
    add(f'<text x="{x:.1f}" y="{y:.1f}" font-family="{family}" font-size="{fs}" '
        f'fill="{fill}" font-weight="{weight}" text-anchor="{anchor}" '
        f'opacity="{opacity}"{style_attr}{extra}>{s}</text>')


def rect(x, y, w, h, fill=PAPER, stroke=None, sw=1.2, rx=8, dash=None,
         opacity=1.0, shadow=False):
    attrs = [f'x="{x:.1f}"', f'y="{y:.1f}"', f'width="{w:.1f}"', f'height="{h:.1f}"',
             f'fill="{fill}"', f'rx="{rx}"', f'opacity="{opacity}"']
    if stroke:
        attrs += [f'stroke="{stroke}"', f'stroke-width="{sw}"']
    if dash:
        attrs.append(f'stroke-dasharray="{dash}"')
    if shadow:
        attrs.append('filter="url(#soft)"')
    add(f'<rect {" ".join(attrs)}/>')


def line(x1, y1, x2, y2, stroke=INK, sw=1.4, dash=None, marker=None, opacity=1.0):
    attrs = [f'x1="{x1:.1f}"', f'y1="{y1:.1f}"', f'x2="{x2:.1f}"', f'y2="{y2:.1f}"',
             f'stroke="{stroke}"', f'stroke-width="{sw}"', 'stroke-linecap="round"',
             f'opacity="{opacity}"']
    if dash:
        attrs.append(f'stroke-dasharray="{dash}"')
    if marker:
        attrs.append(f'marker-end="url(#{marker})"')
    add(f'<line {" ".join(attrs)}/>')


def path(d, stroke=INK, sw=1.4, fill="none", dash=None, opacity=1.0, marker=None):
    attrs = [f'd="{d}"', f'stroke="{stroke}"', f'stroke-width="{sw}"',
             f'fill="{fill}"', 'stroke-linejoin="round"', 'stroke-linecap="round"',
             f'opacity="{opacity}"']
    if dash:
        attrs.append(f'stroke-dasharray="{dash}"')
    if marker:
        attrs.append(f'marker-end="url(#{marker})"')
    add(f'<path {" ".join(attrs)}/>')


def circle(cx, cy, r, fill, stroke=None, sw=1.0, opacity=1.0):
    attrs = [f'cx="{cx:.1f}"', f'cy="{cy:.1f}"', f'r="{r}"', f'fill="{fill}"', f'opacity="{opacity}"']
    if stroke:
        attrs += [f'stroke="{stroke}"', f'stroke-width="{sw}"']
    add(f'<circle {" ".join(attrs)}/>')


def badge(x, y, label, fill="#1f2937", fg="#ffffff", w=None, h=18, fs=9.5):
    if w is None:
        w = max(30, text_w(label, fs) + 14)
    rect(x, y, w, h, fill, rx=4)
    text(x + w / 2, y + h - 5.5, label, fs, fg, "700", "middle")


def cable_tag(x, y, label):
    """排线标签：浅色小牌，避免遮挡线束。"""
    w = max(30, text_w(label, 9.5) + 14)
    rect(x, y, w, 18, "#ffffff", "#cbd5e1", 1.0, rx=4)
    text(x + w / 2, y + 13, label, 9.5, SLATE, "700", "middle")


def text_w(s, fs):
    w = 0.0
    for ch in s:
        w += fs * (1.0 if ord(ch) > 0x2E7F else 0.56)
    return w


def fit(s, maxw, fs):
    s = str(s)
    if text_w(s, fs) <= maxw:
        return s
    while s and text_w(s + "…", fs) > maxw:
        s = s[:-1]
    return s + "…"


def sig_color(sig, fallback=INK):
    if "12V" in sig:
        return RED
    if "5V" in sig:
        return ORANGE
    if "3V3" in sig:
        return PURPLE
    if "GND" in sig:
        return "#111827"
    if "SCL" in sig or "SDA" in sig:
        return TEAL
    if "TX" in sig or "RX" in sig or "TXD" in sig or "RXD" in sig:
        return BLUE
    if "PA" in sig or "PB" in sig or "PC" in sig:
        return BLUE
    if "LEFT" in sig or "RIGHT" in sig or "OUT" in sig or "AD" in sig or sig in ("A", "B"):
        return GREEN
    return fallback


def card(x, y, w, h, title, subtitle=None, fill=PAPER, stroke=LINE, title_color=INK, title_dx=18):
    rect(x, y, w, h, fill, stroke, 1.4, rx=14, shadow=True)
    text(x + title_dx, y + 28, title, 16, title_color, "700")
    if subtitle:
        text(x + title_dx, y + 48, subtitle, 10.5, MUTED)


def module_left_conn(x, y0, n, pitch, labels, title, show_labels=True):
    """模块右侧的排针：线从右边出去。"""
    body_h = (n - 1) * pitch + 16
    rect(x, y0 - 8, 14, body_h, "#1f2937", "#0f172a", 1.0, rx=4)
    ys = []
    for i in range(n):
        py = y0 + i * pitch
        ys.append(py)
        line(x + 14, py, x + 20, py, "#94a3b8", 2.2)
        circle(x + 20, py, 3.1, "#fbbf24")
        text(x + 7, py + 3, str(i + 1), 8, "#fbbf24", "700", "middle")
        if show_labels:
            text(x - 7, py + 3.8, labels[i], 9.4, sig_color(labels[i]), "600", "end")
    return ys


def carrier_left_conn(x, y0, n, pitch, labels, title, show_labels=True):
    """载板左侧的排针：线从左边进来。"""
    body_h = (n - 1) * pitch + 16
    rect(x, y0 - 8, 14, body_h, "#1f2937", "#0f172a", 1.0, rx=4)
    ys = []
    for i in range(n):
        py = y0 + i * pitch
        ys.append(py)
        line(x - 6, py, x, py, "#94a3b8", 2.2)
        circle(x - 6, py, 3.1, "#fbbf24")
        text(x + 7, py + 3, str(i + 1), 8, "#fbbf24", "700", "middle")
        if show_labels:
            text(x + 22, py + 3.8, labels[i], 9.4, sig_color(labels[i]), "600", "start")
    return ys


def carrier_right_conn(x, y0, n, pitch, labels, title, show_labels=True):
    """载板右侧的排针：线从右边出去。"""
    body_h = (n - 1) * pitch + 16
    rect(x, y0 - 8, 14, body_h, "#1f2937", "#0f172a", 1.0, rx=4)
    ys = []
    for i in range(n):
        py = y0 + i * pitch
        ys.append(py)
        line(x + 14, py, x + 20, py, "#94a3b8", 2.2)
        circle(x + 20, py, 3.1, "#fbbf24")
        text(x + 7, py + 3, str(i + 1), 8, "#fbbf24", "700", "middle")
        if show_labels:
            text(x - 7, py + 3.8, labels[i], 9.4, sig_color(labels[i]), "600", "end")
    return ys


def module_right_conn(x, y0, n, pitch, labels, title, show_labels=True):
    """右侧模块左边的排针：线从左边出去。"""
    body_h = (n - 1) * pitch + 16
    rect(x, y0 - 8, 14, body_h, "#1f2937", "#0f172a", 1.0, rx=4)
    ys = []
    for i in range(n):
        py = y0 + i * pitch
        ys.append(py)
        line(x - 6, py, x, py, "#94a3b8", 2.2)
        circle(x - 6, py, 3.1, "#fbbf24")
        text(x + 7, py + 3, str(i + 1), 8, "#fbbf24", "700", "middle")
        if show_labels:
            text(x + 22, py + 3.8, labels[i], 9.4, sig_color(labels[i]), "600", "start")
    return ys


def cable(ys_a, xa, ys_b, xb, colors, widths=None, jacket=None, label=None,
          label_x=None, label_y=None, pin_numbers=False):
    """直线排线：从 (xa, ys_a[i]) 到 (xb, ys_b[i])。"""
    if jacket:
        jx, jy, jw, jh = jacket
        rect(jx, jy, jw, jh, "#f8fafc", "#cbd5e1", 1.2, rx=10)
    for i, (ya, yb) in enumerate(zip(ys_a, ys_b)):
        w = widths[i] if widths else 2.2
        line(xa, ya, xb, yb, colors[i], w)
    if label:
        text(label_x if label_x is not None else (xa + xb) / 2,
             label_y if label_y is not None else min(ys_a) - 12,
             label, 10.5, SLATE, "700", "middle")


def data_table(x, y, w, title, rows, row_h=17, accent="#1f2937", note=None):
    title_h, header_h = 26, 22
    h = title_h + header_h + len(rows) * row_h
    rect(x, y, w, h, "#ffffff", "#d7dce3", 1.2, rx=8)
    rect(x, y, w, title_h, accent, rx=8)
    rect(x, y + title_h - 9, w, 9, accent)
    text(x + 10, y + 18, title, 12, "#ffffff", "700")
    text(x + 8, y + title_h + 15, "脚", 8.8, MUTED, "700")
    text(x + 40, y + title_h + 15, "信号", 8.8, MUTED, "700")
    text(x + 132, y + title_h + 15, "去向 / 说明", 8.8, MUTED, "700")
    line(x, y + title_h + header_h, x + w, y + title_h + header_h, "#d7dce3", 1.0)
    for i, row in enumerate(rows):
        pin, sig, desc = row[0], row[1], row[2]
        over = row[3] if len(row) > 3 else None
        ry = y + title_h + header_h + i * row_h
        if i % 2 == 1:
            rect(x + 1, ry, w - 2, row_h, "#f8fafc", rx=0)
        text(x + 12, ry + row_h * 0.72, str(pin), 10, INK, "700")
        text(x + 40, ry + row_h * 0.72, fit(sig, 84, 10), 10, sig_color(sig), "700")
        text(x + 132, ry + row_h * 0.72, fit(desc, w - 140, 9.4), 9.4,
             over or "#374151", "600" if over else "400")
        line(x + 1, ry + row_h, x + w - 1, ry + row_h, "#eef1f4", 1.0)
    if note:
        text(x, y + h + 13, fit(note, w, 9.2), 9.2, MUTED)
    return y + h


def u7_table(x, y, w):
    title_h, header_h, row_h = 26, 22, 16.5
    n = 9
    h = title_h + header_h + n * row_h
    rect(x, y, w, h, "#ffffff", "#d7dce3", 1.2, rx=8)
    rect(x, y, w, title_h, "#1f2937", rx=8)
    rect(x, y + title_h - 9, w, 9, "#1f2937")
    text(x + 10, y + 18, "U7 TB6612FNG 16P（板上）", 12, "#ffffff", "700")
    half = w / 2
    for k in range(2):
        hx = x + 6 + k * half
        text(hx, y + title_h + 14, "脚", 8, MUTED, "700")
        text(hx + 22, y + title_h + 14, "信号", 8, MUTED, "700")
        text(hx + 74, y + title_h + 14, "去向", 8, MUTED, "700")
    line(x, y + title_h + header_h, x + w, y + title_h + header_h, "#d7dce3", 1.0)
    left = [(1, "VM", "12V"), (2, "VCC", "3V3"), (3, "GND", "功率地"),
            (4, "LEFT+", "左电机+"), (5, "LEFT−", "左电机−"), (6, "RIGHT+", "右电机+"),
            (7, "RIGHT−", "右电机−"), (8, "GND", "功率地"), (9, "GND", "逻辑地")]
    right = [(10, "PWMB", "PA9"), (11, "BIN2", "PA10"), (12, "BIN1", "PA4"),
             (13, "STBY", "PB15"), (14, "AIN2", "PB14"), (15, "AIN1", "PB13"),
             (16, "PWMA", "PA8")]
    for i in range(n):
        ry = y + title_h + header_h + i * row_h
        if i % 2 == 1:
            rect(x + 1, ry, w - 2, row_h, "#f8fafc", rx=0)
        for k, rows in enumerate((left, right)):
            if i >= len(rows):
                continue
            pin, sig, desc = rows[i]
            hx = x + 10 + k * half
            text(hx, ry + row_h * 0.72, str(pin), 8.8, INK, "700")
            text(hx + 22, ry + row_h * 0.72, sig, 8.8, sig_color(sig), "700")
            text(hx + 74, ry + row_h * 0.72, fit(desc, half - 82, 8.5), 8.5, "#374151")
        line(x + 1, ry + row_h, x + w - 1, ry + row_h, "#eef1f4", 1.0)
    return y + h


# ============================================================
# 画布 + defs
# ============================================================
add(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">')
add('<defs>')
add('<filter id="soft" x="-20%" y="-20%" width="140%" height="140%">'
    '<feDropShadow dx="0" dy="2.5" stdDeviation="4" flood-color="#0f172a" flood-opacity="0.12"/>'
    '</filter>')
add('<marker id="arrow" markerWidth="9" markerHeight="9" refX="7.5" refY="4.5" orient="auto">'
    '<path d="M0,0 L9,4.5 L0,9 z" fill="#64748b"/></marker>')
add('<pattern id="dots" width="24" height="24" patternUnits="userSpaceOnUse">'
    '<circle cx="1.2" cy="1.2" r="1.0" fill="#dbe2ea"/></pattern>')
add('</defs>')
add(f'<rect width="{W}" height="{H}" fill="#ffffff"/>')
add(f'<rect width="{W}" height="{H}" fill="url(#dots)" opacity="0.35"/>')
add(f'<rect x="20" y="20" width="{W-40}" height="{H-40}" fill="none" stroke="#d7dce3" stroke-width="1.2" rx="10"/>')

# ============================================================
# 页眉
# ============================================================
rect(44, 38, 8, 90, GREEN, rx=4)
text(68, 82, "嘻哈队 循迹小车 · 接线总图", 44, INK, "700")
text(68, 116, "nanoCH32V203（CH32V203C8T6）· TB6612FNG · MG513P30 · 感为 8 路灰度 · MPU6050 · SSD1306 · 蓝牙 9600",
     17.5, SLATE)
text(2156, 58, "依据：载板网表 Netlist_Schematic1_2026-11-05.tel / board.h", 13, MUTED, "400", "end")
text(2156, 82, "版本 V1.0 · 2026-11-05 · 仅按本图接线", 13, MUTED, "400", "end")
text(2156, 106, "⚠ PA11 / PA12 = USB 烧录口，禁止接线", 13.5, RED, "700", "end")
line(44, 146, 2156, 146, "#d7dce3", 1.2)

# 图例
legend_y = 172
text(44, legend_y + 4, "线色", 11, MUTED, "700")
legend_items = [
    ("12V", RED, "solid"), ("5V", ORANGE, "solid"), ("3V3", PURPLE, "solid"),
    ("GND", "#111827", "solid"), ("信号", BLUE, "solid"), ("传感器/编码器", GREEN, "solid"),
    ("飞线", AMBER, "dash"),
]
lx = 100
for name, col, style in legend_items:
    dash = "7 4" if style == "dash" else None
    line(lx, legend_y, lx + 30, legend_y, col, 3 if style == "dash" else 3.2, dash)
    text(lx + 37, legend_y + 4, name, 10.5, SLATE, "600")
    lx += 37 + text_w(name, 10.5) + 26

# ============================================================
# 中央载板
# ============================================================
BX, BY, BW, BH = 760, 190, 690, 850
rect(BX, BY, BW, BH, GREEN_L, GREEN, 2.4, rx=22, shadow=True)
# 顶部色带
rect(BX, BY, BW, 54, GREEN, rx=22)
rect(BX, BY + 42, BW, 12, GREEN)
text(BX + 24, BY + 26, "载板 PCB（已布线）", 20, "#ffffff", "700")
text(BX + 24, BY + 45, "nanoCH32V203 + TB6612FNG + MPU6050 + 按键 / LED + 电源", 11, "#d1fae5")

# --- 板上模块：nano 插座 ---
rect(835, 270, 295, 180, "#fff8e8", "#d9a441", 1.3, rx=12)
text(850, 294, "U3 / U4 · nanoCH32V203 插座", 13, "#92400e", "700")
text(850, 312, "CH32V203C8T6 · 96MHz · 64K Flash / 20K RAM", 9.2, "#a16207")
rect(880, 325, 205, 90, "#ffffff", "#b45309", 1.2, rx=6)
text(982, 360, "CH32V203C8T6", 12.5, INK, "700", "middle")
text(982, 380, "RISC-V", 9.5, MUTED, "400", "middle")
text(982, 397, "H4 / H6 = 2 × 20P", 8.5, MUTED, "400", "middle")
# H4/H6 排针条
rect(845, 325, 18, 90, "#374151", rx=3)
rect(1102, 325, 18, 90, "#374151", rx=3)
text(854, 320, "H4", 8.5, SLATE, "700", "middle")
text(1111, 320, "H6", 8.5, SLATE, "700", "middle")
# H6.11 标记
h6_11_y = 325 + 10 * 4.5
circle(1111, h6_11_y, 4, AMBER, "#ffffff", 1.2)
text(1124, h6_11_y - 2, "H6.11", 8.2, "#b45309", "700")
text(1124, h6_11_y + 8, "PA5", 8.2, "#b45309", "700")

# --- 板上模块：TB6612 ---
rect(1165, 270, 195, 180, "#eef4fd", "#4a7fc1", 1.3, rx=12)
text(1180, 294, "U7 TB6612FNG", 13, "#1e40af", "700")
for i, s in enumerate([
    "VM 12V ← U7.1",
    "VCC 3V3 ← U7.2",
    "GND ← U7.3 / 8 / 9",
    "A 路 → 左电机 U7.4 / 5",
    "B 路 → 右电机 U7.6 / 7",
    "PWM 20kHz · STBY 高使能",
]):
    text(1180, 320 + i * 20, s, 9.8, "#1e3a8a")

# --- 板上模块：MPU6050 ---
rect(835, 500, 150, 110, PURPLE_L, "#8b5cf6", 1.2, rx=12)
text(850, 522, "1# MPU6050", 12, "#5b21b6", "700")
for i, s in enumerate(["SCL → PB6", "SDA → PB7", "INT → PC13", "VCC 3V3 / GND"]):
    text(850, 544 + i * 17, s, 9.3, "#5b21b6")

# --- 板上模块：按键 ---
rect(1020, 500, 140, 110, "#f1f5f9", "#64748b", 1.2, rx=12)
text(1035, 522, "SW2–SW5 按键", 12, "#334155", "700")
for i, s in enumerate(["KEY1 PB8", "KEY2 PB9", "KEY3 PB12", "KEY4 PA15"]):
    text(1035, 544 + i * 16, s, 9.2, "#334155")
text(1035, 606, "按下接 GND", 8.8, MUTED)

# --- 板上模块：LED ---
rect(1170, 500, 170, 110, RED_L, "#ef4444", 1.2, rx=12)
text(1185, 522, "LED1 + R1 1k", 12, "#991b1b", "700")
for i, s in enumerate(["PB0 → R1 → LED1 → GND", "高电平亮", "声光提示用"]):
    text(1185, 546 + i * 18, s, 9.0, "#991b1b")
circle(1318, 530, 7, "#ef4444", "#991b1b", 1.5)

# --- 电源链 ---
rect(835, 650, 505, 130, ORANGE_L, "#f97316", 1.2, rx=12)
text(850, 674, "电源（板上已布）", 13, "#9a3412", "700")
chain = [
    (850, 80, "U8", "12V 输入"),
    (948, 70, "F3", "保险丝"),
    (1036, 70, "SW6", "总开关"),
    (1124, 100, "U5 MP1584", "12V → 5V"),
    (1242, 80, "U6 AMS1117", "5V → 3V3"),
]
for i, (cx, cw, t1, t2) in enumerate(chain):
    rect(cx, 688, cw, 40, "#ffffff", "#fb923c", 1.1, rx=6)
    text(cx + cw / 2, 704, t1, 8.4, "#9a3412", "700", "middle")
    text(cx + cw / 2, 719, t2, 7.6, "#c2410c", "400", "middle")
    if i < len(chain) - 1:
        line(cx + cw + 2, 708, chain[i + 1][0] - 4, 708, "#fb923c", 1.8, marker="arrow")
text(850, 752, "5V → 灰度 H3.2 / nano H4.2、H6.19", 9.0, "#9a3412")
text(850, 769, "3V3 → OLED / MPU / 编码器 U1.5、U2.5 / 蓝牙 / TB6612 逻辑", 9.0, "#9a3412")

# --- 飞线提示 ---
rect(835, 810, 505, 120, AMBER_L, AMBER, 1.5, rx=12, dash="7 4")
text(850, 836, "⚠ 唯一需要飞线：GRAY_OUT → PA5", 14.5, "#b45309", "700")
for i, s in enumerate([
    "网表中 GRAY_OUT 只连到 H3.3，没有进 MCU。",
    "从 H3.3 飞 1 根线到 H6.11（PA5），否则灰度无读数。",
    "沿载板边缘走线，远离电机线与电源线；0.3mm 漆包线即可。",
    "焊/插好后先量通断，再上电。",
]):
    text(850, 860 + i * 17, s, 9.6, "#92400e")

# --- 载板底部说明 ---
text(780, 1028, "载板内部已按网表布线；本图只画外部接线 + 1 根飞线。完整 40P 引脚见 User/Hardware/board.h。",
     9.4, MUTED)

# ============================================================
# 飞线标记（不画长路径，避免穿过板上模块；两端用橙色圆点 + 说明框）
# ============================================================
circle(744, 312 + 2 * 16.8, 4.5, AMBER, "#ffffff", 1.4)
circle(1111, h6_11_y, 4.5, AMBER, "#ffffff", 1.4)
badge(690, 424, "飞线 H3.3", fill=AMBER, fg="#ffffff", fs=8.4)
text(1124, h6_11_y - 3, "H6.11", 8.2, AMBER, "700")
text(1124, h6_11_y + 7, "PA5", 8.2, AMBER, "700")

# ============================================================
# 左侧模块
# ============================================================
# 灰度
card(110, 230, 450, 200, "感为 8 路灰度（V2.4 无 MCU）",
     "白底 ~1.0V / 黑线 ~0.01V，直连 ADC 不用分压", GREEN_L, "#6aa982", "#14532d")
# 传感器条
rect(132, 292, 408, 96, "#1f2937", "#111827", 1.2, rx=8)
for i in range(8):
    cx = 168 + i * 47
    circle(cx, 332, 11, "#e5e7eb", "#0f172a", 1.2)
    circle(cx, 332, 5, "#111827")
    text(cx, 354, str(i + 1), 7.5, "#e5e7eb", "600", "middle")
text(132, 410, "模块 8P 丝印：GND +5V OUT EN AD2 AD1 AD0 ERR（ERR 悬空）", 8.8, MUTED)

# OLED
card(110, 490, 450, 150, "0.96″ OLED SSD1306", "128×64 · 软件 I2C · 地址 0x78", BLUE_L, "#93b4e8", "#1e3a8a")
rect(132, 532, 240, 92, "#0f172a", "#334155", 1.2, rx=6)
text(252, 572, "嘻哈队", 18, "#ffffff", "700", "middle")
text(252, 596, "L 0.00   R 0.00", 9, "#cbd5e1", "400", "middle")
circle(160, 610, 8, "none", "#94a3b8", 1.2)
circle(184, 610, 8, "none", "#94a3b8", 1.2)
text(390, 548, "0.96″ 128×64", 9.2, "#1e3a8a")
text(390, 566, "I2C 0x78", 9.2, "#1e3a8a")
text(390, 584, "3V3 供电", 9.2, "#1e3a8a")
text(132, 632, "H1.3 = SCL → PB11，H1.4 = SDA → PB10；插反也能自动识别", 8.8, MUTED)

# 蓝牙
card(110, 700, 450, 150, "蓝牙串口模块（HC-05 / 06）", "USART2 · 9600 8N1 · 命令 SHELL", PURPLE_L, "#c4b5fd", "#5b21b6")
rect(132, 742, 230, 82, "#dbeafe", "#3b82f6", 1.2, rx=8)
text(247, 775, "BT", 20, "#1e40af", "700", "middle")
text(247, 798, "9600 8N1", 9, "#1e40af", "400", "middle")
# 天线
path("M 362 760 L 378 748 L 382 762 L 396 752 L 400 766", "#1e40af", 2.0)
text(390, 742, "2.4G", 8, "#1e40af")
text(390, 790, "TX/RX 交叉", 9, "#5b21b6")
text(132, 842, "模块 TXD → PA3(RX)，模块 RXD → PA2(TX)", 8.8, MUTED)

# 电池
card(110, 900, 450, 130, "12V 电池组", "DC 头 / U8 接线端子 · F3 保险 · SW6 总开关在板上", RED_L, "#fca5a5", "#991b1b")
rect(132, 942, 230, 66, "#fee2e2", "#dc2626", 1.4, rx=8)
text(160, 972, "+", 22, "#991b1b", "700")
text(330, 972, "−", 22, "#991b1b", "700")
text(247, 968, "12V", 16, "#991b1b", "700", "middle")
text(247, 990, "12V 铅酸 / 3S 锂电（11.1V）", 8.2, "#b91c1c", "400", "middle")
text(390, 960, "反接会烧板", 9, "#b91c1c", "700")
text(390, 978, "先量极性", 9, "#b91c1c")
text(132, 1016, "电池 → U8.1(+12V) / U8.2(GND)；开关拨到 ON 前先架空", 8.8, MUTED)

# ============================================================
# 右侧模块
# ============================================================
# 左电机
card(1590, 230, 500, 200, "左轮 MG513P30 + 霍尔编码器", None,
     "#f8fafc", "#94a3b8", "#334155", title_dx=35)
rect(1660, 280, 180, 110, "#e5e7eb", "#64748b", 1.4, rx=14)
text(1750, 330, "MG513", 16, "#334155", "700", "middle")
text(1750, 352, "12V", 10, "#475569", "400", "middle")
rect(1860, 300, 80, 70, "#f1f5f9", "#475569", 1.2, rx=8)
for i in range(5):
    line(1872 + i * 13, 312, 1872 + i * 13, 358, "#94a3b8", 1.0)
text(1900, 386, "编码器", 8.5, "#475569", "600", "middle")
line(1840, 335, 1860, 335, "#475569", 4)
text(1660, 416, "电机线 1 / 6 为大电流；编码器 3 / 4 为 3V3 信号", 8.8, MUTED)

# 右电机
card(1590, 490, 500, 200, "右轮 MG513P30 + 霍尔编码器", None,
     "#f8fafc", "#94a3b8", "#334155", title_dx=35)
rect(1660, 540, 180, 110, "#e5e7eb", "#64748b", 1.4, rx=14)
text(1750, 590, "MG513", 16, "#334155", "700", "middle")
text(1750, 612, "12V", 10, "#475569", "400", "middle")
rect(1860, 560, 80, 70, "#f1f5f9", "#475569", 1.2, rx=8)
for i in range(5):
    line(1872 + i * 13, 572, 1872 + i * 13, 618, "#94a3b8", 1.0)
text(1900, 646, "编码器", 8.5, "#475569", "600", "middle")
line(1840, 595, 1860, 595, "#475569", 4)
text(1660, 676, "⚠ U2.3 = A(PA0)，U2.4 = B(PA1)，不要照左轮顺序", 8.8, "#b45309", "700")

# H8/H9 说明
rect(1590, 740, 500, 120, "#f8fafc", "#cbd5e1", 1.2, rx=12)
text(1608, 764, "H8 / H9 扩展排针", 13, "#334155", "700")
for i, s in enumerate([
    "H8：电机电源 + 3V3/GND 分配（1:12V 2:3V3 3:GND 4:L+ 5:L− 6:R+ 7:R− 8:GND）",
    "H9：TB6612 控制信号测试点（PA8/PA9/PA10/PA4/PB13/PB14/PB15/GND）",
    "比赛时 H8/H9 可以不接；U1/U2 已经包含电机与编码器。",
]):
    text(1608, 786 + i * 18, fit(s, 464, 9.2), 9.2, "#475569")

# 上电检查
rect(1590, 890, 500, 140, AMBER_L, AMBER, 1.4, rx=12)
text(1608, 914, "上电前 5 查", 13.5, "#b45309", "700")
for i, s in enumerate([
    "1. 12V 对 GND 不短路，F3 保险完好",
    "2. 5V / 3V3 实测正常（±5%）",
    "3. H3.3 → H6.11（PA5）飞线已接",
    "4. 架空发车：两轮都向前",
    "5. 推车前进：左右编码器计数为正",
]):
    text(1608, 938 + i * 17, s, 9.4, "#92400e")

# ============================================================
# 连接器 + 排线
# ============================================================
# 灰度 7P
gy_m = module_left_conn(572, 312, 7, 16.8,
                        ["GND", "+5V", "OUT", "EN", "AD2", "AD1", "AD0"], "", show_labels=False)
gy_c = carrier_left_conn(753, 312, 7, 16.8,
                         ["GND", "+5V", "OUT", "EN", "AD2", "AD1", "AD0"], "")
badge(753, 280, "H3", w=34)
cable(gy_m, 592, gy_c, 747,
      ["#111827", ORANGE, GREEN, "#111827", BLUE, "#0ea5e9", "#7c3aed"],
      jacket=(600, 302, 134, 120))
cable_tag(640, 424, "7P")

# OLED 4P
ol_m = module_left_conn(572, 526, 4, 17.5, ["GND", "3V3", "SCL", "SDA"], "", show_labels=False)
ol_c = carrier_left_conn(753, 526, 4, 17.5, ["GND", "3V3", "SCL", "SDA"], "")
badge(753, 494, "H1", w=34)
cable(ol_m, 592, ol_c, 747,
      ["#111827", PURPLE, TEAL, BLUE],
      jacket=(600, 516, 134, 100))
cable_tag(650, 618, "4P")

# 蓝牙 4P
bt_m = module_left_conn(572, 736, 4, 17.5, ["3V3", "GND", "TXD", "RXD"], "", show_labels=False)
bt_c = carrier_left_conn(753, 736, 4, 17.5, ["3V3", "GND", "TXD", "RXD"], "")
badge(753, 704, "H2", w=34)
cable(bt_m, 592, bt_c, 747,
      [PURPLE, "#111827", GREEN, BLUE],
      jacket=(600, 726, 134, 100))
cable_tag(650, 798, "4P")

# 电源 2P
pw_m = module_left_conn(572, 948, 2, 20, ["+12V", "GND"], "", show_labels=False)
pw_c = carrier_left_conn(753, 948, 2, 20, ["+12V", "GND"], "")
badge(753, 916, "U8", w=34)
cable(pw_m, 592, pw_c, 747, [RED, "#111827"], widths=[4.5, 4.5],
      jacket=(600, 938, 134, 48))
cable_tag(650, 978, "2P")

# 左电机+编码器 6P
lm_c = carrier_right_conn(1443, 288, 6, 18.3,
                          ["LEFT+", "GND", "B / PA7", "A / PA6", "3V3", "LEFT−"], "", show_labels=False)
lm_m = module_right_conn(1590, 288, 6, 18.3,
                         ["LEFT+", "GND", "B", "A", "3V3", "LEFT−"], "")
badge(1416, 256, "U1", w=34)
cable(lm_c, 1463, lm_m, 1584,
      [RED, "#111827", GREEN, BLUE, PURPLE, "#111827"], widths=[4.5, 2.2, 2.2, 2.2, 2.2, 4.5],
      jacket=(1486, 278, 88, 112))
cable_tag(1525, 392, "6P")

# 右电机+编码器 6P
rm_c = carrier_right_conn(1443, 538, 6, 18.3,
                          ["RIGHT+", "GND", "A / PA0", "B / PA1", "3V3", "RIGHT−"], "", show_labels=False)
rm_m = module_right_conn(1590, 538, 6, 18.3,
                         ["RIGHT+", "GND", "A", "B", "3V3", "RIGHT−"], "")
badge(1416, 506, "U2", w=34)
cable(rm_c, 1463, rm_m, 1584,
      [RED, "#111827", GREEN, BLUE, PURPLE, "#111827"], widths=[4.5, 2.2, 2.2, 2.2, 2.2, 4.5],
      jacket=(1486, 528, 88, 112))
cable_tag(1525, 642, "6P")

# H8 扩展排针（无外部线）
h8_ys = []
rect(1443, 740 - 8, 14, 7 * 17.5 + 16, "#1f2937", "#0f172a", 1.0, rx=4)
badge(1416, 708, "H8", w=34)
h8_labels = ["12V", "3V3", "GND", "L+", "L−", "R+", "R−", "GND"]
for i in range(8):
    py = 740 + i * 17.5
    h8_ys.append(py)
    line(1457, py, 1463, py, "#94a3b8", 1.8)
    circle(1463, py, 2.8, "#fbbf24")
    text(1450, py + 3, str(i + 1), 7.5, "#fbbf24", "700", "middle")
    text(1436, py + 3.8, h8_labels[i], 8.5, sig_color(h8_labels[i]), "600", "end")

# ============================================================
# 底部表格
# ============================================================
line(44, 1090, 2156, 1090, "#d7dce3", 1.2)
text(44, 1128, "接口针脚定义（模块端 1:N → 载板端）", 24, INK, "700")
text(44, 1152, "插线前用万用表蜂鸣档复核 GND / 5V / 3V3 顺序；模块端针脚以丝印为准。", 11.2, MUTED)

col_x = [44, 398, 752, 1106, 1460, 1814]
TABW = 342

data_table(col_x[0], 1176, TABW, "H3 灰度 7P（载板 → 模块）", [
    (1, "GND", "模块 GND"),
    (2, "+5V", "模块 +5V"),
    (3, "OUT", "飞线 → PA5 / H6.11", AMBER),
    (4, "EN", "接 GND，常使能"),
    (5, "AD2", "PB5"),
    (6, "AD1", "PB4"),
    (7, "AD0", "PB3"),
], row_h=17)

data_table(col_x[1], 1176, TABW, "H1 OLED 4P", [
    (1, "GND", "模块 GND"),
    (2, "3V3", "模块 VCC"),
    (3, "SCL", "PB11"),
    (4, "SDA", "PB10"),
], row_h=17)

data_table(col_x[2], 1176, TABW, "H2 蓝牙 4P", [
    (1, "3V3", "模块 VCC"),
    (2, "GND", "模块 GND"),
    (3, "TXD", "PA3（MCU RX）"),
    (4, "RXD", "PA2（MCU TX）"),
], row_h=17)

data_table(col_x[3], 1176, TABW, "U1 左电机+编码器 6P", [
    (1, "LEFT+", "U7.4 / H8.4"),
    (2, "GND", "编码器 GND"),
    (3, "B", "PA7（TIM3_CH2）"),
    (4, "A", "PA6（TIM3_CH1）"),
    (5, "3V3", "编码器 VCC（非 5V）", PURPLE),
    (6, "LEFT−", "U7.5 / H8.5"),
], row_h=17)

data_table(col_x[4], 1176, TABW, "U2 右电机+编码器 6P", [
    (1, "RIGHT+", "U7.6 / H8.6"),
    (2, "GND", "编码器 GND"),
    (3, "A", "PA0（TIM2_CH1）"),
    (4, "B", "PA1（TIM2_CH2）"),
    (5, "3V3", "编码器 VCC（非 5V）", PURPLE),
    (6, "RIGHT−", "U7.7 / H8.7"),
], row_h=17)

data_table(col_x[5], 1176, TABW, "U8 电源 2P", [
    (1, "+12V", "电池正极（经 F3/SW6）"),
    (2, "GND", "电池负极"),
], row_h=17)

# 第二行
data_table(col_x[0], 1358, TABW, "H8 电机扩展 8P", [
    (1, "12V", "开关后 12V"),
    (2, "3V3", "逻辑 3V3"),
    (3, "GND", "共地"),
    (4, "LEFT+", "左电机 +"),
    (5, "LEFT−", "左电机 −"),
    (6, "RIGHT+", "右电机 +"),
    (7, "RIGHT−", "右电机 −"),
    (8, "GND", "共地"),
], row_h=16.5)

data_table(col_x[1], 1358, TABW, "H9 信号测试 8P", [
    (1, "GND", "共地"),
    (2, "PA9", "PWMB（右）"),
    (3, "PA10", "BIN2"),
    (4, "PA4", "BIN1"),
    (5, "PB15", "STBY"),
    (6, "PB14", "AIN2"),
    (7, "PB13", "AIN1"),
    (8, "PA8", "PWMA（左）"),
], row_h=16.5)

u7_table(col_x[2], 1358, TABW)

# 注意事项（跨 3 列）
nx, ny, nw, nh = col_x[3], 1358, 2156 - col_x[3], 176
rect(nx, ny, nw, nh, AMBER_L, AMBER, 1.4, rx=10)
text(nx + 18, ny + 24, "上电前 5 查 / 安全红线", 13.5, "#b45309", "700")
checks = [
    "☐ 12V 对 GND 不短路，F3 保险完好",
    "☐ 5V / 3V3 实测正常（±5%）",
    "☐ H3.3 → H6.11（PA5）飞线已接",
    "☐ 架空发车：两轮都向前",
    "☐ 推车前进：左右编码器计数为正",
]
for i, s in enumerate(checks):
    text(nx + 20, ny + 50 + i * 22, s, 10.3, "#92400e")
line(nx + 500, ny + 40, nx + 500, ny + nh - 16, "#fcd34d", 1.0)
warns = [
    "• 所有 GND 必须共地；12V 与 5V/3V3 不得混接。",
    "• 编码器供电是 3V3，不是 5V。",
    "• PA11/PA12 是 USB 烧录口，接线会影响下载。",
    "• 灰度 OUT 若 >3.3V，必须分压后再接 PA5。",
    "• 电机线远离编码器线/灰度线，避免干扰。",
]
for i, s in enumerate(warns):
    text(nx + 522, ny + 50 + i * 22, fit(s, nw - 540, 10.3), 10.3, "#92400e")

# ============================================================
# 页脚
# ============================================================
text(44, 1550, "数据源：Netlist_Schematic1_2026-11-05.tel（载板网表）· User/Hardware/board.h（唯一配置源）· 生成日期 2026-11-05",
     8.8, FAINT)
text(2156, 1550, "嘻哈队 · 24 电赛循迹小车", 8.8, FAINT, "600", "end")

add('</svg>')

out = Path(__file__).with_name("循迹小车_接线图.svg")
out.write_text("\n".join(parts), encoding="utf-8")
print(out)

