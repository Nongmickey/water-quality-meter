#!/usr/bin/env python3
"""วาดภาพการต่อโมดูล ADS1115 (ตัวแปลงสัญญาณ 16 บิต) เพิ่มเข้าไปในวงจร TDS -> docs/wiring-ads1115.svg

วิธีใช้:  python3 tools/make_wiring_ads.py
แล้วแปลงเป็น .png ด้วย Playwright (เปิด .svg ใน Chromium แล้ว screenshot ขนาดเท่า viewBox)
"""
from pathlib import Path

OUT = Path(__file__).resolve().parent.parent / "docs" / "wiring-ads1115.svg"
W, H = 1000, 1050
INK, MUTED, TEAL = "#102a32", "#587480", "#0b7480"
RED, BLACK, BLUE, PURPLE, YELLOW, SIG = "#d64545", "#2b2b2b", "#2b6fd6", "#8e44ad", "#d4a017", "#0b8a96"
FADE, CAP, CER, RES = "#b7c3c6", "#1d5fa8", "#c98a1e", "#6b4f1d"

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


A(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" width="{W}" height="{H}" '
  "font-family=\"Tahoma, 'Noto Sans Thai', sans-serif\">")
A(f'<rect width="{W}" height="{H}" fill="#ffffff"/>')
text(30, 40, "ต่อโมดูล ADS1115 เพิ่ม (ตัวแปลงสัญญาณ 16 บิต) ให้วัด TDS ได้ละเอียดตั้งแต่ 0 ppm", 22, bold=True)
text(30, 66, "ต่อเพิ่มจากวงจรเดิม ของเดิมไม่ต้องรื้อ · สายสีจาง = ของเดิมที่ต่ออยู่แล้ว · สายสีเข้ม = สายใหม่ 6 เส้น", 14, MUTED)

# ================= โมดูล ADS1115 (ขาอยู่ขอบซ้าย เรียงตามโมดูลจริง) =================
MX = 760
PINS = ["VDD", "GND", "SCL", "SDA", "ADDR", "ALRT", "A0", "A1", "A2", "A3"]
PY = {p: 110 + i * 32 for i, p in enumerate(PINS)}
A(f'<rect x="{MX}" y="86" width="220" height="{PY["A3"] - 86 + 26}" rx="10" fill="#4a2a7a"/>')
for p, y in PY.items():
    pin(MX, y)
    nc = p in ("ALRT", "A1", "A2", "A3")
    text(MX + 18, y + 5, p, 15, "#b9a6d6" if nc else "#ffffff", bold=not nc)
    if nc:
        text(MX + 70, y + 5, "ไม่ต่อ", 12.5, "#b9a6d6")
text(MX + 160, 128, "ADS1115", 19, "#ffffff", "middle", True)
text(MX + 160, 148, "16 บิต", 12.5, "#e3d7f5", "middle")
text(MX + 160, 164, "(GY-ADS1115)", 12, "#e3d7f5", "middle")
A(f'<rect x="{MX + 126}" y="196" width="68" height="68" rx="4" fill="#1b1b1b"/>')

# ================= เบรดบอร์ด (ส่วนซ้าย ราง + − และแถว 1–14) =================
BX0, BX1, BY0, BY1 = 270, 700, 226, 690
LP, LM = 300, 330                      # ราง + (3V3) และราง − (GND) ซ้าย
COL = {"a": 410, "b": 436, "c": 462, "d": 488, "e": 514, "f": 576, "g": 602, "h": 628, "i": 654, "j": 680}


def Y(r):
    return 250 + (r - 1) * 32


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
A(f'<rect x="{COL["a"]-12}" y="{Y(6)-13}" width="{COL["e"]-COL["a"]+24}" height="26" rx="6" fill="none" stroke="{YELLOW}" stroke-width="3"/>')

