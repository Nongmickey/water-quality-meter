#!/usr/bin/env python3
"""วาดแผนภาพการทำงานของโปรแกรม TDS (firmware/tds_fine_ppm)

  docs/tds-flow.svg     ทางเดินสัญญาณ + ขั้นตอนประมวลผล 1 รอบ
  docs/tds-buttons.svg  การใช้ปุ่มเขียว ปุ่มแดง เมนู คาลิเบรต และตรวจ

วิธีใช้:  python3 tools/make_tds_diagrams.py
แล้วแปลงเป็น .png ด้วย Playwright (เปิด .svg ใน Chromium แล้ว screenshot ขนาดเท่า viewBox)
"""
import math
import random
from html import escape
from pathlib import Path

DOCS = Path(__file__).resolve().parent.parent / "docs"

INK, MUTED, LINE = "#102a32", "#587480", "#b9cdd3"
TEAL, TEAL_BG = "#0b7480", "#e3f1f3"
ORANGE, AMBER_BG = "#e08a1e", "#fff6e0"
GRAY = "#7a8b92"
RED, RED_BG = "#d64545", "#fdecea"
GREEN, GREEN_BG = "#1d8a4a", "#e6f5ec"
FONT = "Tahoma, 'Noto Sans Thai', Loma, sans-serif"
MONO = "'DejaVu Sans Mono', 'Liberation Mono', monospace"


