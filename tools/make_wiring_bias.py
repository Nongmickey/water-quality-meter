#!/usr/bin/env python3
"""วาดภาพการต่อตัวต้านทานยกระดับ 100k (ใช้แทน ADS1115) ให้ ESP32 วัด TDS ได้ตั้งแต่ 0 ppm -> docs/wiring-tds-bias.svg

วิธีใช้:  python3 tools/make_wiring_bias.py
แล้วแปลงเป็น .png ด้วย Playwright (เปิด .svg ใน Chromium แล้ว screenshot ขนาดเท่า viewBox)
"""
import math
from pathlib import Path

OUT = Path(__file__).resolve().parent.parent / "docs" / "wiring-tds-bias.svg"
W, H = 1080, 905
INK, MUTED, TEAL = "#102a32", "#587480", "#0b7480"
RED, BLACK, BLUE, YELLOW, SIG = "#d64545", "#2b2b2b", "#2b6fd6", "#8e6a00", "#0b8a96"
FADE, CAP, CER, RES = "#b7c3c6", "#1d5fa8", "#c98a1e", "#6b4f1d"
NEW = "#c0392b"

out = []
A = out.append


def line(pts, color, w=4, dash=False):
    d = ' stroke-dasharray="8 6"' if dash else ""
    p = " ".join(f"{x},{y}" for x, y in pts)
    A(f'<polyline points="{p}" fill="none" stroke="#ffffff" stroke-width="{w + 4}" stroke-linejoin="round"/>')
    A(f'<polyline points="{p}" fill="none" stroke="{color}" stroke-width="{w}" stroke-linejoin="round"{d}/>')


def dot(x, y, c=INK, r=6):
    A(f'<circle cx="{x}" cy="{y}" r="{r}" fill="{c}" stroke="#ffffff" stroke-width="1.5"/>')


def text(x, y, t, size=14, fill=INK, anchor="start", bold=False, halo=False):
    b = ' font-weight="bold"' if bold else ""
    if halo:
        b += ' stroke="#ffffff" stroke-width="5" paint-order="stroke" stroke-linejoin="round"'
    A(f'<text x="{x}" y="{y}" font-size="{size}" fill="{fill}" text-anchor="{anchor}"{b}>{t}</text>')


def pin(x, y):
    A(f'<rect x="{x-7}" y="{y-7}" width="14" height="14" fill="#d9c27a" stroke="#8a7330"/>')


def hole(x, y, c="#55656a"):
    A(f'<rect x="{x-5}" y="{y-5}" width="10" height="10" fill="{c}"/>')


def resistor(x1, y1, x2, y2, bands, body_len=58, leg="#8f9a9c"):
    """ตัวต้านทานจริง (ขาโลหะ + ตัวสีครีม + แถบสี) วางเฉียงจาก (x1,y1) ถึง (x2,y2)"""
    cx, cy = (x1 + x2) / 2, (y1 + y2) / 2
    ang = math.degrees(math.atan2(y2 - y1, x2 - x1))
    line([(x1, y1), (x2, y2)], leg, 3)
    A(f'<g transform="rotate({ang:.2f} {cx:.1f} {cy:.1f})">')
    A(f'<rect x="{cx - body_len/2:.1f}" y="{cy - 9:.1f}" width="{body_len}" height="18" rx="8" '
      f'fill="#f1dcb0" stroke="{RES}" stroke-width="1.8"/>')
    for i, c in enumerate(bands):
        bx = cx - body_len / 2 + 11 + i * 9 + (6 if i == len(bands) - 1 else 0)
        A(f'<rect x="{bx:.1f}" y="{cy - 9:.1f}" width="5" height="18" fill="{c}"/>')
    A("</g>")


A(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" width="{W}" height="{H}" '
  "font-family=\"Tahoma, 'Noto Sans Thai', sans-serif\">")
A(f'<rect width="{W}" height="{H}" fill="#ffffff"/>')
text(30, 40, "ต่อตัวต้านทาน 100k เพิ่ม 1 ตัว ให้ ESP32 วัด TDS ได้ตั้งแต่ 0 ppm (ไม่ต้องใช้ ADS1115)", 22, bold=True)
text(30, 66, "ต่อเพิ่มจากวงจรเดิม ของเดิมไม่ต้องรื้อ · สีจาง = ของเดิมที่ต่ออยู่แล้ว · สีเข้ม = ของใหม่ 1 ชิ้น", 14, MUTED)