# ================= บอร์ดขยาย ESP32 =================
EP = {"D19": PY["SCL"], "D18": PY["SDA"], "3V3": Y(3), "G": Y(4) + 16, "D34": Y(6) + 16}
labels = {"D19": "S ของ D19", "D18": "S ของ D18", "3V3": "3V3", "G": "G", "D34": "S ของ D34"}
A(f'<rect x="30" y="86" width="190" height="{BY1 - 86}" rx="12" fill="#1d2f3a"/>')
text(125, BY1 - 20, "บอร์ดขยาย ESP32", 15, "#ffffff", "middle", True)
for k, y in EP.items():
    pin(220, y)
    new_ = k in ("D19", "D18")
    text(206, y + 5, labels[k], 14, "#ffffff" if new_ else "#9fb0b6", "end", new_)

# ---- ของเดิม (สีจาง) ----
line([(227, EP["3V3"]), (LP, EP["3V3"])], FADE, 3)                              # 3V3 -> ราง + แถว 3
line([(227, EP["G"]), (LM, EP["G"]), (LM, Y(4))], FADE, 3)                     # G -> ราง − แถว 4
line([(227, EP["D34"]), (COL["c"], EP["D34"]), (COL["c"], Y(6))], FADE, 3)    # c6 -> D34
dot(COL["c"], Y(6), FADE, 5)
line([(COL["a"], Y(6)), (LM, Y(6))], FADE, 2.5)                                 # 104: a6 -> ราง − แถว 6
line([(COL["b"], Y(6)), (LM, Y(5))], FADE, 2.5)                                  # 10µF: b6 -> ราง − แถว 5
A(f'<text x="372" y="{Y(6)+4}" font-size="10" fill="{MUTED}" text-anchor="middle" stroke="#f7f7f2" stroke-width="4" paint-order="stroke">6</text>')
text(COL["a"] - 14, Y(9) + 20, "แถว 6 (a–e) = จุดสัญญาณ TDS หลัง 4.7kΩ", 13, "#8a6a00", "start", True, True)
text(COL["a"] - 14, Y(10) + 20, "ของเดิมในแถว 6 ไม่ต้องถอด: c6 → D34 ·", 12, MUTED, "start", halo=True)
text(COL["a"] - 14, Y(11) + 20, "a6 = 104 ลงราง − · b6 = 10µF ลงราง − · 4.7k คร่อม e6–f6", 12, MUTED, "start", halo=True)
text(COL["a"] - 14, Y(12) + 20, "สายใหม่ A0 เสียบรูว่าง d6 (หรือรูว่างไหนก็ได้ในแถว 6 a–e)", 12, SIG, "start", True, True)
A(f'<rect x="{COL["e"]+8}" y="{Y(6)-7}" width="46" height="14" rx="4" fill="#f3e3c3" stroke="{RES}" stroke-width="1.5"/>')
line([(COL["e"], Y(6)), (COL["e"] + 8, Y(6))], RES, 2)
line([(COL["e"] + 54, Y(6)), (COL["f"], Y(6))], RES, 2)
text(COL["e"] + 31, Y(6) - 14, "4.7kΩ", 11.5, RES, "middle", True, True)
line([(COL["j"], Y(6)), (COL["j"], Y(6) + 16), (BX1 + 40, Y(6) + 16)], FADE, 3)
text(BX1 + 10, Y(6) + 40, "สาย A จาก", 12, MUTED)
text(BX1 + 10, Y(6) + 56, "บอร์ด TDS (j6)", 12, MUTED)

# ---- สายใหม่ (สีเข้ม) ----
line([(MX - 7, PY["SCL"]), (227, PY["SCL"])], PURPLE)                           # SCL -> D19 (ตรง)
line([(MX - 7, PY["SDA"]), (227, PY["SDA"])], BLUE)                             # SDA -> D18 (ตรง)
line([(MX - 7, PY["VDD"]), (LP, PY["VDD"]), (LP, Y(1))], RED)                   # VDD -> ราง + แถว 1
dot(LP, Y(1), RED)
line([(MX - 7, PY["GND"]), (LM, PY["GND"]), (LM, Y(1))], BLACK)                 # GND -> ราง − แถว 1
dot(LM, Y(1), BLACK)
line([(MX - 7, PY["ADDR"]), (346, PY["ADDR"]), (346, Y(2)), (LM, Y(2))], BLACK)   # ADDR -> ราง − แถว 2
dot(LM, Y(2), BLACK)
line([(MX - 7, PY["A0"]), (COL["d"] + 13, PY["A0"]), (COL["d"] + 13, Y(6)), (COL["d"], Y(6))], SIG, 4.5)  # A0 -> d6
dot(COL["d"], Y(6), SIG, 7)