class Svg:
    def __init__(self, w, h):
        self.w, self.h, self.out = w, h, []

    def add(self, s):
        self.out.append(s)

    def rect(self, x, y, w, h, fill="#fff", stroke=LINE, r=10, sw=1.5, dash=False):
        d = ' stroke-dasharray="6 5"' if dash else ""
        self.add(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{r}" fill="{fill}" stroke="{stroke}" stroke-width="{sw}"{d}/>')

    def text(self, x, y, t, size=14, fill=INK, anchor="start", bold=False, family=None, halo=False, rotate=None):
        a = f' font-weight="bold"' if bold else ""
        if family:
            a += f' font-family="{family}"'
        if halo:
            a += ' stroke="#ffffff" stroke-width="6" paint-order="stroke" stroke-linejoin="round"'
        if rotate is not None:
            a += f' transform="rotate({rotate} {x} {y})"'
        self.add(f'<text x="{x}" y="{y}" font-size="{size}" fill="{fill}" text-anchor="{anchor}" xml:space="preserve"{a}>{escape(t)}</text>')

    def lines(self, x, y, items, size=14, lh=21, fill=INK, anchor="start", bold_first=False):
        for i, t in enumerate(items):
            self.text(x, y + i * lh, t, size, fill, anchor, bold=bold_first and i == 0)

    def arrow(self, pts, color=GRAY, w=2.5, dash=False, label=None, at=None, lcolor=None, lanchor="middle"):
        d = " ".join(f"{x},{y}" for x, y in pts)
        da = ' stroke-dasharray="7 6"' if dash else ""
        mid = {TEAL: "aT", ORANGE: "aO", GRAY: "aG", INK: "aI", RED: "aR"}.get(color, "aG")
        self.add(f'<polyline points="{d}" fill="none" stroke="{color}" stroke-width="{w}" stroke-linejoin="round"{da} marker-end="url(#{mid})"/>')
        if label:
            lx, ly = at if at else ((pts[0][0] + pts[-1][0]) / 2, (pts[0][1] + pts[-1][1]) / 2 - 6)
            self.text(lx, ly, label, 13, lcolor or color, lanchor, bold=True, halo=True)

    def lcd(self, x, y, rows):
        """จอ LCD 20x4 จำลอง (กว้าง 190 สูง 86)"""
        self.rect(x - 5, y - 5, 200, 96, fill="#1d2b36", stroke="#1d2b36", r=8)
        self.rect(x, y, 190, 86, fill="#2a55c4", stroke="#1b3a8f", r=4, sw=1)
        for i, r in enumerate(rows):
            self.text(x + 10, y + 21 + i * 18, r[:20], 14, "#ffffff", family=MONO)

    def save(self, name):
        head = (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {self.w} {self.h}" width="{self.w}" height="{self.h}" '
                f'font-family="{FONT}">'
                '<defs>'
                + "".join(f'<marker id="{i}" viewBox="0 0 10 10" refX="8.5" refY="5" markerWidth="7" markerHeight="7" orient="auto-start-reverse">'
                          f'<path d="M0,0 L10,5 L0,10 z" fill="{c}"/></marker>'
                          for i, c in (("aT", TEAL), ("aO", ORANGE), ("aG", GRAY), ("aI", INK), ("aR", RED)))
                + '</defs>'
                f'<rect width="{self.w}" height="{self.h}" fill="#ffffff"/>')
        path = DOCS / name
        path.write_text(head + "\n".join(self.out) + "</svg>\n", encoding="utf-8")
        print("wrote", path)


# ======================================================================
# แผนภาพ 1: การทำงาน 1 รอบ
# ======================================================================
def flow():
    W = 1000
    s = Svg(W, 1850)
    s.text(W / 2, 46, "การทำงานของเครื่องวัด TDS", 28, INK, "middle", bold=True)
    s.text(W / 2, 76, "โปรแกรม tds_fine_ppm · ทำซ้ำทุก 0.2 วินาที (5 ครั้งต่อวินาที)", 15, MUTED, "middle")

    # ---- ส่วนที่ 1 ฮาร์ดแวร์ ----
    s.text(40, 118, "ส่วนที่ 1 · ทางเดินของสัญญาณ (ฮาร์ดแวร์)", 17, TEAL, bold=True)
    hw = [
        ("หัววัด TDS", ["จุ่มในน้ำ", "ขั้วโลหะ 2 ขั้ว"]),
        ("บอร์ด TDS V1.0", ["ปล่อยไฟสลับผ่านน้ำ", "ออกเป็นแรงดัน 0–2.3 V"]),
        ("ตัวกรองสัญญาณ", ["4.7kΩ + 10µF + 104", "ตัดสัญญาณรบกวน"]),
        ("ESP32 ขา D34", ["แปลงแรงดันเป็น", "ตัวเลข (ADC)"]),
    ]
    for i, (t, sub) in enumerate(hw):
        x = 40 + i * 240
        s.rect(x, 134, 200, 100, fill=TEAL_BG if i == 3 else "#ffffff", stroke=TEAL if i == 3 else LINE)
        s.text(x + 100, 164, t, 16, INK, "middle", bold=True)
        s.lines(x + 100, 192, sub, 14, 21, MUTED, "middle")
        if i < 3:
            s.arrow([(x + 204, 184), (x + 236, 184)], INK, 2.5)
    s.rect(40, 254, 200, 60)
    s.text(140, 282, "หัววัดอุณหภูมิ NTC", 16, INK, "middle", bold=True)
    s.text(140, 302, "ความต้านทานเปลี่ยนตามอุณหภูมิ", 12, MUTED, "middle")
    s.rect(760, 254, 200, 60, fill=TEAL_BG, stroke=TEAL)
    s.text(860, 290, "ESP32 ขา D32", 16, INK, "middle", bold=True)
    s.arrow([(244, 284), (756, 284)], INK, 2.5, label="แบ่งแรงดันกับตัวต้านทาน 4.7kΩ", at=(500, 278), lcolor=MUTED)
    s.text(W / 2, 346, "น้ำมีเกลือแร่ละลายมาก → ไฟฟ้าไหลผ่านง่าย → แรงดันที่ขา A สูงขึ้น → ค่า TDS สูง", 15, INK, "middle")

    # ---- ส่วนที่ 2 โปรแกรม ----
    s.text(40, 392, "ส่วนที่ 2 · โปรแกรมใน ESP32 (1 รอบ)", 17, TEAL, bold=True)
    BX, BW, CX = 95, 865, 95 + 865 / 2

    def step(n, y, h, title, fill="#ffffff", stroke=LINE):
        s.rect(BX, y, BW, h, fill=fill, stroke=stroke)
        s.add(f'<circle cx="62" cy="{y + 26}" r="17" fill="{TEAL}"/>')
        s.text(62, y + 32, str(n), 16, "#ffffff", "middle", bold=True)
        s.text(BX + 20, y + 32, title, 17, INK, bold=True)

    def down(y1, y2, label=None):
        s.arrow([(CX, y1 + 2), (CX, y2 - 3)], INK, 2.5, label=label, at=(CX + 10, (y1 + y2) / 2 + 5), lcolor=GREEN, lanchor="start")

    # 1 ช่วงวัด
    y = 408
    step(1, y, 112, "เลือกช่วงวัดของ ADC ให้เองอัตโนมัติ")
    s.text(BX + 20, y + 58, "ใช้ช่วงที่ละเอียดที่สุดที่ค่ายังไม่เกิน · เกินช่วง → ขยับขึ้น · ต่ำกว่า 85% ของช่วงล่าง → ขยับลง", 14, MUTED)
    chips = [("0 dB", "ถึง 900 mV"), ("2.5 dB", "ถึง 1200 mV"), ("6 dB", "ถึง 1700 mV"), ("11 dB", "ถึง 2300 mV")]
    for i, (a, b) in enumerate(chips):
        x = BX + 20 + i * 208
        s.rect(x, y + 72, 196, 28, fill=TEAL_BG, stroke=TEAL_BG, r=14)
        s.text(x + 14, y + 91, a, 14, TEAL, bold=True)
        s.text(x + 66, y + 91, b, 13, INK)
    down(y + 112, y + 142)

    # 2 อ่าน 256 ครั้ง
    y = 550
    step(2, y, 140, "อ่านแรงดัน 256 ครั้ง กระจายตลอด 0.1 วินาที")
    s.lines(BX + 20, y + 62, ["0.1 วินาที = ไฟบ้าน 50 Hz ครบ 5 รอบพอดี", "สัญญาณรบกวนจากไฟบ้านขึ้นลง", "จึงหักล้างกันเองเมื่อเฉลี่ย"], 14, 22, MUTED)
    gx0, gx1, gy = 560, 940, y + 72
    s.add(f'<line x1="{gx0}" y1="{gy}" x2="{gx1}" y2="{gy}" stroke="{TEAL}" stroke-width="1.5" stroke-dasharray="5 4"/>')
    rnd = random.Random(7)
    pts = []
    for i in range(301):
        t = i / 300
        pts.append((gx0 + t * (gx1 - gx0), gy - 26 * math.sin(2 * math.pi * 5 * t) - rnd.uniform(-4, 4)))
    s.add('<polyline points="' + " ".join(f"{x:.1f},{v:.1f}" for x, v in pts) + f'" fill="none" stroke="{GRAY}" stroke-width="1.5"/>')
    for k in range(0, 301, 8):
        x, v = pts[k]
        s.add(f'<circle cx="{x:.1f}" cy="{v:.1f}" r="2.6" fill="{TEAL}"/>')
    s.text(gx0, y + 128, "0", 12, MUTED, "middle")
    s.text(gx1, y + 128, "0.1 วินาที", 12, MUTED, "end")
    s.text((gx0 + gx1) / 2, y + 128, "จุด = ตำแหน่งที่อ่านค่า · เส้นประ = ค่าเฉลี่ย (ค่าจริง)", 12, MUTED, "middle")
    down(y + 140, y + 170)

    # 3 ตัดค่าผิดปกติ
    y = 720
    step(3, y, 150, "ตัดค่าผิดปกติทิ้ง แล้วเฉลี่ยตรงกลาง")
    s.lines(BX + 20, y + 62, ["เรียงค่าจากน้อยไปมาก", "ตัดทิ้ง 25% ล่างสุด + 25% บนสุด (ค่ากระโดด)", "เฉลี่ย 128 ค่าตรงกลาง → ได้แรงดัน (mV)"], 14, 22, MUTED)
    rnd = random.Random(3)
    vals = sorted([50 + rnd.gauss(0, 6) for _ in range(26)] + [12, 18, 24, 88, 96, 104])
    base = y + 136
    for i, v in enumerate(vals):
        x = 560 + i * 12
        c = TEAL if 8 <= i < 24 else "#c5d0d4"
        s.add(f'<rect x="{x}" y="{base - v:.1f}" width="9" height="{v:.1f}" fill="{c}"/>')
    s.text(560 + 4 * 12, y + 22, "ตัดทิ้ง", 13, MUTED, "middle", bold=True)
    s.text(560 + 16 * 12, y + 22, "เฉลี่ยส่วนนี้", 13, TEAL, "middle", bold=True)
    s.text(560 + 28 * 12, y + 22, "ตัดทิ้ง", 13, MUTED, "middle", bold=True)
    down(y + 150, y + 180)

    # 4 อยู่ในช่วงวัดได้?
    y = 900
    cy = y + 46
    s.add(f'<polygon points="{CX},{y} {CX + 160},{cy} {CX},{y + 92} {CX - 160},{cy}" fill="{AMBER_BG}" stroke="{ORANGE}" stroke-width="1.5"/>')
    s.text(CX, cy + 6, "อยู่ในช่วงที่วัดได้?", 16, INK, "middle", bold=True)
    s.rect(BX, y + 6, 200, 80, fill=RED_BG, stroke=RED_BG)
    s.lines(BX + 100, y + 32, ["ต่ำเกินไป", "(อยู่ในอากาศ / น้ำบริสุทธิ์)", "จอขึ้น  <35 ppm"], 13, 21, INK, "middle", bold_first=True)
    s.rect(BX + BW - 200, y + 6, 200, 80, fill=RED_BG, stroke=RED_BG)
    s.lines(BX + BW - 100, y + 32, ["สูงเกิน 2.3 V", "(เกินที่บอร์ดวัดได้)", "จอขึ้น  >1050 ppm"], 13, 21, INK, "middle", bold_first=True)
    s.arrow([(CX - 162, cy), (BX + 204, cy)], RED, 2.5, label="ไม่", at=(CX - 200, cy - 8), lcolor=RED)
    s.arrow([(CX + 162, cy), (BX + BW - 204, cy)], RED, 2.5, label="ไม่", at=(CX + 200, cy - 8), lcolor=RED)
    down(y + 92, y + 122, "ใช่")

    # 5 ชดเชยอุณหภูมิ
    y = 1022
    step(4, y, 104, "ชดเชยอุณหภูมิเป็นค่าที่ 25 °C")
    s.text(BX + 20, y + 64, "V25 = V ÷ (1 + 0.02 × (T − 25))", 16, TEAL, bold=True, family=MONO)
    s.text(BX + 20, y + 90, "T = อุณหภูมิน้ำจาก NTC (ขา D32) · น้ำอุ่นขึ้น 1 °C นำไฟฟ้าเพิ่มประมาณ 2% · ไม่ได้ต่อ NTC = ใช้ 25 °C", 13, MUTED)
    down(y + 104, y + 134)

    # 6 สูตร ppm
    y = 1156
    step(5, y, 104, "แปลงเป็น TDS (ppm) ด้วยสูตรของ DFRobot")
    s.text(BX + 20, y + 64, "TDS = (133.42·V³ − 255.86·V² + 857.39·V) × 0.5 × K", 16, TEAL, bold=True, family=MONO)
    s.text(BX + 20, y + 90, "K = 1 คือค่าดิบ · คาลิเบรตแล้ว K = ค่าน้ำยามาตรฐาน ÷ ค่าที่วัดได้ (เครื่องจำไว้ ไม่หายเมื่อปิดไฟ)", 13, MUTED)
    down(y + 104, y + 134)

    # 7 median
    y = 1290
    step(6, y, 84, "ตัดค่ากระโดด: ใช้ค่ากลางของ 5 รอบล่าสุด")
    s.text(BX + 20, y + 66, "เช่น 150, 151, 190, 150, 149  →  ใช้ 150  (190 ที่กระโดดถูกตัดทิ้ง)", 14, MUTED)
    down(y + 84, y + 114)

    # 8 ทำให้ตัวเลขนิ่ง
    y = 1404
    step(7, y, 128, "ทำให้ตัวเลขนิ่ง แต่ยังตามทันเมื่อเปลี่ยนน้ำ")
    half = (BW - 60) / 2
    s.rect(BX + 20, y + 48, half, 64, fill=TEAL_BG, stroke=TEAL_BG)
    s.lines(BX + 34, y + 73, ["ต่างจากค่าบนจอเกิน 5% ติดกัน 3 รอบ", "→ น้ำเปลี่ยนจริง: กระโดดตามทันที"], 14, 22, INK)
    s.rect(BX + 40 + half, y + 48, half, 64, fill=TEAL_BG, stroke=TEAL_BG)
    s.lines(BX + 54 + half, y + 73, ["ต่างไม่มาก", "→ ค่อยๆ ตามทีละ 15% (ตัวเลขไม่กะพริบ)"], 14, 22, INK)
    down(y + 128, y + 158)

    # 9 เช็กความนิ่ง
    y = 1562
    step(8, y, 84, "เช็กความนิ่ง")
    s.text(BX + 20, y + 66, "ค่า 3 วินาทีล่าสุดต่างกันไม่เกิน 2%", 14, MUTED)
    s.rect(BX + 330, y + 46, 96, 28, fill=GREEN_BG, stroke=GREEN_BG, r=14)
    s.text(BX + 378, y + 65, "Stable", 14, GREEN, "middle", bold=True)
    s.text(BX + 440, y + 65, "ยังไม่ถึง →", 14, MUTED)
    s.rect(BX + 530, y + 46, 120, 28, fill=AMBER_BG, stroke=AMBER_BG, r=14)
    s.text(BX + 590, y + 65, "Settling...", 14, ORANGE, "middle", bold=True)
    down(y + 84, y + 114)

    # 10 แสดงผล
    y = 1676
    step(9, y, 148, "แสดงผล", fill=TEAL_BG, stroke=TEAL)
    s.lcd(BX + 30, y + 50, ["TDS(cal)  T:27.0C", "TDS : 150 ppm", "Stable", "Result: 150 ppm"])
    s.rect(BX + 260, y + 50, 585, 40, fill="#102a32", stroke="#102a32", r=6)
    s.text(BX + 272, y + 75, "TDS: 150 ppm  Stable  T: 27.0C  (A: 400.2 mV, 0dB, K=1.0445)", 13, "#d8f3f6", family=MONO)
    s.lines(BX + 260, y + 114, ["ซ้าย: จอ LCD · ขวา: Serial Monitor (ส่งทุก 1 วินาที)",
                                "กดปุ่มเขียว = รอจนนิ่ง แล้วค้างผลที่แถวล่าง (ดูแผนภาพปุ่ม)"], 13, 20, MUTED)

    # วนซ้ำ
    s.arrow([(BX + BW + 2, 1676 + 20), (984, 1696), (984, 430), (BX + BW + 4, 430)], GRAY, 2.5, dash=True)
    s.text(978, 1060, "วนซ้ำทุก 0.2 วินาที", 14, GRAY, "middle", bold=True, halo=True, rotate=-90)
    s.save("tds-flow.svg")


# ======================================================================
# แผนภาพ 2: ปุ่มเขียว ปุ่มแดง เมนู คาลิเบรต
# ======================================================================
def buttons():
    W = 1100
    s = Svg(W, 1760)
    s.text(W / 2, 46, "การใช้ปุ่มเขียว ปุ่มแดง และขั้นตอนคาลิเบรต", 28, INK, "middle", bold=True)
    s.text(W / 2, 76, "โปรแกรม tds_fine_ppm · ปุ่มเขียว = วัด/เลือก · ปุ่มแดง = หยุด/ยกเลิก/ย้อนกลับ (กดสั้นหรือค้างก็ได้)", 15, MUTED, "middle")
    # คำอธิบายเส้น
    for lx, color, dash, label in ((50, TEAL, False, "กดเขียว 1 ครั้ง"), (290, ORANGE, False, "กดเขียวค้าง (ประมาณ 1.5 วินาที)"),
                                   (620, RED, False, "กดปุ่มแดง"), (850, GRAY, True, "ไปเอง (อัตโนมัติ)")):
        s.arrow([(lx, 104), (lx + 46, 104)], color, 3, dash=dash)
        s.text(lx + 56, 109, label, 14, INK)

    def state(x, y, title, rows, notes, w=330, accent=False):
        h = 150 + 20 * len(notes)
        s.rect(x, y, w, h, fill=TEAL_BG if accent else "#ffffff", stroke=TEAL if accent else LINE, sw=2 if accent else 1.5)
        s.text(x + w / 2, y + 28, title, 17, INK, "middle", bold=True)
        s.lcd(x + (w - 190) / 2, y + 44, rows)
        s.lines(x + w / 2, y + 160, notes, 13, 20, MUTED, "middle")
        return h

    CL, CW = 350, 330            # คอลัมน์กลาง
    CX = CL + CW / 2
    RX, RW = 770, 320            # คอลัมน์ขวา
    BUS = 40                     # เส้นกลับหน้าปกติ
    GX, HX = 165, 555            # กล่องผลคาลิเบรต / ผลตรวจ

    # แถว 1: หน้าปกติ + วัด 1 ครั้ง
    state(CL, 130, "หน้าปกติ", ["TDS(cal)  T:27.0C", "TDS : 150 ppm", "Stable", "GREEN = measure"],
          ["โชว์ค่าตลอดเวลา", "(cal) = คาลิเบรตแล้ว · (raw) = ค่าดิบ"], accent=True)
    state(RX, 130, "วัด 1 ครั้ง", ["TDS(cal)  T:27.0C", "TDS : 150 ppm", "Measuring... 2s", "RED = stop"],
          ["รอจนค่านิ่ง แล้วค้างผลที่แถวล่าง", "เช่น Result: 150 ppm"], w=RW)
    s.arrow([(CL + CW + 2, 200), (RX - 3, 200)], TEAL, 3, label="กด 1 ครั้ง", at=((CL + CW + RX) / 2, 190))
    s.arrow([(RX - 2, 258), (CL + CW + 3, 258)], GRAY, 3, dash=True, label="ได้ผลแล้ว", at=((CL + CW + RX) / 2, 248))
    s.arrow([(RX - 2, 298), (CL + CW + 3, 298)], RED, 3, label="แดง = หยุดวัด", at=((CL + CW + RX) / 2, 288))

    # แถว 2: เมนู + Reset
    s.arrow([(CX, 332), (CX, 397)], ORANGE, 3, label="กดค้าง", at=(CX + 10, 370), lanchor="start")
    state(CL, 400, "เมนู", ["> Calibrate", "  Check (verify)", "  Reset to raw", "  Exit"],
          ["กด 1 ครั้ง = เลื่อน >", "กดค้าง = เลือกข้อที่ชี้"])
    state(RX, 400, "Reset to raw", ["Reset done", "Raw values (K = 1)", "", ""],
          ["ลบค่าคาลิเบรต", "กลับเป็นค่าดิบ"], w=RW)
    s.arrow([(CL + CW + 2, 500), (RX - 3, 500)], ORANGE, 3, label="Reset", at=((CL + CW + RX) / 2, 490))
    s.arrow([(RX + RW / 2, 398), (RX + RW / 2, 366), (CL + CW - 20, 366), (CL + CW - 20, 335)], GRAY, 3, dash=True)
    s.arrow([(CL - 2, 490), (BUS + 2, 490)], ORANGE, 3, label="Exit", at=(190, 482))
    s.arrow([(CL - 2, 530), (BUS + 2, 530)], RED, 3, label="แดง = ออก", at=(190, 522))

    # แถว 3: เลือกน้ำยา + ตาราง
    s.arrow([(CX, 592), (CX, 667)], ORANGE, 3, label="Calibrate หรือ Check", at=(CX + 10, 636), lanchor="start")
    state(CL, 670, "เลือกน้ำยามาตรฐาน", ["> 707 KCl 1413uS", "  500 NaCl 0.5g/L", "  359 KCl 1413 x1/2", "  Back"],
          ["กด 1 ครั้ง = เลื่อน > · กดค้าง = เลือก"])
    s.rect(RX, 680, RW, 160, fill=AMBER_BG, stroke=AMBER_BG)
    s.lines(RX + 18, 710, ["น้ำยาที่ใช้", "707 = น้ำยา 1413 µS/cm", "        (หรือ KCl 0.75 g / น้ำกลั่น 1 L)",
                           "500 = เกลือแกง 0.50 g / น้ำกลั่น 1 L", "359 = น้ำยา 1413 ผสมน้ำกลั่น 1:1",
                           "แนะนำ: คาลิเบรต 707 → ตรวจ 359"], 13, 22, INK, bold_first=True)
    s.arrow([(CL - 2, 770), (CL - 25, 770), (CL - 25, 560), (CL - 3, 560)], ORANGE, 2.5, label="Back", at=(CL - 33, 660), lanchor="end")
    s.arrow([(CL - 2, 800), (CL - 50, 800), (CL - 50, 580), (CL - 3, 580)], RED, 2.5, label="แดง", at=(CL - 58, 700), lanchor="end")

    # แถว 4: จุ่มหัววัด
    s.arrow([(CX, 842), (CX, 937)], ORANGE, 3, label="กดค้างที่น้ำยา", at=(CX + 10, 896), lanchor="start")
    state(CL, 940, "จุ่มหัววัดในน้ำยา", ["CAL 707  T:27.0C", "Now : 679 ppm", "Averaging 3/5s", "RED = cancel"],
          ["รอจนค่านิ่ง แล้วเฉลี่ยต่ออีก 5 วินาที", "ระหว่างนี้วางหัววัดนิ่งๆ"])
    s.arrow([(CL - 2, 1020), (BUS + 2, 1020)], RED, 3, label="แดง = ยกเลิก", at=(190, 1012))
    s.arrow([(CL - 2, 1064), (BUS + 2, 1064)], ORANGE, 3, label="หรือกดเขียวค้าง", at=(190, 1056))

    # แถว 5: ผลคาลิเบรต / ผลตรวจ
    gc, hc = GX + 165, HX + 165
    s.arrow([(CX - 70, 1132), (CX - 70, 1176), (gc, 1176), (gc, 1207)], GRAY, 3, dash=True, label="ถ้าเลือก Calibrate", at=((CX - 70 + gc) / 2, 1168))
    s.arrow([(CX + 70, 1132), (CX + 70, 1176), (hc, 1176), (hc, 1207)], GRAY, 3, dash=True, label="ถ้าเลือก Check", at=((CX + 70 + hc) / 2, 1168))
    state(GX, 1210, "ผลคาลิเบรต", ["Read : 676.9 ppm", "Std  : 707 ppm", "New K: 1.0445", "GREEN=save  RED=no"],
          ["ถ้า K ผิดปกติ (ต่ำกว่า 0.4 หรือเกิน 2.5)", "จะแจ้งเตือนและไม่บันทึก"])
    state(HX, 1210, "ผลตรวจ (Check)", ["Read : 360.4 ppm", "Std  : 359 ppm", "Error: +0.4% PASS", "GREEN/RED = back"],
          ["PASS ผิดไม่เกิน 5% · FAIR ไม่เกิน 10%", "FAIL เกิน 10% → คาลิเบรตใหม่"])
    s.arrow([(GX - 2, 1290), (BUS + 2, 1290)], RED, 3, label="แดง", at=((GX + BUS) / 2, 1282))
    s.arrow([(GX - 2, 1330), (BUS + 2, 1330)], ORANGE, 3, label="กดค้าง", at=((GX + BUS) / 2, 1322))
    s.text((GX + BUS) / 2, 1356, "= ไม่บันทึก", 13, INK, "middle", bold=True, halo=True)

    # แถว 6: บันทึกแล้ว
    s.arrow([(gc, 1402), (gc, 1477)], TEAL, 3, label="กด 1 ครั้ง = บันทึก", at=(gc + 10, 1446), lanchor="start")
    state(GX, 1480, "บันทึกแล้ว", ["Calibrated! Saved", "K = 1.0445", "Next: menu > Check", "with other solution"],
          ["เครื่องจำค่าไว้ ไม่หายเมื่อปิดไฟ", "กลับหน้าปกติเองใน 4 วินาที"])
    s.arrow([(GX - 2, 1580), (BUS + 2, 1580)], GRAY, 3, dash=True)
    s.arrow([(hc, 1402), (hc, 1720), (BUS + 2, 1720)], TEAL, 3, label="กดเขียวหรือแดง = กลับ", at=(hc + 10, 1560), lanchor="start")

    # เส้นกลับหน้าปกติ
    s.add(f'<polyline points="{BUS},1720 {BUS},230 {CL - 4},230" fill="none" stroke="{GRAY}" stroke-width="3" marker-end="url(#aG)"/>')
    s.text(BUS - 10, 880, "กลับหน้าปกติ", 15, GRAY, "middle", bold=True, halo=True, rotate=-90)
    s.save("tds-buttons.svg")


if __name__ == "__main__":
    flow()
    buttons()