# ================= เบรดบอร์ด (ส่วนซ้าย ราง + − และแถว 1–14) =================
BX0, BX1, BY0 = 270, 700, 96
LP, LM = 300, 330                      # ราง + (3V3) และราง − (GND) ซ้าย
COL = {"a": 410, "b": 436, "c": 462, "d": 488, "e": 514, "f": 576, "g": 602, "h": 628, "i": 654, "j": 680}


def Y(r):
    return BY0 + 24 + (r - 1) * 32


BY1 = Y(14) + 24
A(f'<rect x="{BX0}" y="{BY0}" width="{BX1-BX0}" height="{BY1-BY0}" rx="10" fill="#f7f7f2" stroke="#cfcfc4" stroke-width="2"/>')
A(f'<rect x="537" y="{BY0+4}" width="18" height="{BY1-BY0-8}" fill="#e6e6dd"/>')
A(f'<line x1="{LP-14}" y1="{BY0+8}" x2="{LP-14}" y2="{BY1-8}" stroke="#e0476b" stroke-width="2.5"/>')
A(f'<line x1="{LM+14}" y1="{BY0+8}" x2="{LM+14}" y2="{BY1-8}" stroke="#3aa0e0" stroke-width="2.5"/>')
text(LP, BY1 + 22, "+", 17, RED, "middle", True)
text(LM, BY1 + 22, "−", 17, BLUE, "middle", True)
text(LP - 6, BY1 + 42, "3V3", 12, RED, "end", True)
text(LM + 6, BY1 + 42, "GND", 12, BLUE, "start", True)
for c, x in COL.items():
    text(x, BY1 + 22, c, 13, MUTED, "middle", True)
for r in range(1, 15):
    hole(LP, Y(r)); hole(LM, Y(r))
    text(372, Y(r) + 4, str(r), 10, MUTED, "middle")
    for c, x in COL.items():
        hole(x, Y(r), "#55656a" if r == 6 else "#a9b3b6")
# กรอบเหลืองแถว 6 a–e = จุดต่อ TDS (หลัง 4.7k)
A(f'<rect x="{COL["a"]-12}" y="{Y(6)-13}" width="{COL["e"]-COL["a"]+24}" height="26" rx="6" fill="none" stroke="#d4a017" stroke-width="3"/>')

# ================= บอร์ดขยาย ESP32 =================
EP = {"3V3": Y(3), "G": Y(4) + 16, "D34": Y(6) + 16}
labels = {"3V3": "3V3", "G": "G", "D34": "S ของ D34"}
A(f'<rect x="30" y="{BY0}" width="190" height="{BY1 - BY0}" rx="12" fill="#1d2f3a"/>')
text(125, BY1 - 20, "บอร์ดขยาย ESP32", 15, "#ffffff", "middle", True)
for k, y in EP.items():
    pin(220, y)
    text(206, y + 5, labels[k], 14, "#9fb0b6", "end")

# ---- ของเดิม (สีจาง) ----
line([(227, EP["3V3"]), (LP, EP["3V3"])], FADE, 3)                              # 3V3 -> ราง + แถว 3
line([(227, EP["G"]), (LM, EP["G"]), (LM, Y(4))], FADE, 3)                     # G -> ราง − แถว 4
line([(227, EP["D34"]), (COL["c"], EP["D34"]), (COL["c"], Y(6))], FADE, 3)    # c6 -> D34
dot(COL["c"], Y(6), FADE, 5)
line([(COL["a"], Y(6)), (LM, Y(6))], FADE, 2.5)                                 # 104: a6 -> ราง − แถว 6
line([(COL["b"], Y(6)), (LM, Y(5))], FADE, 2.5)                                  # 10µF: b6 -> ราง − แถว 5
A(f'<text x="372" y="{Y(6)+4}" font-size="10" fill="{MUTED}" text-anchor="middle" stroke="#f7f7f2" stroke-width="4" paint-order="stroke">6</text>')
A(f'<rect x="{COL["e"]+8}" y="{Y(6)-7}" width="46" height="14" rx="4" fill="#f3e3c3" stroke="{RES}" stroke-width="1.5"/>')
line([(COL["e"], Y(6)), (COL["e"] + 8, Y(6))], RES, 2)
line([(COL["e"] + 54, Y(6)), (COL["f"], Y(6))], RES, 2)
text(COL["e"] + 31, Y(6) - 14, "4.7kΩ", 11.5, RES, "middle", True, True)
line([(COL["j"], Y(6)), (COL["j"], Y(6) + 16), (BX1 + 40, Y(6) + 16)], FADE, 3)
text(BX1 + 10, Y(6) + 40, "สาย A จาก", 12, MUTED)
text(BX1 + 10, Y(6) + 56, "บอร์ด TDS (j6)", 12, MUTED)