for lab, x, y, c in [
    ("VDD → ราง + (3V3)  ห้าม 5V", 560, PY["VDD"] - 8, RED),
    ("GND → ราง − (GND)", 560, PY["GND"] - 8, BLACK),
    ("SCL → S ของ D19", 560, PY["SCL"] - 8, PURPLE),
    ("SDA → S ของ D18", 560, PY["SDA"] - 8, BLUE),
    ("ADDR → ราง −", 640, PY["ADDR"] - 8, BLACK),
    ("A0 → d6", 640, PY["A0"] - 8, SIG),
]:
    text(x, y, lab, 13, c, "middle", True, True)

# ================= แบบบัดกรี + ข้อควรรู้ =================
y0 = 772
A(f'<rect x="30" y="{y0 - 26}" width="940" height="120" rx="10" fill="#eef4f5" stroke="{TEAL}" stroke-width="1.5"/>')
text(48, y0, "ตารางต่อสาย ADS1115 (สายใหม่ 6 เส้น ใช้สายจัมเปอร์ เมีย–ผู้)", 15, TEAL, bold=True)
rows = [
    ("VDD → ราง + ซ้าย (3V3) รูไหนก็ได้", "GND → ราง − ซ้าย (GND) รูไหนก็ได้", "ADDR → ราง − ซ้าย (GND)"),
    ("SDA → S ของ D18", "SCL → S ของ D19", "A0 → รู d6 (แถวเดียวกับสายที่ไป D34)"),
    ("ALRT, A1, A2, A3 → ไม่ต่อ", "บัดกรี (ไม่ใช้เบรดบอร์ด): A0 → จุด TDS-2", ""),
]
for i, r in enumerate(rows):
    for j, t in enumerate(r):
        text(48 + j * 305, y0 + 28 + i * 26, t, 13.5, INK, bold=(i < 2))

notes = [
    ("VDD ต้องเป็น 3V3 เท่านั้น: โมดูลมีตัวต้านทานดึงขา SDA/SCL ขึ้นไปที่ VDD ถ้าใช้ 5V ขา D18/D19 ของ ESP32 อาจเสีย", True),
    ("ADDR ต้องต่อ GND (ห้ามปล่อยลอย) ที่อยู่จะเป็น 0x48 ตามที่โปรแกรมตั้งไว้ · ใช้ I2C ชุดที่ 2 (D18/D19) แยกจากจอ LCD (D21/D22 ไฟ 5V)", False),
    ("A0 ต่อจุดเดียวกับ D34 (หลังตัวต้านทาน 4.7k) ไม่ต้องถอดสาย D34 · ไม่ต้องลงไลบรารีเพิ่ม", False),
    ("เช็กว่าต่อถูก: เปิดเครื่องแล้วจอต้องขึ้น \"ADS1115: 0-1100 ppm\" ถ้าขึ้น \"ESP32 ADC: 35+ ppm\" = หาโมดูลไม่เจอ ให้เช็กสาย 4 เส้นบน", False),
    ("โมดูลหลุดระหว่างใช้งาน จอจะขึ้น \"Check ADS1115 wires\" · ถอดโมดูลออก โปรแกรมกลับไปใช้ D34 เองหลังเปิดเครื่องใหม่", False),
]
y = y0 + 132
for n, b in notes:
    text(30, y, ("• " + n).replace('"', "&quot;"), 13.5, RED if b else INK, bold=b)
    y += 26
A("</svg>")

OUT.write_text("\n".join(out), encoding="utf-8")
print("สร้าง", OUT)