# ---- ของใหม่: ตัวต้านทาน 100k จากราง + (3V3) แถว 9 ไปรู d6 ----
BROWN, BLK, YEL, GOLD = "#7b4a1e", "#1b1b1b", "#f2c200", "#c8a24a"
resistor(LP, Y(9), COL["d"], Y(6), [BROWN, BLK, YEL, GOLD], body_len=64)
dot(LP, Y(9), NEW, 7)
dot(COL["d"], Y(6), NEW, 7)
text(COL["d"] + 4, Y(8) + 6, "100kΩ ตัวใหม่", 15, NEW, "start", True, True)
text(COL["d"] + 4, Y(8) + 24, "น้ำตาล-ดำ-เหลือง-ทอง", 12.5, NEW, "start", True, True)
text(LP - 24, Y(9) + 5, "ขา 1", 12, NEW, "end", True, True)
text(COL["d"], Y(6) - 19, "ขา 2 → d6", 12, NEW, "middle", True, True)

text(COL["a"] - 14, Y(11) + 6, "แถว 6 (a–e) = จุดสัญญาณ TDS หลัง 4.7kΩ", 13, YELLOW, "start", True, True)
text(COL["a"] - 14, Y(12) + 2, "ของเดิมไม่ต้องถอด: a6 = 104 · b6 = 10µF · c6 → D34", 12, MUTED, "start", halo=True)
text(COL["a"] - 14, Y(13) - 2, "ขา 1 → ราง + ซ้าย (3V3) แถวไหนก็ได้ · ขา 2 → d6", 12, NEW, "start", True, True)
text(COL["a"] - 14, Y(14) - 6, "ดัดขาให้ลอย ไม่แตะขาของ a6 / b6", 12, NEW, "start", True, True)

# ================= วงจรจริง (ขวา) =================
SX = 816
A(f'<rect x="{SX - 14}" y="{BY0}" width="{W - SX - 16}" height="{250}" rx="10" fill="#fbfbf8" stroke="#d6d6cc" stroke-width="1.5"/>')
text(SX, BY0 + 24, "วงจรจริง", 15, INK, bold=True)
NX, NY = 962, BY0 + 168          # จุด D34
# 3V3 -> 100k -> จุด
text(NX, BY0 + 50, "3V3", 13, RED, "middle", True)
line([(NX, BY0 + 56), (NX, BY0 + 70)], RED, 2.5)
A(f'<rect x="{NX - 9}" y="{BY0 + 70}" width="18" height="50" fill="#fff" stroke="{NEW}" stroke-width="2.5"/>')
text(NX + 16, BY0 + 100, "100k", 13, NEW, "start", True)
line([(NX, BY0 + 120), (NX, NY)], INK, 2.5)
# A -> 4.7k -> จุด
text(SX, NY + 5, "A", 13, INK, bold=True)
line([(SX + 14, NY), (SX + 34, NY)], INK, 2.5)
A(f'<rect x="{SX + 34}" y="{NY - 8}" width="50" height="16" fill="#fff" stroke="{RES}" stroke-width="2"/>')
text(SX + 59, NY - 14, "4.7k", 12, RES, "middle", True)
line([(SX + 84, NY), (NX, NY)], INK, 2.5)
dot(NX, NY, INK, 5)
line([(NX, NY), (W - 40, NY)], INK, 2.5)
text(W - 38, NY - 8, "D34", 12.5, INK, "end", True)
# 10µF + 104 ลง GND
for cx, lab in [(NX - 52, "10µF"), (NX + 2, "104")]:
    line([(cx + 20, NY), (cx + 20, NY + 22)], INK, 2)
    A(f'<line x1="{cx + 8}" y1="{NY + 22}" x2="{cx + 32}" y2="{NY + 22}" stroke="{INK}" stroke-width="3"/>')
    A(f'<line x1="{cx + 8}" y1="{NY + 30}" x2="{cx + 32}" y2="{NY + 30}" stroke="{INK}" stroke-width="3"/>')
    line([(cx + 20, NY + 30), (cx + 20, NY + 48)], INK, 2)
    text(cx + 20, NY + 64, lab, 11.5, MUTED, "middle")
A(f'<line x1="{NX - 40}" y1="{NY + 48}" x2="{NX + 30}" y2="{NY + 48}" stroke="{INK}" stroke-width="2.5"/>')
text(NX + 36, NY + 52, "GND", 11.5, MUTED)

# ทำไมได้ผล
yb = BY0 + 266
A(f'<rect x="{SX - 14}" y="{yb}" width="{W - SX - 16}" height="{BY1 - yb}" rx="10" fill="#fff6f4" stroke="{NEW}" stroke-width="1.5"/>')
why = [
    ("ทำไมได้ผล", True),
    ("ADC ของ ESP32 อ่าน 0–0.075 V", False),
    ("ไม่ได้ (ขึ้น 0 ตลอด) = น้ำ 0–35 ppm", False),
    ("100k ยกแรงดันขึ้นประมาณ 0.15 V", False),
    ("ให้พ้นช่วงนั้นเสมอ แม้น้ำ 0 ppm", False),
    ("โปรแกรมลบส่วนที่ยกออกให้เอง", False),
    ("กระแสแค่ 0.03 mA บอร์ด TDS รับได้", False),
]
for i, (t, b) in enumerate(why):
    text(SX, yb + 24 + i * 21, t, 13 if b else 12.5, NEW if b else INK, bold=b)

# ================= ขั้นตอน + ข้อควรรู้ =================
y0 = BY1 + 82
A(f'<rect x="30" y="{y0 - 26}" width="{W - 60}" height="150" rx="10" fill="#eef4f5" stroke="{TEAL}" stroke-width="1.5"/>')
text(48, y0, "ทำ 4 ขั้น (ครั้งเดียว)", 15, TEAL, bold=True)
steps = [
    "1. ปิดไฟ เสียบตัวต้านทาน 100k: ขา 1 → ราง + ซ้าย (3V3) · ขา 2 → รู d6 (แถวเดียวกับสายที่ไป D34)",
    "2. ใน config.h แก้ TDS_BIAS_OHM = 100000 แล้วกด Upload → จอตอนเปิดเครื่องต้องขึ้น \"TDS ESP32+bias 0ppm+\"",
    "3. เช็ดหัววัด TDS ให้แห้ง ถือไว้ในอากาศ → เมนู TDS zero (in air) → จอขึ้น \"Zero set!\"",
    "4. เมนู TDS calibrate น้ำยา 92 → 182 → 359 → 707 แล้ว TDS check 137 / 271 / 534 ต้องได้ PASS ทุกค่า",
]
for i, t in enumerate(steps):
    text(48, y0 + 28 + i * 27, t.replace('"', "&quot;"), 13.5, INK, bold=(i == 0))

notes = [
    ("ขา 1 ต้องเข้าราง + ซ้าย (3V3) เท่านั้น ห้ามเข้าราง + ขวา (5V) · ถ้า Zero ขึ้น \"check bias resistor\" = ตัวต้านทานไม่ได้เสียบ หรือเสียบผิดแถว", True),
    ("ใช้ค่าอื่นระหว่าง 68k–150k ได้ แต่ต้องใส่ค่าจริงใน TDS_BIAS_OHM · ค่าคาลิเบรต TDS ชุดเก่า (ก่อนใส่ตัวต้านทาน) ใช้ไม่ได้ ต้องทำขั้น 3–4 ใหม่", False),
    ("pH และอุณหภูมิไม่เกี่ยว ใช้ค่าคาลิเบรตเดิมได้ · ถอดตัวต้านทานออกเมื่อไหร่ ให้แก้กลับเป็น TDS_BIAS_OHM = 0", False),
    ("บัดกรี (ไม่ใช้เบรดบอร์ด): ตัวต้านทาน 100k ระหว่างจุด TDS-2 (จุดเดียวกับ D34) กับ 3V3", False),
]
y = y0 + 152
for n, b in notes:
    text(30, y, ("• " + n).replace('"', "&quot;"), 13.5, RED if b else INK, bold=b)
    y += 26
A("</svg>")

OUT.write_text("\n".join(out), encoding="utf-8")
print("สร้าง", OUT)
