/*
 * เครื่องวัดคุณภาพน้ำ (Smart Water System) — ESP32
 *
 * การทำงาน
 *   1) อ่าน pH, TDS, อุณหภูมิ ทุก 1 วินาที แสดงบนจอ LCD 20x4 (ตัวไหนไม่ได้ต่อ/ไม่ได้จุ่มน้ำ = "-")
 *   2) ปุ่มเขียว กด 1 ครั้ง (หรือกด "เริ่มวัด" บนหน้าเว็บ) = วัดแบบรอค่านิ่ง แล้วส่งผลไปหน้าเว็บ
 *      ปุ่มเขียว กดค้าง 1.5 วินาที = เมนู (ในเมนู: กด 1 ครั้ง = เลื่อน, กดค้าง = เลือก)
 *        pH calibrate       = คาลิเบรต pH ด้วยน้ำยา 6.86 (ทำก่อน) / 4.00 / 9.18
 *        TDS calibrate      = เพิ่มจุดคาลิเบรต TDS ด้วยน้ำยามาตรฐาน (สูงสุด 8 จุด)
 *        TDS check          = ตรวจความแม่น TDS กับน้ำยามาตรฐาน (PASS = ผิดไม่เกิน 2% หรือ 1 ppm)
 *        TDS zero (in air)  = ตั้งศูนย์ TDS ตอนหัววัดแห้งอยู่ในอากาศ (ต้องมี ADS1115 หรือตัวต้านทานยกระดับ 100k)
 *        Cal info           = ดูค่าคาลิเบรตทั้งหมด
 *        pH: use standard   = ลบค่าคาลิเบรต pH กลับไปใช้ค่ามาตรฐาน
 *        TDS: use standard  = ลบค่าคาลิเบรต TDS กลับไปใช้ค่ามาตรฐาน
 *        WiFi info          = ชื่อ WiFi รหัส และที่อยู่หน้าเว็บ
 *      ปุ่มแดง = ยกเลิกการวัด / ยกเลิกคาลิเบรต / ไม่บันทึก / ย้อนกลับ
 *   3) หน้าเว็บ (เปิดจากมือถือ) วิเคราะห์น้ำด้วย AI, ทำกราฟ, บันทึกประวัติ วันเวลา สถานที่
 *
 * ค่ามาตรฐาน (ใช้ได้ทันที ไม่ต้องคาลิเบรต) และค่าคาลิเบรต (แม่นขึ้น)
 *   - pH : ค่ามาตรฐานของโมดูล PH-4502C: ขา Po = 2500 mV ที่ pH 6.86 และ -185.3 mV ต่อ pH ที่ 25 °C
 *          (หัววัด 59.16 mV/pH ตามสมการเนิร์นสต์ × อัตราขยายของโมดูล) ผิดได้ประมาณ ±0.3–0.5 pH
 *          คาลิเบรต 3 จุด: 6.86 = แก้จุดศูนย์, 4.00 = แก้ความชันฝั่งกรด, 9.18 = แก้ความชันฝั่งด่าง
 *          ได้ประมาณ ±0.05 pH · เครื่องใช้ค่า pH จริงของน้ำยาตามอุณหภูมิ (ตาราง NIST) ให้เอง
 *   - TDS: ค่ามาตรฐาน = สูตรของ DFRobot (ตัวคูณ 0.5) ผิดได้ประมาณ ±10%
 *          คาลิเบรตหลายจุดด้วยน้ำยา KCl 1413 µS/cm ที่เจือจาง (92/182/359/707 ppm) + ตั้งศูนย์ในอากาศ
 *          ได้ ±2% (หรือ ±1 ppm ตอนค่าน้อย) ตลอดช่วง 0–1000 ppm
 *   - ทั้งสองค่าชดเชยอุณหภูมิเอง: pH ตามสมการเนิร์นสต์, TDS เป็นค่าที่ 25 °C (2% ต่อ °C)
 *
 * ช่วงวัดและความละเอียด
 *   - pH 0.00–14.00 (ทศนิยม 2 ตำแหน่ง) อ่านแรงดัน 100 ms (ไฟบ้าน 50 Hz ครบ 5 รอบ) แล้วเฉลี่ยแบบตัดหัวท้าย
 *   - TDS ต่อ ADS1115 (ตัวแปลง 16 บิต): ตั้งแต่ 0.0 ppm ถึงประมาณ 1100 ppm (ต่ำกว่า 100 แสดงทศนิยม 1 ตำแหน่ง)
 *         ไม่มี ADS1115: ประมาณ 35–1100 ppm (ADC ของ ESP32 อ่านต่ำกว่าประมาณ 75 mV ไม่ได้ แสดงเป็น "<35")
 *         ไม่มี ADS1115 แต่ใส่ตัวต้านทาน 100k จาก 3V3 เข้าจุด D34 (TDS_BIAS_OHM ใน config.h): ตั้งแต่ 0 ppm
 *
 * ความทนทาน (เปิดทิ้งไว้ได้นาน)
 *   - โปรแกรมค้างเกิน 15 วินาที = เริ่มใหม่เอง (watchdog) ค่าคาลิเบรตและผลตรวจไม่หาย
 *   - ตัวจับเวลาทุกตัวใช้ได้ต่อเนื่องเกิน 49 วัน (millis วนกลับเป็น 0 ไม่มีผล)
 *   - จอหลุด/ต่อใหม่/ไม่เจอตอนเปิดเครื่อง = หาใหม่และวาดใหม่เอง · WiFi หลุด = เปิดใหม่เอง
 *   - คาลิเบรตแล้วค่าไม่นิ่งเกิน 5 นาที = ยกเลิกเอง (ไม่ค้างอยู่หน้าคาลิเบรต)
 *
 * หลักการวัดเมื่อกดปุ่ม
 *   อ่านทุก 0.5 วินาที ถ้า 6 ค่าล่าสุด (3 วินาที) แกว่งไม่เกินเกณฑ์ใน config.h
 *   (pH ±0.05, TDS 1% หรือ 0.3 ppm, อุณหภูมิ 0.3 °C) ถือว่านิ่ง แล้วใช้ค่าเฉลี่ย 6 ค่านั้น
 *   ถ้าเกิน 30 วินาทียังไม่นิ่ง ใช้ค่าเฉลี่ยล่าสุดและติดป้าย "ค่ายังไม่นิ่ง"
 *   เก็บผลตรวจล่าสุด 80 ครั้งไว้ในเครื่อง (ไม่หายเมื่อถอดปลั๊ก) หน้าเว็บดึงไปทำกราฟและประวัติได้
 *
 * แก้ขาและค่าต่างๆ ได้ในแท็บ config.h · ส่วนวัด TDS อยู่ในแท็บ tds_engine.h
 * หน้าเว็บอยู่ในไฟล์ web_page.h (สร้างจากโฟลเดอร์ web/ ด้วย tools/build_web.py)
 * ไลบรารีที่ต้องติดตั้ง: "LiquidCrystal I2C" (by Frank de Brabander) · ADS1115 ไม่ต้องลงไลบรารี
 * ดูวิธีต่อสายใน docs/wiring-breadboard.png, docs/wiring-ads1115.png และ docs/wiring-tds-bias.png
 * Serial Monitor 115200: พิมพ์ help ดูคำสั่ง
 */

#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <LiquidCrystal_I2C.h>
#include <math.h>
#include <algorithm>
#include <esp_system.h>    // สาเหตุที่เครื่องเริ่มใหม่ (ไฟตก / ค้าง)
#include <esp_task_wdt.h>  // ตัวเฝ้าโปรแกรมค้าง (watchdog)
#include "web_page.h"  // หน้าเว็บ (สร้างจากโฟลเดอร์ web/ — ห้ามแก้ตรงๆ)

#include "config.h"      // ขา ค่าวงจร วิธีวัด และ WiFi อยู่ในแท็บ config.h
#include "tds_engine.h"  // วัด TDS แบบละเอียด (ADS1115 / ESP32) + เส้นคาลิเบรตหลายจุด

// ================= ค่ามาตรฐาน pH (ใช้เมื่อยังไม่คาลิเบรต) =================
const float PH_STD_PH    = 6.86;     // โมดูล PH-4502C: ขา Po ประมาณ 2500 mV ที่ pH 6.86
const float PH_STD_MV    = 2500.0;
const float PH_STD_SLOPE = -185.3;   // mV ต่อ pH ที่ขา Po (25 °C) pH สูงขึ้น แรงดันลดลง
const float PH_MID_MAX   = 400;      // น้ำยาจุดกลาง: Po ต้องห่างจากค่ามาตรฐานไม่เกิน 400 mV (~2 pH)
const unsigned long LONG_MS = 1500;  // กดค้างนานเท่านี้ = เปิดเมนู / เลือก
const int WDT_SECONDS = 15;          // loop() ค้างเกินนี้ = เริ่มเครื่องใหม่เอง

// ค่า pH จริงของน้ำยามาตรฐานที่ 0, 5, 10, ... 50 °C (NIST) ค่าที่ 25 °C = ค่าบนฉลาก
const float BUF_400[] = {4.003, 3.999, 3.998, 3.999, 4.002, 4.008, 4.015, 4.024, 4.035, 4.047, 4.060};
const float BUF_686[] = {6.984, 6.951, 6.923, 6.900, 6.881, 6.865, 6.853, 6.844, 6.838, 6.834, 6.833};
const float BUF_918[] = {9.464, 9.395, 9.332, 9.276, 9.225, 9.180, 9.139, 9.102, 9.068, 9.038, 9.011};

// ================= ตัวแปรระบบ =================
LiquidCrystal_I2C *lcd = nullptr;
WebServer server(80);
Preferences prefs;

// ค่าคาลิเบรต pH (ยังไม่คาลิเบรต = ค่ามาตรฐาน)
bool  phCalMid = false, phCalAcid = false, phCalAlk = false;
float phMidMv = PH_STD_MV, phMidT = 25.0;                 // Po ในน้ำยาจุดกลาง + อุณหภูมิน้ำยา
float phSlopeAcid = PH_STD_SLOPE, phSlopeAlk = PH_STD_SLOPE;   // mV ต่อ pH ที่ 25 °C

struct Values {
  float ph = NAN, tds = NAN, temp = NAN;
};
struct Sample {
  float mv;      // ค่าเฉลี่ยแบบตัดหัวท้าย
  float spread;  // ความแกว่ง
};

Values live;                  // ค่าสด อัปเดตทุก 1 วินาที
float rawTdsMv = 0, rawPhMv = 0, rawTempMv = 0;

// ผลตรวจล่าสุด (จากการกดปุ่ม)
struct Reading {
  uint32_t id = 0;       // ลำดับผลตรวจ (ไม่ซ้ำ แม้ปิดเปิดเครื่อง)
  Values v;
  uint32_t epoch = 0;    // เวลาจริง (ได้จากมือถือ) 0 = ยังไม่ทราบ
  uint32_t ms = 0;       // millis() ตอนวัดเสร็จ
  uint8_t flags = 0;     // เหมือน LogEntry.flags
  uint8_t wait = 0;      // วินาทีที่รอค่านิ่ง
  float mv[3] = {0, 0, 0};  // แรงดันดิบเฉลี่ย (mV): ขา Po ของ pH, ขา A ของ TDS, NTC
};
Reading last;
uint32_t bootId = 0;
int64_t epochOffset = 0;      // epoch = millis()/1000 + epochOffset
bool timeSet = false;

// การวัดแบบรอค่านิ่ง
bool measureRequested = false;
bool measuring = false;
unsigned long measureStart = 0, lastSampleAt = 0;
bool sampleNow = false;       // อ่านค่ารอบแรกทันที (ไม่ต้องรอ 0.5 วินาที)
Values win[STABLE_WINDOW];
float winMv[STABLE_WINDOW][3];   // แรงดันดิบของแต่ละค่าใน window
int winCount = 0, winPos = 0;

// บันทึกผลตรวจในเครื่อง (วนทับเมื่อเต็ม)
const uint8_t F_STABLE = 1, F_CAL_PH = 2, F_CAL_TDS = 4, F_RAW = 8;
struct __attribute__((packed)) LogEntry {
  uint32_t seq;      // ลำดับผลตรวจ
  uint32_t epoch;    // เวลาจริง (0 = ไม่ทราบ)
  uint32_t boot;     // รอบที่เปิดเครื่อง
  uint32_t ms;       // millis() ตอนวัด
  int16_t  ph100;    // pH x100 (INT16_MIN = ไม่ได้วัด)
  int16_t  tds10;    // ppm x10 (-1 = ไม่ได้วัด)
  int16_t  temp10;   // °C x10 (INT16_MIN = ไม่ได้วัด)
  uint8_t  flags;    // bit0 ค่านิ่ง, bit1 pH คาลิเบรตแล้ว, bit2 TDS คาลิเบรตแล้ว, bit3 โหมดค่าดิบ
  uint8_t  wait;     // วินาทีที่รอค่านิ่ง
  uint16_t mv[3];    // แรงดันดิบ (mV): pH Po, TDS A, NTC
};
LogEntry logBuf[LOG_SIZE];
uint8_t logHead = 0, logCount = 0;

// ================= หน้าจอ / เมนู =================
enum Mode { M_LIVE, M_MENU, M_PICK_PH, M_PICK_TDS, M_STD, M_PH_DONE, M_TDS_DONE, M_CHECK_DONE,
            M_INFO, M_CONFIRM, M_MESSAGE, M_WIFI };
enum StdKind { SK_PH, SK_TDS_CAL, SK_TDS_CHECK, SK_TDS_ZERO };
enum MenuItem { MI_PH_CAL, MI_TDS_CAL, MI_TDS_CHECK, MI_TDS_ZERO, MI_INFO, MI_PH_STD, MI_TDS_STD, MI_WIFI, MI_EXIT, MENU_COUNT };
// ปุ่ม (ชนิดข้อมูลทุกตัวต้องประกาศก่อนฟังก์ชันแรก ไม่งั้น Arduino IDE คอมไพล์ไม่ผ่าน)
enum BtnEvent { BTN_NONE, BTN_SHORT, BTN_LONG };
struct Button {
  int pin;
  volatile bool *edge;
  bool down, longSent;
  unsigned long downMs, lastEventMs;
};
const char *MENU_ITEMS[MENU_COUNT] = {"pH calibrate", "TDS calibrate", "TDS check", "TDS zero (in air)", "Cal info",
                                      "pH: use standard", "TDS: use standard", "WiFi info", "Exit"};
String phPick[4], tdsPick[SOL_COUNT + 1];   // รายการน้ำยา (สร้างตอนเปิดเครื่อง)

Mode    mode = M_LIVE;
int     menuPos = 0, pickPos = 0, phWhich = 0, eraseWhich = 0;
StdKind stdKind = SK_PH, tdsPickKind = SK_TDS_CAL;
float   stdRef = 0, stdMv = 0, stdT = 25, stdRaw = 0, stdRead = 0, phTrue = 0, phNewSlope = NAN;
float   stdHist[STABLE_WINDOW];
int     stdHistN = 0, stdN = 0;
float   stdSumMv = 0, stdSumT = 0;
bool    stdStable = false, stdNoTemp = false;
String  msg[4];
unsigned long msgUntil = 0;
String  infoLines[8 + MAX_PTS];
int     infoN = 0, infoTop = 0;

String statusLine = "";
unsigned long statusAt = 0, statusMs = 0;   // ข้อความแถวล่าง: เริ่มแสดงเมื่อไร นานเท่าไร (0 = ไม่แสดง)
unsigned long stdStart = 0;                   // เริ่มคาลิเบรตเมื่อไร (ไม่นิ่งเกิน CAL_MAX_MS = ยกเลิก)
uint8_t lcdAddr = 0;
bool wdtOn = false;
const char *resetText = "";
String lcdCache[4];

volatile bool edgeGreen = false, edgeRed = false;   // จำว่ามีการกด (กดเร็วแค่ไหนก็ไม่หลุด)
void IRAM_ATTR onGreen() { edgeGreen = true; }
void IRAM_ATTR onRed()   { edgeRed = true; }

// ================= อ่าน ADC ของ ESP32 =================
// อ่าน n ครั้งกระจายตลอด windowUs แล้วเฉลี่ยแบบตัดค่าสูง/ต่ำสุดด้านละ 25% (ละเอียดกว่าอ่านครั้งเดียวมาก)
Sample readPin(int pin, int n, long windowUs) {
  static int16_t buf[128];
  n = min(n, 128);
  useAtten(pin, ADC_11db);     // ช่วง 0–3.1 V (ส่วน TDS อาจเปลี่ยนช่วงวัดไว้ ต้องตั้งกลับทุกครั้ง)
  unsigned long t0 = micros();
  for (int i = 0; i < n; i++) {
    while (micros() - t0 < (unsigned long)i * (windowUs / n)) { }
    buf[i] = (int16_t)analogReadMilliVolts(pin);
  }
  std::sort(buf, buf + n);
  const int trim = n / 4;
  long sum = 0;
  for (int i = trim; i < n - trim; i++) sum += buf[i];
  Sample s;
  s.mv = sum / (float)(n - 2 * trim);
  s.spread = buf[n - 1 - n / 16] - buf[n / 16];   // ตัดหัวท้ายกันค่ากระโดด
  return s;
}

// ================= เซนเซอร์ =================
float readTemperature() {
  Sample s = readPin(PIN_TEMP, 32, 20000);
  rawTempMv = s.mv;
  if (s.spread > NOISE_SPREAD_MV) return NAN;
  if (s.mv < 50 || s.mv > ADC_MAX_MV) return NAN;  // สายขาด หรือ ช็อต
  float r = NTC_SERIES_OHM * s.mv / (VREF_MV - s.mv);
  float invT = 1.0 / 298.15 + log(r / NTC_NOMINAL_OHM) / NTC_BETA;
  float c = 1.0 / invT - 273.15;
  if (c < -5 || c > 80) return NAN;
  return c;
}

// TDS: อ่านแรงดัน 100 ms (ADS1115 หรือ ESP32) -> หักศูนย์ ชดเชยอุณหภูมิ สูตรมาตรฐาน -> แก้ด้วยเส้นคาลิเบรต
float readTds(float tempC) {
  float mv = readTdsMv();
  rawTdsMv = isnan(mv) ? 0 : mv;
  if (isnan(mv)) return NAN;                    // ADS1115 ไม่ตอบ (สายหลุด)
  if (tdsSpread > NOISE_SPREAD_MV) return NAN;  // สัญญาณแกว่งมาก = ไม่ได้ต่อบอร์ด TDS
  if (tdsBiased() && mv > overMv() + 300) return NAN;   // มีตัวต้านทานยกระดับ แต่บอร์ด TDS หลุด (ถูกดึงขึ้นไป 3.3 V)
  if (tdsLow) return 0;                         // ESP32: ต่ำกว่าที่อ่านได้ (<35 ppm) หรือไม่ได้จุ่มน้ำ
  return tdsPpm(mv, tempC);
}

// ---------- pH ----------
// ค่า pH จริงของน้ำยาที่อุณหภูมินั้น (น้ำยา 4.00 / 6.86 / 9.18) ค่าอื่น = ค่าบนฉลาก
float bufferPh(float nominal, float tempC) {
  const float *tab = nullptr;
  if (fabs(nominal - 4.00) < 0.01) tab = BUF_400;
  else if (fabs(nominal - 6.86) < 0.01) tab = BUF_686;
  else if (fabs(nominal - 9.18) < 0.01) tab = BUF_918;
  if (!tab || isnan(tempC)) return nominal;
  float x = constrain(tempC, 0.0f, 50.0f) / 5.0f;
  int i = min((int)x, 9);
  float v = tab[i] + (tab[i + 1] - tab[i]) * (x - i);
  return v - tab[5] + nominal;
}

// ฝั่งที่ยังไม่คาลิเบรต ใช้ความชันของอีกฝั่ง (ยังไม่คาลิเบรตเลย = ค่ามาตรฐาน)
float phSlopeA() { return phCalAcid ? phSlopeAcid : (phCalAlk ? phSlopeAlk : PH_STD_SLOPE); }
float phSlopeB() { return phCalAlk ? phSlopeAlk : (phCalAcid ? phSlopeAcid : PH_STD_SLOPE); }
float phRefPh()  { return phCalMid ? bufferPh(PH_BUFFER_MID, phMidT) : PH_STD_PH; }
float phRefMv()  { return phCalMid ? phMidMv : PH_STD_MV; }
int   phPoints() { return (phCalMid ? 1 : 0) + (phCalAcid ? 1 : 0) + (phCalAlk ? 1 : 0); }
// ค่าที่ค่ามาตรฐาน (ไม่คาลิเบรต) จะอ่านได้ ใช้บอกว่าค่ามาตรฐานผิดไปเท่าไร
float phStdReading(float mv, float tempC) { return PH_STD_PH + (mv - PH_STD_MV) / (PH_STD_SLOPE * (tempC + 273.15) / 298.15); }

// pH จากแรงดันขา Po: ความชันแปรผันตามอุณหภูมิสัมบูรณ์ (สมการเนิร์นสต์) แยกความชันฝั่งกรด/ด่าง
float phFromModuleMv(float mv, float tempC) {
  float t = isnan(tempC) ? 25.0 : tempC;
  float k = (t + 273.15) / 298.15;
  float ref = phRefPh(), d = mv - phRefMv();
  float ph = ref + d / (phSlopeA() * k);
  if (ph > ref) ph = ref + d / (phSlopeB() * k);
  return constrain(ph, 0.0f, 14.0f);
}

float readPh(float tempC) {
  Sample s = readPin(PIN_PH, 128, 100000);   // 100 ms = ไฟบ้าน 50 Hz ครบ 5 รอบ สัญญาณรบกวนหักล้างกัน
  rawPhMv = s.mv * PH_DIVIDER;               // แรงดันจริงที่ขา Po
  if (s.spread > NOISE_SPREAD_MV) return NAN;
  if (s.mv < PH_MIN_MV || s.mv > ADC_MAX_MV) return NAN;
  return phFromModuleMv(rawPhMv, tempC);
}

Values readAll() {
  Values v;
  v.temp = readTemperature();   // อ่านอุณหภูมิก่อน เอาไปชดเชย TDS และ pH
  v.tds = readTds(v.temp);
  v.ph = readPh(v.temp);
  return v;
}

uint32_t nowEpoch() {
  return timeSet ? (uint32_t)(millis() / 1000 + epochOffset) : 0;
}

uint8_t calFlags() {
  return (phCalMid ? F_CAL_PH : 0) | (nPts > 0 ? F_CAL_TDS : 0) | (RAW_MODE ? F_RAW : 0);
}

// ================= จอ LCD =================
void initLcd(bool quiet) {   // quiet = ไม่ต้องพิมพ์ว่าไม่พบจอ (ตอนหาใหม่ซ้ำๆ)
  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setTimeOut(50);              // สายจอหลวม: รอไม่เกิน 50 ms ไม่ค้าง
  // โมดูล I2C ของจอใช้ที่อยู่ 0x20-0x27 (PCF8574) หรือ 0x38-0x3F (PCF8574A) ไล่หาทุกค่า
  const uint8_t candidates[] = {0x27, 0x3F, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26,
                                0x38, 0x39, 0x3A, 0x3B, 0x3C, 0x3D, 0x3E};
  uint8_t addr = 0;
  for (uint8_t a : candidates) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) { addr = a; break; }
  }
  if (addr == 0) {
    if (!quiet) Serial.println("ไม่พบจอ LCD! ตรวจสาย SDA/SCL/VCC/GND (เครื่องยังทำงาน และจะหาจอใหม่ทุก 10 วินาที)");
    return;
  }
  Serial.printf("พบจอ LCD ที่ 0x%02X\n", addr);
  lcdAddr = addr;
  lcd = new LiquidCrystal_I2C(addr, 20, 4);
  lcd->init();
  lcd->backlight();
}

void lcdLine(int row, String s) {
  if (!lcd) return;
  while (s.length() < 20) s += ' ';
  s = s.substring(0, 20);
  if (s == lcdCache[row]) return;     // เขียนเฉพาะแถวที่เปลี่ยน จอไม่กะพริบ
  lcdCache[row] = s;
  lcd->setCursor(0, row);
  lcd->print(s);
}

void drawLcd();

// ดูแลจอทุก 1 วินาที: เขียนทับทีละแถว (ตัวอักษรเพี้ยนจากสัญญาณรบกวนหายเอง)
// จอหลุดแล้วต่อกลับ = ตั้งจอใหม่ · ไม่เจอจอตอนเปิดเครื่อง = หาใหม่ทุก 10 วินาที
void lcdKeepAlive() {
  static unsigned long last = 0;
  static uint8_t row = 0, tries = 0;
  static bool lost = false;
  if (millis() - last < 1000) return;
  last = millis();
  if (!lcd) {
    if (++tries < 10) return;
    tries = 0;
    initLcd(true);
    if (lcd) { for (int i = 0; i < 4; i++) lcdCache[i] = ""; drawLcd(); }
    return;
  }
  Wire.beginTransmission(lcdAddr);
  if (Wire.endTransmission() != 0) {
    if (!lost) Serial.println("จอ LCD ไม่ตอบ (สายหลวม?) เครื่องยังวัดต่อได้ จะตั้งจอใหม่เมื่อต่อกลับ");
    lost = true;
    return;
  }
  if (lost) {
    lost = false;
    lcd->init();
    lcd->backlight();
    for (int i = 0; i < 4; i++) lcdCache[i] = "";
    Serial.println("จอ LCD กลับมาแล้ว");
  } else {
    lcdCache[row] = "";
    row = (row + 1) % 4;
  }
  drawLcd();
}

String fmt(float v, int digits) { return isnan(v) ? String("-") : String(v, digits); }
String signedText(float v, int d) { return String(v >= 0 ? "+" : "") + String(v, d); }
String tempText(float t) { return isnan(t) ? String("25set") : String(t, 1) + "C"; }

// ข้อความชิดซ้าย + ป้ายชิดขวา
String withTag(String s, const String &tag) {
  while (s.length() + tag.length() < 20) s += ' ';
  return s + tag;
}

String tdsText(float v) {
  if (isnan(v)) return tdsAdcError ? String("ADC error") : String("-");
  if (!adsOk && tdsLow) return "<" + String(TDS_MIN_ESP) + " ppm";   // (มีตัวต้านทานยกระดับจะไม่เกิด)
  return String(tdsOver ? ">" : "") + fmtPpm(v) + " ppm";
}

String phTag()  { return RAW_MODE ? String("RAW") : phCalMid ? String(phPoints()) + "pt" : String("STD"); }
String tdsTag() { return RAW_MODE ? String("RAW") : nPts ? String(nPts) + "pt" : String("STD"); }

void showStatus(const String &s, unsigned long ms) {
  statusLine = s;
  statusAt = millis();
  statusMs = ms;
}

void showMessage(String a, String b, String c, String d, unsigned long ms) {
  msg[0] = a; msg[1] = b; msg[2] = c; msg[3] = d;
  msgUntil = millis() + ms;
  mode = M_MESSAGE;
}

// รายการเกิน 4 แถว: เลื่อนตามลูกศร มี ^ v ที่มุมขวาบอกว่ายังมีอีก
void drawList(const String items[], int count, int pos) {
  int top = pos > 3 ? pos - 3 : 0;
  for (int r = 0; r < 4; r++) {
    int i = top + r;
    String s = i < count ? String(i == pos ? "> " : "  ") + items[i] : String("");
    while (s.length() < 19) s += ' ';
    s = s.substring(0, 19);
    s += (r == 0 && top > 0) ? '^' : ((r == 3 && top + 4 < count) ? 'v' : ' ');
    lcdLine(r, s);
  }
}

String stdStatus() {
  if (stdKind == SK_PH) {
    if (isnan(live.ph)) return "No pH signal";
  } else {
    if (tdsAdcError) return "Check ADS1115 wires";
    if (stdKind != SK_TDS_ZERO && tdsLow) return "Dip probe in std";
    if (tdsOver) return "Over range";
  }
  if (stdN > 0) return "Averaging " + String((stdN + 1) / 2) + "/" + String(CAL_AVG_N / 2) + "s";
  return "Settling...";
}

void drawLcd() {
  switch (mode) {
    case M_LIVE:
      lcdLine(0, withTag("pH  : " + fmt(live.ph, 2), phTag()));
      lcdLine(1, withTag("TDS : " + tdsText(live.tds), tdsTag()));
      lcdLine(2, "Temp: " + (isnan(live.temp) ? String("-") : fmt(live.temp, 1) + " C"));
      if (millis() - statusAt < statusMs) {
        lcdLine(3, statusLine);
      } else if (RAW_MODE) {        // โหมดค่าดิบ: แสดงแรงดันดิบ pH/TDS/อุณหภูมิ (mV)
        lcdLine(3, "mV " + String(rawPhMv, 0) + "/" + String(rawTdsMv, 0) + "/" + String(rawTempMv, 0));
      } else if (WiFi.softAPgetStationNum() == 0) {
        lcdLine(3, "WiFi: " + String(AP_SSID));
      } else {
        lcdLine(3, "GREEN = measure");
      }
      break;
    case M_MENU: {
      String items[MENU_COUNT];
      for (int i = 0; i < MENU_COUNT; i++) items[i] = MENU_ITEMS[i];
      drawList(items, MENU_COUNT, menuPos);
      break;
    }
    case M_PICK_PH:
      drawList(phPick, 4, pickPos);
      break;
    case M_PICK_TDS:
      drawList(tdsPick, SOL_COUNT + 1, pickPos);
      break;
    case M_STD:
      if (stdKind == SK_PH) {
        lcdLine(0, "pH CAL " + String(stdRef, 2) + " T:" + tempText(live.temp));
        lcdLine(1, "Now " + fmt(live.ph, 2) + " " + String(rawPhMv, 0) + "mV");
      } else if (stdKind == SK_TDS_ZERO) {
        lcdLine(0, "ZERO: probe in air");
        lcdLine(1, "TDS : " + String(rawTdsMv, 2) + " mV");
      } else {
        lcdLine(0, String(stdKind == SK_TDS_CAL ? "CAL " : "CHECK ") + fmtPpm(stdRef) + " T:" + tempText(live.temp));
        lcdLine(1, "Now : " + tdsText(live.tds));
      }
      lcdLine(2, stdStatus());
      lcdLine(3, "RED = cancel");
      break;
    case M_PH_DONE:
      lcdLine(0, "pH " + String(stdRef, 2) + " =" + String(phTrue, 3) + "@" + String(stdT, 0) + "C");
      lcdLine(1, "Po  : " + String(stdMv, 1) + " mV");
      if (phWhich == 0) lcdLine(2, "Std read " + String(phStdReading(stdMv, stdT), 2) + " pH");
      else lcdLine(2, "Slope " + String(fabs(phNewSlope / PH_STD_SLOPE) * 100, 1) + "% of std");
      lcdLine(3, "GREEN=save  RED=no");
      break;
    case M_TDS_DONE:
      lcdLine(0, "Raw  : " + fmtPpm(stdRaw) + " ppm");
      lcdLine(1, "Std  : " + fmtPpm(stdRef) + " ppm");
      lcdLine(2, "x" + String(stdRef / stdRaw, 4) + " -> " + String(newN) + " pts");
      lcdLine(3, "GREEN=save  RED=no");
      break;
    case M_CHECK_DONE: {
      float diff = stdRead - stdRef;
      float tol = max(TOL_PCT / 100.0f * stdRef, TOL_MIN);
      const char *grade = fabs(diff) <= tol ? "PASS" : (fabs(diff) <= 2.5 * tol ? "FAIR" : "FAIL");
      lcdLine(0, "Read : " + String(stdRead, 1) + " ppm");
      lcdLine(1, "Std  : " + String(stdRef, 1) + " ppm");
      lcdLine(2, signedText(diff, 1) + "ppm " + signedText(diff / stdRef * 100.0, 1) + "% " + grade);
      lcdLine(3, "GREEN/RED = back");
      break;
    }
    case M_INFO:
      for (int r = 0; r < 3; r++) lcdLine(r, infoTop + r < infoN ? infoLines[infoTop + r] : String(""));
      lcdLine(3, infoN > 3 ? "GREEN=more RED=back" : "RED = back");
      break;
    case M_CONFIRM:
      lcdLine(0, eraseWhich == 0 ? "pH: use standard?" : "TDS: use standard?");
      lcdLine(1, eraseWhich == 0 ? "Erase " + String(phPoints()) + " pH cal pts"
                                 : "Erase " + String(nPts) + " pts + zero");
      lcdLine(2, "GREEN = yes");
      lcdLine(3, "RED = no");
      break;
    case M_MESSAGE:
      for (int i = 0; i < 4; i++) lcdLine(i, msg[i]);
      break;
    case M_WIFI:
      lcdLine(0, "WiFi: " + String(AP_SSID));
      lcdLine(1, "Pass: " + (strlen(AP_PASS) >= 8 ? String(AP_PASS) : String("(none)")));
      lcdLine(2, "Web : " + WiFi.softAPIP().toString());
      lcdLine(3, "Phones: " + String(WiFi.softAPgetStationNum()));
      break;
  }
}

// ================= บันทึกผลตรวจในเครื่อง =================
void logSave() {
  prefs.putBytes("log", logBuf, sizeof(logBuf));
  prefs.putUChar("lhead", logHead);
  prefs.putUChar("lcount", logCount);
}

void logLoad() {
  if (prefs.getBytesLength("log") == sizeof(logBuf)) {
    prefs.getBytes("log", logBuf, sizeof(logBuf));
    logHead = prefs.getUChar("lhead", 0);
    logCount = prefs.getUChar("lcount", 0);
  }
  if (logHead >= LOG_SIZE || logCount > LOG_SIZE) { logHead = 0; logCount = 0; }
  // ผลตรวจจากโปรแกรมรุ่นก่อน: TDS เก็บเป็น ppm เต็ม -> เปลี่ยนเป็น ppm x10, ป้ายคาลิเบรตแบบใหม่
  if (prefs.getUChar("logv", 1) < 2) {
    for (int i = 0; i < LOG_SIZE; i++) {
      LogEntry &e = logBuf[i];
      if (e.seq == 0) continue;
      if (e.tds10 >= 0) e.tds10 = (int16_t)min(32000, e.tds10 * 10);
      e.flags = (e.flags & F_STABLE) | ((e.flags & 2) ? (F_CAL_PH | F_CAL_TDS) : F_RAW);
    }
    if (logCount) logSave();
    prefs.putUChar("logv", 2);
  }
}

void logAppend(const Reading &r) {
  LogEntry &e = logBuf[logHead];
  e.seq = r.id;
  e.epoch = r.epoch;
  e.boot = bootId;
  e.ms = r.ms;
  e.ph100 = isnan(r.v.ph) ? INT16_MIN : (int16_t)lroundf(r.v.ph * 100);
  e.tds10 = isnan(r.v.tds) ? -1 : (int16_t)lroundf(fminf(r.v.tds * 10, 32000));
  e.temp10 = isnan(r.v.temp) ? INT16_MIN : (int16_t)lroundf(r.v.temp * 10);
  e.flags = r.flags;
  e.wait = r.wait;
  for (int k = 0; k < 3; k++) e.mv[k] = (uint16_t)lroundf(fmaxf(0, fminf(r.mv[k], 65000)));
  logHead = (logHead + 1) % LOG_SIZE;
  if (logCount < LOG_SIZE) logCount++;
  logSave();
}

// ================= วัดแบบรอค่านิ่ง =================
float getK(const Values &v, int k) { return k == 0 ? v.ph : (k == 1 ? v.tds : v.temp); }
void setK(Values &v, int k, float x) { if (k == 0) v.ph = x; else if (k == 1) v.tds = x; else v.temp = x; }

// เฉลี่ยค่าใน window และตัดสินว่านิ่งหรือยัง
// เซนเซอร์ที่อ่านได้ไม่ถึงครึ่ง = ไม่ได้ต่อ ไม่ต้องรอ
bool windowStable(Values &avg) {
  bool ok = true;
  for (int k = 0; k < 3; k++) {
    float mn = 1e9, mx = -1e9, sum = 0;
    int n = 0;
    for (int i = 0; i < winCount; i++) {
      float x = getK(win[i], k);
      if (isnan(x)) continue;
      mn = fminf(mn, x);
      mx = fmaxf(mx, x);
      sum += x;
      n++;
    }
    float m = (n * 2 >= winCount) ? sum / n : NAN;
    setK(avg, k, m);
    if (isnan(m)) continue;
    float tol = (k == 0) ? STABLE_PH : (k == 1) ? fmaxf(STABLE_TDS * m, adsOk ? 0.3f : 1.0f) : STABLE_TEMP;
    if (n < winCount || mx - mn > tol) ok = false;
  }
  return ok;
}

void startMeasure() {
  measuring = true;
  measureStart = millis();
  winCount = 0;
  winPos = 0;
  sampleNow = true;
  Serial.println("เริ่มวัด: รอค่านิ่ง...");
}

void finishMeasure(const Values &v, const float *mv, bool stable, unsigned long elapsed) {
  measuring = false;
  uint32_t seq = prefs.getULong("seq", 0) + 1;
  prefs.putULong("seq", seq);
  last.id = seq;
  last.v = v;
  last.epoch = nowEpoch();
  last.ms = millis();
  last.flags = (stable ? F_STABLE : 0) | calFlags();
  last.wait = (uint8_t)min(elapsed / 1000, 255UL);
  for (int k = 0; k < 3; k++) last.mv[k] = mv[k];
  logAppend(last);

  Serial.printf("ผลตรวจ #%u: pH=%s TDS=%s T=%s  %s (%u วินาที) | mV pH=%.0f TDS=%.1f T=%.0f | pH:%s TDS:%s\n", (unsigned)last.id,
                fmt(v.ph, 2).c_str(), fmt(v.tds, 1).c_str(), fmt(v.temp, 1).c_str(),
                stable ? "ค่านิ่ง" : "ค่ายังไม่นิ่ง", (unsigned)last.wait, mv[0], mv[1], mv[2],
                phCalMid ? "คาลิเบรตแล้ว" : "ค่ามาตรฐาน", nPts ? "คาลิเบรตแล้ว" : "ค่ามาตรฐาน");
  if (isnan(v.ph) && isnan(v.tds) && isnan(v.temp)) {
    showStatus("No sensor reading!", 5000);
  } else if (!stable) {
    showStatus("#" + String(last.id) + " saved (unstable)", 5000);
  } else if (WiFi.softAPgetStationNum() == 0) {
    showStatus("#" + String(last.id) + " saved (no phone)", 5000);
  } else {
    showStatus("#" + String(last.id) + " sent to web", 5000);
  }
  drawLcd();
}

// ถึงเวลาอ่านค่ารอบถัดไปหรือยัง (ทุก SAMPLE_MS ใช้ได้แม้ millis() วนกลับ)
bool sampleDue() {
  if (!sampleNow && millis() - lastSampleAt < SAMPLE_MS) return false;
  sampleNow = false;
  lastSampleAt = millis();
  return true;
}

void stepMeasure() {
  if (!sampleDue()) return;

  Values v = readAll();
  live = v;
  win[winPos] = v;
  winMv[winPos][0] = rawPhMv;
  winMv[winPos][1] = rawTdsMv;
  winMv[winPos][2] = rawTempMv;
  winPos = (winPos + 1) % STABLE_WINDOW;
  if (winCount < STABLE_WINDOW) winCount++;

  unsigned long elapsed = millis() - measureStart;
  showStatus("Wait " + String(elapsed / 1000) + "s  RED=stop", 2000);
  drawLcd();
  if (winCount < STABLE_WINDOW) return;

  Values avg;
  bool stable = windowStable(avg);
  if (stable || elapsed >= MEASURE_MAX_MS) {
    float mv[3] = {0, 0, 0};
    for (int i = 0; i < winCount; i++)
      for (int k = 0; k < 3; k++) mv[k] += winMv[i][k] / winCount;
    finishMeasure(avg, mv, stable, elapsed);
  }
}

void cancelMeasure(const char *why) {
  if (!measuring && !measureRequested) return;
  measuring = false;
  measureRequested = false;
  Serial.printf("ยกเลิกการวัด (%s) ไม่บันทึกผล\n", why);
}

// ================= ค่าคาลิเบรต pH =================
void phLoadCal() {
  phCalMid = phCalAcid = phCalAlk = false;
  phMidMv = PH_STD_MV;
  phMidT = 25.0;
  phSlopeAcid = phSlopeAlk = PH_STD_SLOPE;
  if (RAW_MODE) return;                       // โหมดค่าดิบ: ไม่ใช้ค่าคาลิเบรต
  if (prefs.isKey("pHm")) {
    phMidMv = prefs.getFloat("pHm", PH_STD_MV);
    phMidT = prefs.getFloat("pHmT", 25.0);
    phCalMid = true;
  }
  if (prefs.isKey("pHsa")) { phSlopeAcid = prefs.getFloat("pHsa", PH_STD_SLOPE); phCalAcid = true; }
  if (prefs.isKey("pHsb")) { phSlopeAlk = prefs.getFloat("pHsb", PH_STD_SLOPE); phCalAlk = true; }
}

void phEraseCal() {
  const char *keys[] = {"pHm", "pHmT", "pHsa", "pHsb", "pHaMv", "pHaT", "pHbMv", "pHbT", "ph7", "ph4", "phT"};
  for (const char *k : keys) prefs.remove(k);
  phLoadCal();
}

// ================= คาลิเบรต / ตรวจ / ตั้งศูนย์ =================
void printCalInfo() {
  Serial.printf("โหมด: %s\n", RAW_MODE ? "ค่าดิบ (RAW_MODE = true ไม่ใช้ค่าคาลิเบรต)" : "ใช้ค่าคาลิเบรต (ส่วนที่ยังไม่คาลิเบรตใช้ค่ามาตรฐาน)");
  Serial.println("--- pH ---");
  if (phCalMid) Serial.printf("  จุดกลาง %.2f: Po %.1f mV (น้ำยา %.1f °C = pH %.3f)\n", PH_BUFFER_MID, phMidMv, phMidT,
                              bufferPh(PH_BUFFER_MID, phMidT));
  else Serial.printf("  จุดกลาง: ค่ามาตรฐาน (Po %.0f mV ที่ pH %.2f)\n", PH_STD_MV, PH_STD_PH);
  Serial.printf("  ความชันฝั่งกรด: %.1f mV/pH (%.1f%% ของมาตรฐาน) %s\n", phSlopeA(), phSlopeA() / PH_STD_SLOPE * 100,
                phCalAcid ? "คาลิเบรตแล้ว" : "ยังไม่คาลิเบรต");
  Serial.printf("  ความชันฝั่งด่าง: %.1f mV/pH (%.1f%% ของมาตรฐาน) %s\n", phSlopeB(), phSlopeB() / PH_STD_SLOPE * 100,
                phCalAlk ? "คาลิเบรตแล้ว" : "ยังไม่คาลิเบรต");
  Serial.println("--- TDS ---");
  Serial.printf("  ตัวแปลงสัญญาณ: %s\n", adsOk ? "ADS1115 16 บิต (วัดได้ 0 ถึงประมาณ 1100 ppm)"
                                 : tdsBiased() ? "ADC ของ ESP32 + ตัวต้านทานยกระดับ (วัดได้ 0 ถึงประมาณ 1100 ppm)"
                                               : "ADC ของ ESP32 (วัดได้ประมาณ 35 ถึง 1100 ppm, ต่อ ADS1115 หรือตัวต้านทานยกระดับ 100k จะวัดได้ตั้งแต่ 0)");
  if (tdsBiased()) Serial.printf("  ตัวต้านทานยกระดับ %.0f ohm: ศูนย์ตามทฤษฎี %.1f mV, ชดเชยสัญญาณ x%.4f\n", TDS_BIAS_OHM, biasMv(), biasGain());
  if (calOtherAdc) Serial.println("  ค่าคาลิเบรตที่จำไว้ทำกับตัวแปลงอีกแบบ ใช้ไม่ได้: คาลิเบรตใหม่");
  Serial.printf("  ศูนย์: %+.2f mV\n", zeroMv);
  if (nPts == 0) Serial.println("  ยังไม่คาลิเบรต (ใช้สูตรมาตรฐาน DFRobot)");
  for (int i = 0; i < nPts; i++)
    Serial.printf("  จุด %d: น้ำยา %.1f ppm  ค่าดิบ %.2f  ตัวคูณ x%.4f  (%.2f mV, %.1f C)\n",
                  i + 1, pts[i].ref, ptRaw[i], pts[i].ref / ptRaw[i], pts[i].mv, pts[i].tempC);
  Serial.printf("ผลตรวจในเครื่อง: %u ครั้ง\n", logCount);
}

void buildInfo() {
  infoN = 0;
  infoLines[infoN++] = phCalMid ? "pH: " + String(phPoints()) + " cal points" : String("pH: standard values");
  infoLines[infoN++] = String(PH_BUFFER_MID, 2) + (phCalMid ? " " + String(phMidMv, 0) + "mV " + String(phMidT, 1) + "C"
                                                             : String(" 2500mV (std)"));
  infoLines[infoN++] = String(PH_BUFFER_LOW, 2) + " slope " + (phCalAcid ? String(phSlopeAcid / PH_STD_SLOPE * 100, 1) + "%"
                                                                          : String("std"));
  infoLines[infoN++] = String(PH_BUFFER_HIGH, 2) + " slope " + (phCalAlk ? String(phSlopeAlk / PH_STD_SLOPE * 100, 1) + "%"
                                                                          : String("std"));
  infoLines[infoN++] = adsOk ? "TDS: ADS1115 0ppm+" : tdsBiased() ? "TDS: ESP32+bias 0+" : "TDS: ESP32 35ppm+";
  if (calOtherAdc) infoLines[infoN++] = "TDS cal: other ADC!";
  infoLines[infoN++] = "TDS zero " + signedText(zeroMv, 2) + "mV";
  if (nPts == 0) infoLines[infoN++] = "TDS: standard values";
  for (int i = 0; i < nPts; i++)
    infoLines[infoN++] = fmtPpm(pts[i].ref) + " x" + String(pts[i].ref / ptRaw[i], 4) + " " + String(pts[i].tempC, 1) + "C";
  infoTop = 0;
}

void backToMenu(int item) {
  mode = M_MENU;
  menuPos = item;
}

void resetStd() {
  stdHistN = 0;
  stdN = 0;
  stdSumMv = stdSumT = 0;
  stdStable = false;
}

void beginStd(StdKind kind, float ref) {
  cancelMeasure("เริ่มคาลิเบรต");
  stdKind = kind;
  stdRef = ref;
  stdNoTemp = false;
  resetStd();
  sampleNow = true;
  stdStart = millis();
  mode = M_STD;
}

bool rawModeBlocked() {
  if (!RAW_MODE) return false;
  Serial.println("ตอนนี้ RAW_MODE = true (ไม่ใช้ค่าคาลิเบรต) แก้เป็น false ใน config.h ก่อน");
  showMessage("RAW_MODE = true", "Calibration off", "Set RAW_MODE false", "in config.h", 4000);
  return true;
}

// which: 0 = จุดกลาง (6.86), 1 = กรด (4.00), 2 = ด่าง (9.18)
void startPhStd(int which) {
  if (rawModeBlocked()) return;
  float nominal = which == 0 ? PH_BUFFER_MID : which == 1 ? PH_BUFFER_LOW : PH_BUFFER_HIGH;
  if (which > 0 && !phCalMid) {
    Serial.printf("คาลิเบรตน้ำยา %.2f ก่อน แล้วค่อยทำ %.2f\n", PH_BUFFER_MID, nominal);
    showMessage("Do pH " + String(PH_BUFFER_MID, 2) + " first", "(middle point)", "then " + String(nominal, 2), "", 3500);
    return;
  }
  phWhich = which;
  beginStd(SK_PH, nominal);
  Serial.printf("คาลิเบรต pH %.2f: ล้างหัววัดด้วยน้ำกลั่น ซับให้แห้ง จุ่มน้ำยา แล้ววางนิ่งๆ (รอค่านิ่ง + เฉลี่ย 10 วินาที)\n", nominal);
}

void startTdsStd(StdKind kind, float ref) {
  if (kind == SK_TDS_CAL && rawModeBlocked()) return;
  beginStd(kind, ref);
  Serial.printf("%s TDS กับน้ำยา %.1f ppm: จุ่มหัววัด แล้ววางนิ่งๆ\n", kind == SK_TDS_CAL ? "คาลิเบรต" : "ตรวจ", ref);
}

void startZero() {
  if (rawModeBlocked()) return;
  if (!adsOk && !tdsBiased()) {
    Serial.println("ตั้งศูนย์ได้เมื่อต่อ ADS1115 หรือตัวต้านทานยกระดับ (TDS_BIAS_OHM) เท่านั้น (ADC ของ ESP32 อ่านใกล้ 0 V ไม่ได้)");
    showMessage("Zero needs ADS1115", "or 100k bias", "(ESP32 ADC can't", "read near 0 V)", 3500);
    return;
  }
  beginStd(SK_TDS_ZERO, 0);
  Serial.println("ตั้งศูนย์ TDS: เช็ดหัววัดให้แห้ง ถือไว้ในอากาศนิ่งๆ");
}

void cancelStd() {
  mode = M_LIVE;
  Serial.println("ยกเลิก");
  showStatus("Cancelled", 3000);
}

void notSaved() {
  mode = M_LIVE;
  Serial.println("ไม่บันทึก");
  showStatus("Not saved", 3000);
}

void finishPhStd() {
  phTrue = bufferPh(stdRef, stdT);
  phNewSlope = NAN;
  if (phWhich == 0) {
    float expect = PH_STD_MV + (stdRef - PH_STD_PH) * PH_STD_SLOPE;
    Serial.printf("pH %.2f (จริง %.3f ที่ %.1f °C): Po = %.1f mV (ค่ามาตรฐาน %.0f mV จะอ่านได้ pH %.2f)\n",
                  stdRef, phTrue, stdT, stdMv, expect, phStdReading(stdMv, stdT));
    if (fabs(stdMv - expect) > PH_MID_MAX) {
      Serial.println("Po ห่างจากค่ามาตรฐานเกินไป: น้ำยาผิดขวด? หรือหมุนปุ่มปรับบนโมดูล (ตัวใกล้ขั้วหัววัด) ให้ Po ใกล้ 2.50 V แล้วลองใหม่");
      showMessage("Not saved: Po far", String(stdMv, 0) + " mV (std " + String(expect, 0) + ")", "Wrong buffer? or", "turn Po offset pot", 6000);
      return;
    }
  } else {
    float k = (stdT + 273.15) / 298.15;
    float dph = phTrue - bufferPh(PH_BUFFER_MID, phMidT);
    float s25 = (stdMv - phMidMv) / dph / k;
    bool acid = stdRef < PH_BUFFER_MID;
    float other = acid ? (phCalAlk ? phSlopeAlk : NAN) : (phCalAcid ? phSlopeAcid : NAN);
    float pct = fabs(s25 / PH_STD_SLOPE) * 100;
    Serial.printf("pH %.2f (จริง %.3f ที่ %.1f °C): Po = %.1f mV, ความชัน %.1f mV/pH = %.1f%% ของมาตรฐาน\n",
                  stdRef, phTrue, stdT, stdMv, s25, pct);
    if (fabs(dph) < 1.0 || pct < 50 || pct > 150 || (!isnan(other) && s25 * other <= 0)) {
      Serial.println("ความชันผิดปกติ ไม่บันทึก: น้ำยาผิดขวด? หัววัดเสื่อม? หรือคาลิเบรตจุดกลางใหม่ก่อน");
      showMessage("Not saved:", "Slope " + String(pct, 0) + "% (need 50-150)", "Wrong buffer or", "old probe?", 6000);
      return;
    }
    phNewSlope = s25;
  }
  Serial.println("กดปุ่มเขียว 1 ครั้ง (หรือพิมพ์ y) = บันทึก   |   ปุ่มแดง (หรือพิมพ์ n) = ไม่บันทึก");
  mode = M_PH_DONE;
}

void savePhPoint() {
  if (phWhich == 0) {
    phMidMv = stdMv;
    phMidT = stdT;
    phCalMid = true;
    prefs.putFloat("pHm", stdMv);
    prefs.putFloat("pHmT", stdT);
  } else if (stdRef < PH_BUFFER_MID) {
    phSlopeAcid = phNewSlope;
    phCalAcid = true;
    prefs.putFloat("pHsa", phNewSlope);
    prefs.putFloat("pHaMv", stdMv);
    prefs.putFloat("pHaT", stdT);
  } else {
    phSlopeAlk = phNewSlope;
    phCalAlk = true;
    prefs.putFloat("pHsb", phNewSlope);
    prefs.putFloat("pHbMv", stdMv);
    prefs.putFloat("pHbT", stdT);
  }
  printCalInfo();
  String next = !phCalAcid ? "Next: pH " + String(PH_BUFFER_LOW, 2) : !phCalAlk ? "Next: pH " + String(PH_BUFFER_HIGH, 2) : String("pH cal complete");
  Serial.println(phPoints() == 3 ? "คาลิเบรต pH ครบ 3 จุดแล้ว" : "ต่อไป: คาลิเบรตน้ำยาที่เหลือ (ล้างหัววัดด้วยน้ำกลั่นก่อนทุกครั้ง)");
  showMessage("Saved! pH " + String(stdRef, 2), "pH cal: " + String(phPoints()) + " of 3 pts", next, "", 4000);
}

void finishStd() {
  stdMv = stdSumMv / stdN;
  stdT = stdSumT / stdN;
  if (stdNoTemp) Serial.println("  ไม่พบหัววัดอุณหภูมิ: คิดเป็น 25 °C (น้ำยาควรอยู่ที่ประมาณ 25 °C)");
  if (stdKind == SK_PH) { finishPhStd(); return; }
  stdRaw = rawPpm(stdMv, stdT);

  if (stdKind == SK_TDS_ZERO) {
    if (!zeroOk(stdMv)) {
      if (tdsBiased())
        Serial.printf("ศูนย์ %.2f mV ห่างจากที่ควรเป็น (%.0f mV) เกินไป: หัววัดเปียก? หรือตรวจตัวต้านทานยกระดับ (TDS_BIAS_OHM = %.0f)\n",
                      stdMv, biasMv(), TDS_BIAS_OHM);
      else
        Serial.printf("ศูนย์ %.2f mV สูงเกินไป: หัววัดเปียกหรืออยู่ในน้ำ เช็ดให้แห้งแล้วลองใหม่\n", stdMv);
      showMessage("Zero failed!", "TDS = " + String(stdMv, 1) + " mV", "Dry the probe and", tdsBiased() ? "check bias resistor" : "hold it in air", 5000);
      return;
    }
    zeroMv = stdMv;
    updateRaw();
    tdsSaveCal();
    Serial.printf("ตั้งศูนย์แล้ว: %+.2f mV (จุดคาลิเบรตเดิมคิดใหม่ตามศูนย์ให้แล้ว)\n", zeroMv);
    showMessage("Zero set!", "Offset " + signedText(zeroMv, 2) + " mV",
                nPts ? String(nPts) + " cal points kept" : String("Next: TDS calibrate"), "", 3500);
    return;
  }

  if (stdKind == SK_TDS_CAL) {
    float f = stdRaw > 0 ? stdRef / stdRaw : 0;
    Serial.printf("วัดได้ค่าดิบ %.2f ppm, น้ำยา %.1f ppm, ตัวคูณ x%.4f (%.2f mV, %.1f C)\n", stdRaw, stdRef, f, stdMv, stdT);
    if (stdRaw < 0.5 || f < K_MIN || f > K_MAX) {
      Serial.println("ตัวคูณผิดปกติ ไม่บันทึก: ตรวจน้ำยา การต่อสาย และหัววัด แล้วลองใหม่");
      showMessage("Factor out of range", "x" + String(f, 3), "Check solution", "and wiring", 5000);
      return;
    }
    String why;
    if (!tdsBuildNewPoints({stdMv, stdT, stdRef}, why)) {
      Serial.println(why == "Order wrong" ? "ลำดับผิด: น้ำยาเข้มกว่าแต่ได้ค่าต่ำกว่าจุดเดิม (เลือกน้ำยาผิด?) ไม่บันทึก"
                                          : "จุดเต็ม 8 จุดแล้ว: TDS: use standard (ลบ) แล้วเริ่มใหม่");
      showMessage("Not saved:", why, "Check solution or", "erase & redo", 5000);
      return;
    }
    Serial.println("กดปุ่มเขียว 1 ครั้ง (หรือพิมพ์ y) = บันทึก   |   ปุ่มแดง (หรือพิมพ์ n) = ไม่บันทึก");
    mode = M_TDS_DONE;
  } else {
    stdRead = calPpm(stdRaw);
    float diff = stdRead - stdRef;
    float tol = max(TOL_PCT / 100.0f * stdRef, TOL_MIN);
    const char *grade = fabs(diff) <= tol ? "PASS" : (fabs(diff) <= 2.5 * tol ? "FAIR" : "FAIL");
    Serial.printf("ตรวจ: วัดได้ %.1f ppm, น้ำยา %.1f ppm, ผิด %+.1f ppm (%+.2f%%) -> %s (เกณฑ์ ±%.1f ppm, %.1f C)\n",
                  stdRead, stdRef, diff, diff / stdRef * 100.0, grade, tol, stdT);
    mode = M_CHECK_DONE;
  }
}

void saveTdsPoint() {
  tdsSaveNewPoints();
  printCalInfo();
  if (nPts < 4) Serial.println("ต่อไป: คาลิเบรตน้ำยาค่าอื่นเพิ่ม (แนะนำ 92, 182, 359, 707)");
  else          Serial.println("ต่อไป: ตรวจด้วยน้ำยาตรวจ 137, 271, 534 (เมนู TDS check) ทุกค่าต้องได้ PASS");
  showMessage("Saved! " + String(nPts) + " cal points", "Point " + fmtPpm(stdRef) + " x" + String(stdRef / stdRaw, 4),
              nPts < 4 ? "Next: 92/182/359/707" : "Next: Check 137/271/", nPts < 4 ? "" : "534 -> all PASS", 4000);
}

void erasePh() {
  phEraseCal();
  Serial.println("ลบค่าคาลิเบรต pH แล้ว กลับไปใช้ค่ามาตรฐาน");
  showMessage("pH: standard values", "Po 2500mV @ 6.86", "-185.3 mV/pH", "", 3000);
}

void eraseTds() {
  tdsEraseCal();
  Serial.println("ลบค่าคาลิเบรต TDS แล้ว (ศูนย์ + ทุกจุด) กลับไปใช้สูตรมาตรฐาน");
  showMessage("TDS: standard values", "DFRobot formula", "x0.5, 2%/C", "", 3000);
}

// คาลิเบรต: อ่านทุก 0.5 วินาที รอ 6 ค่าล่าสุด (3 วินาที) นิ่ง แล้วเฉลี่ยต่ออีก 20 ค่า (10 วินาที)
// ระหว่างเฉลี่ยถ้าไม่นิ่ง เริ่มนับใหม่
void stepStd() {
  if (!sampleDue()) return;
  if (millis() - stdStart > CAL_MAX_MS) {       // ค่าไม่นิ่งนานเกินไป: ยกเลิกเอง ไม่ค้างอยู่หน้านี้
    Serial.printf("ค่าไม่นิ่งเกิน %lu นาที ยกเลิก: ตรวจหัววัด สาย และน้ำยา แล้วลองใหม่\n", CAL_MAX_MS / 60000UL);
    showMessage("Not stable " + String(CAL_MAX_MS / 60000UL) + " min", "Cancelled", "Check probe, wires", "and solution", 6000);
    return;
  }
  live = readAll();
  if (isnan(live.temp)) stdNoTemp = true;
  float t = isnan(live.temp) ? 25.0 : live.temp;
  float mv, x, tol = 0;
  if (stdKind == SK_PH) {
    mv = rawPhMv;
    x = isnan(live.ph) ? NAN : mv;
    tol = PH_CAL_STABLE * fabs(PH_STD_SLOPE);              // 0.02 pH = ประมาณ 3.7 mV
  } else if (stdKind == SK_TDS_ZERO) {
    mv = rawTdsMv;
    x = (isnan(live.tds) || tdsOver) ? NAN : mv;
    tol = 1.0;                                              // 1 mV = ประมาณ 0.4 ppm
  } else {
    mv = rawTdsMv;
    x = (isnan(live.tds) || tdsLow || tdsOver) ? NAN : rawPpm(mv, t);
  }
  if (isnan(x)) {
    resetStd();
  } else {
    if (stdHistN == STABLE_WINDOW) {
      for (int i = 1; i < STABLE_WINDOW; i++) stdHist[i - 1] = stdHist[i];
      stdHistN--;
    }
    stdHist[stdHistN++] = x;
    stdStable = false;
    if (stdHistN == STABLE_WINDOW) {
      float lo = 1e9, hi = -1e9, sum = 0;
      for (int i = 0; i < STABLE_WINDOW; i++) {
        lo = fminf(lo, stdHist[i]);
        hi = fmaxf(hi, stdHist[i]);
        sum += stdHist[i];
      }
      if (stdKind == SK_TDS_CAL || stdKind == SK_TDS_CHECK)
        tol = fmaxf(STABLE_TDS * sum / STABLE_WINDOW, adsOk ? 0.3f : 1.0f);
      stdStable = hi - lo <= tol;
    }
    if (stdStable) {
      stdSumMv += mv;
      stdSumT += t;
      stdN++;
    } else {
      stdSumMv = stdSumT = 0;
      stdN = 0;
    }
  }
  if (stdN >= CAL_AVG_N) finishStd();
  drawLcd();
}

// ================= ปุ่ม: แยกกด 1 ครั้ง / กดค้าง =================
Button green = {PIN_BUTTON, &edgeGreen, false, false, 0, 0};
Button red   = {PIN_BUTTON_RED, &edgeRed, false, false, 0, 0};

BtnEvent pollButton(Button &b) {
  bool isDown = digitalRead(b.pin) == LOW;
  unsigned long now = millis();
  if (!b.down && (isDown || *b.edge)) {
    *b.edge = false;
    if (now - b.lastEventMs < 300) return BTN_NONE;   // กันปุ่มเด้ง
    b.down = true;
    b.longSent = false;
    b.downMs = now;
  }
  if (!b.down) return BTN_NONE;
  if (isDown) {
    if (!b.longSent && now - b.downMs >= LONG_MS) {
      b.longSent = true;
      b.lastEventMs = now;
      return BTN_LONG;
    }
    return BTN_NONE;
  }
  b.down = false;
  b.lastEventMs = now;
  return b.longSent ? BTN_NONE : BTN_SHORT;
}

void selectMenu() {
  switch (menuPos) {
    case MI_PH_CAL:
      if (rawModeBlocked()) break;
      mode = M_PICK_PH;
      pickPos = phCalMid ? 1 : 0;              // ทำจุดกลางแล้ว เริ่มที่ 4.00
      break;
    case MI_TDS_CAL:
    case MI_TDS_CHECK:
      if (menuPos == MI_TDS_CAL && rawModeBlocked()) break;
      tdsPickKind = menuPos == MI_TDS_CAL ? SK_TDS_CAL : SK_TDS_CHECK;
      mode = M_PICK_TDS;
      pickPos = 0;
      break;
    case MI_TDS_ZERO: startZero(); break;
    case MI_INFO: buildInfo(); mode = M_INFO; break;
    case MI_PH_STD: eraseWhich = 0; mode = M_CONFIRM; break;
    case MI_TDS_STD: eraseWhich = 1; mode = M_CONFIRM; break;
    case MI_WIFI: mode = M_WIFI; msgUntil = millis() + 15000; break;
    default: mode = M_LIVE; break;
  }
}

void handleGreen(BtnEvent ev) {
  switch (mode) {
    case M_LIVE:
      if (ev == BTN_SHORT) {
        if (!measuring) measureRequested = true;
      } else {
        cancelMeasure("เปิดเมนู");
        statusMs = 0;
        backToMenu(0);
      }
      break;
    case M_MENU:
      if (ev == BTN_SHORT) menuPos = (menuPos + 1) % MENU_COUNT;
      else selectMenu();
      break;
    case M_PICK_PH:
      if (ev == BTN_SHORT) pickPos = (pickPos + 1) % 4;
      else if (pickPos < 3) startPhStd(pickPos);
      else backToMenu(MI_PH_CAL);
      break;
    case M_PICK_TDS:
      if (ev == BTN_SHORT) pickPos = (pickPos + 1) % (SOL_COUNT + 1);
      else if (pickPos < SOL_COUNT) startTdsStd(tdsPickKind, SOL_PPM[pickPos]);
      else backToMenu(tdsPickKind == SK_TDS_CAL ? MI_TDS_CAL : MI_TDS_CHECK);
      break;
    case M_STD:
      if (ev == BTN_LONG) cancelStd();
      break;
    case M_PH_DONE:
      if (ev == BTN_SHORT) savePhPoint(); else notSaved();
      break;
    case M_TDS_DONE:
      if (ev == BTN_SHORT) saveTdsPoint(); else notSaved();
      break;
    case M_INFO:
      if (ev == BTN_SHORT) infoTop = (infoTop + 3 < infoN) ? infoTop + 1 : 0;   // เลื่อนดูบรรทัดถัดไป
      else backToMenu(MI_INFO);
      break;
    case M_CONFIRM:
      if (ev == BTN_SHORT) { if (eraseWhich == 0) erasePh(); else eraseTds(); }
      else backToMenu(eraseWhich == 0 ? MI_PH_STD : MI_TDS_STD);
      break;
    default:   // M_CHECK_DONE, M_MESSAGE, M_WIFI
      if (ev == BTN_LONG && mode == M_MESSAGE) backToMenu(0);   // กดค้างตอนมีข้อความ = เปิดเมนูได้เลย
      else mode = M_LIVE;
      break;
  }
}

// ปุ่มแดง = หยุด / ยกเลิก / ย้อนกลับ
void handleRed() {
  switch (mode) {
    case M_LIVE:
      if (measuring || measureRequested) {
        cancelMeasure("ปุ่มแดง");
        showStatus("Cancelled", 3000);
      } else {
        statusMs = 0;              // ล้างข้อความแถวล่าง
      }
      break;
    case M_PICK_PH:  backToMenu(MI_PH_CAL); break;
    case M_PICK_TDS: backToMenu(tdsPickKind == SK_TDS_CAL ? MI_TDS_CAL : MI_TDS_CHECK); break;
    case M_INFO:     backToMenu(MI_INFO); break;
    case M_CONFIRM:  backToMenu(eraseWhich == 0 ? MI_PH_STD : MI_TDS_STD); break;
    case M_STD:      cancelStd(); break;
    case M_PH_DONE:
    case M_TDS_DONE: notSaved(); break;
    default:         mode = M_LIVE; break;   // M_MENU, M_CHECK_DONE, M_MESSAGE, M_WIFI
  }
}

// ================= Web API =================
String jnum(float v, int digits) { return isnan(v) ? String("null") : String(v, digits); }
const char *jbool(bool b) { return b ? "true" : "false"; }

String valuesJson(const Values &v) {
  return "{\"ph\":" + jnum(v.ph, 2) + ",\"tds\":" + jnum(v.tds, 1) +
         ",\"temp\":" + jnum(v.temp, 1) + "}";
}

String readingJson(uint32_t id, uint32_t epoch, const Values &v, uint8_t flags, uint8_t wait, const float *mv) {
  return "{\"id\":" + String(id) + ",\"epoch\":" + String(epoch) + ",\"values\":" + valuesJson(v) +
         ",\"stable\":" + jbool(flags & F_STABLE) + ",\"wait\":" + String(wait) +
         ",\"raw\":{\"ph_mv\":" + String(mv[0], 0) + ",\"tds_mv\":" + String(mv[1], 1) + ",\"temp_mv\":" + String(mv[2], 0) + "}" +
         ",\"cal\":" + jbool((flags & (F_CAL_PH | F_CAL_TDS)) == (F_CAL_PH | F_CAL_TDS)) +
         ",\"cal_ph\":" + jbool(flags & F_CAL_PH) + ",\"cal_tds\":" + jbool(flags & F_CAL_TDS) +
         ",\"raw_mode\":" + jbool(flags & F_RAW) + "}";
}

void sendJson(const String &j) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", j);
}

void handleState() {
  String j = "{\"boot\":" + String(bootId);
  j += ",\"live\":" + valuesJson(live);
  j += ",\"raw\":{\"ph_mv\":" + String(rawPhMv, 0) + ",\"tds_mv\":" + String(rawTdsMv, 1) +
       ",\"temp_mv\":" + String(rawTempMv, 0) + "}";
  j += ",\"busy\":" + String(jbool(measuring || measureRequested));
  j += ",\"busy_s\":" + String(measuring ? (millis() - measureStart) / 1000 : 0);
  j += ",\"busy_max\":" + String(MEASURE_MAX_MS / 1000);
  j += ",\"last\":" + (last.id > 0 ? readingJson(last.id, last.epoch, last.v, last.flags, last.wait, last.mv) : String("null"));
  j += ",\"raw_mode\":" + String(jbool(RAW_MODE));
  j += ",\"cal_ph\":" + String(jbool(phCalMid)) + ",\"cal_tds\":" + String(jbool(nPts > 0));
  j += ",\"adc\":\"" + String(adsOk ? "ADS1115" : tdsBiased() ? "ESP32+bias" : "ESP32") + "\"";
  j += ",\"tds_min\":" + String(adsOk || tdsBiased() ? 0 : TDS_MIN_ESP);   // ต่ำกว่านี้วัดไม่ได้ (ESP32 ส่งมาเป็น 0)
  j += ",\"menu\":" + String(jbool(mode != M_LIVE && mode != M_MESSAGE));
  j += ",\"log_count\":" + String(logCount);
  j += ",\"time_set\":" + String(jbool(timeSet));
  j += ",\"up\":" + String(millis() / 1000) + ",\"heap\":" + String(ESP.getFreeHeap());
  j += ",\"reset\":\"" + String(resetText) + "\"}";
  sendJson(j);
}

void handleLog() {
  String j;
  j.reserve(16 + logCount * 330);       // จองที่ครั้งเดียว ไม่ให้หน่วยความจำแตกเป็นชิ้น
  j = "{\"items\":[";
  for (int i = 0; i < logCount; i++) {
    const LogEntry &e = logBuf[(logHead - logCount + i + LOG_SIZE) % LOG_SIZE];
    Values v;
    v.ph = e.ph100 == INT16_MIN ? NAN : e.ph100 / 100.0;
    v.tds = e.tds10 < 0 ? NAN : e.tds10 / 10.0;
    v.temp = e.temp10 == INT16_MIN ? NAN : e.temp10 / 10.0;
    float mv[3] = {(float)e.mv[0], (float)e.mv[1], (float)e.mv[2]};
    if (i) j += ",";
    j += readingJson(e.seq, e.epoch, v, e.flags, e.wait, mv);
  }
  j += "]}";
  sendJson(j);
}

void handleLogClear() {
  logHead = 0;
  logCount = 0;
  logSave();
  sendJson("{\"ok\":true}");
}

void handleSetTime() {
  if (server.hasArg("epoch")) {
    uint32_t e = strtoul(server.arg("epoch").c_str(), nullptr, 10);
    if (e > 1600000000UL) {
      epochOffset = (int64_t)e - (int64_t)(millis() / 1000);
      timeSet = true;
      // เติมเวลาจริงให้ผลตรวจที่วัดไปก่อนมือถือเชื่อมต่อ (ในรอบเปิดเครื่องนี้)
      bool changed = false;
      for (int i = 0; i < LOG_SIZE; i++) {
        if (logBuf[i].boot == bootId && logBuf[i].epoch == 0 && logBuf[i].seq > 0) {
          logBuf[i].epoch = (uint32_t)(logBuf[i].ms / 1000 + epochOffset);
          changed = true;
        }
      }
      if (last.id > 0 && last.epoch == 0) last.epoch = (uint32_t)(last.ms / 1000 + epochOffset);
      if (changed) logSave();
    }
  }
  sendJson("{\"ok\":true}");
}

void handleMeasure() {
  if (mode != M_LIVE && mode != M_MESSAGE) {     // กำลังอยู่ในเมนู/คาลิเบรต
    sendJson("{\"ok\":false,\"busy\":false,\"why\":\"menu\"}");
    return;
  }
  mode = M_LIVE;
  if (!measuring) measureRequested = true;
  sendJson("{\"ok\":true,\"busy\":true}");
}

void handleRoot() {
  server.send_P(200, "text/html; charset=utf-8", INDEX_HTML);
}

// ================= Serial Monitor (ไม่จำเป็นต้องใช้) =================
void printHelp() {
  Serial.println(F("คำสั่ง pH : cal7 / cal4 / cal9 = คาลิเบรตด้วยน้ำยา 6.86 / 4.00 / 9.18 (ทำ cal7 ก่อน)"));
  Serial.println(F("คำสั่ง TDS: cal <ppm> (หรือ tds <ppm>) = เพิ่มจุดคาลิเบรต | check <ppm> = ตรวจ | zero = ตั้งศูนย์ในอากาศ"));
  Serial.println(F("อื่นๆ: y / n = บันทึก / ไม่บันทึก | stop = ยกเลิก | std ph / std tds / reset = กลับไปใช้ค่ามาตรฐาน | show"));
  Serial.println(F("ปุ่มเขียว: กด = วัด, กดค้าง 1.5 วินาที = เมนู | ปุ่มแดง: ยกเลิก / ย้อนกลับ"));
}

void handleSerial() {
  if (!Serial.available()) return;
  String s = Serial.readStringUntil('\n');
  s.trim();
  s.toLowerCase();
  if (s.length() == 0) return;
  bool confirming = mode == M_PH_DONE || mode == M_TDS_DONE;
  if (confirming && (s == "y" || s == "save")) {
    if (mode == M_PH_DONE) savePhPoint(); else saveTdsPoint();
  } else if (confirming && (s == "n" || s == "no")) {
    notSaved();
  } else if (s == "cal7" || s == "cal4" || s == "cal9") {
    startPhStd(s == "cal7" ? 0 : s == "cal4" ? 1 : 2);
  } else if (s.startsWith("cal") || s.startsWith("tds ") || s.startsWith("check")) {
    bool check = s.startsWith("check");
    float ref = s.substring(check ? 5 : 3).toFloat();
    if (ref < 5 || ref > 1200) { Serial.println("ใส่ค่าน้ำยา 5-1200 ppm เช่น  cal 707  หรือ  check 359"); return; }
    startTdsStd(check ? SK_TDS_CHECK : SK_TDS_CAL, ref);
  } else if (s == "zero") {
    startZero();
  } else if (s == "stop" || s == "x") {
    handleRed();
  } else if (s == "std ph" || s == "erase ph") {
    erasePh();
  } else if (s == "std tds" || s == "erase tds") {
    eraseTds();
  } else if (s == "reset" || s == "erase") {
    phEraseCal();
    tdsEraseCal();
    Serial.println("ลบค่าคาลิเบรต pH และ TDS แล้ว กลับไปใช้ค่ามาตรฐานทั้งคู่ (ผลตรวจที่บันทึกไว้ยังอยู่)");
    showMessage("Standard values", "pH + TDS", "(cal erased)", "", 3000);
  } else if (s == "show") {
    printCalInfo();
  } else {
    printHelp();
  }
  drawLcd();
}

// ================= WiFi / watchdog / สาเหตุที่เริ่มใหม่ =================
const char *apPass() { return strlen(AP_PASS) >= 8 ? AP_PASS : nullptr; }   // รหัสสั้นกว่า 8 ตัว = WiFi เปิดไม่ได้ จึงเปิดแบบไม่มีรหัสแทน

void startAp() {
  WiFi.persistent(false);              // ไม่เขียนค่า WiFi ลงหน่วยความจำทุกครั้ง
  WiFi.mode(WIFI_AP);
  if (!apPass()) Serial.println("AP_PASS สั้นกว่า 8 ตัวอักษร: เปิด WiFi แบบไม่มีรหัส (แก้ใน config.h)");
  for (int i = 0; i < 3; i++) {
    if (WiFi.softAP(AP_SSID, apPass())) return;
    Serial.println("เปิด WiFi ไม่สำเร็จ ลองใหม่...");
    delay(500);
  }
}

// ตรวจทุก 30 วินาทีว่า WiFi ยังเปิดอยู่ (หลุด = เปิดใหม่)
void apKeepAlive() {
  static unsigned long last = 0;
  if (millis() - last < 30000) return;
  last = millis();
  if (WiFi.getMode() == WIFI_AP && WiFi.softAPIP()[0] != 0) return;
  Serial.println("WiFi ปิดไป: เปิดใหม่");
  startAp();
}

void startWatchdog() {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  esp_task_wdt_config_t cfg = {};
  cfg.timeout_ms = WDT_SECONDS * 1000;
  cfg.idle_core_mask = 1;              // เฝ้า core 0 เหมือนค่าเดิมของบอร์ด
  cfg.trigger_panic = true;
  if (esp_task_wdt_reconfigure(&cfg) != ESP_OK) esp_task_wdt_init(&cfg);
#else
  esp_task_wdt_init(WDT_SECONDS, true);
#endif
  wdtOn = esp_task_wdt_add(NULL) == ESP_OK;   // เฝ้า loop()
  if (wdtOn) Serial.printf("watchdog: เปิด (ค้างเกิน %d วินาที = เริ่มใหม่เอง)\n", WDT_SECONDS);
  else Serial.println("watchdog: เปิดไม่ได้ (เครื่องยังทำงานปกติ)");
}

const char *resetReasonText() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:  return "power on";
    case ESP_RST_SW:       return "software";
    case ESP_RST_PANIC:    return "crash";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:      return "watchdog";
    case ESP_RST_BROWNOUT: return "brownout";
    case ESP_RST_DEEPSLEEP: return "deep sleep";
    case ESP_RST_EXT:      return "reset pin";
    default:               return "other";
  }
}

// ================= setup / loop =================
void setup() {
  Serial.begin(115200);
  Serial.setTimeout(50);
  delay(200);
  Serial.println("\n=== เครื่องวัดคุณภาพน้ำ ===");
  resetText = resetReasonText();
  Serial.printf("เริ่มเครื่องเพราะ: %s\n", resetText);
  if (esp_reset_reason() == ESP_RST_BROWNOUT)
    Serial.println("  ไฟตก! ใช้สาย USB/อะแดปเตอร์ที่จ่ายไฟได้อย่างน้อย 1 A และเช็กตัวเก็บประจุ 100µF ที่รางไฟ");

  analogReadResolution(12);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  pinMode(PIN_BUTTON_RED, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_BUTTON), onGreen, FALLING);
  attachInterrupt(digitalPinToInterrupt(PIN_BUTTON_RED), onRed, FALLING);
  analogRead(PIN_PH);           // เปิดใช้ขาอนาล็อกก่อนตั้งช่วงวัด
  analogRead(PIN_TEMP);

  prefs.begin("wqm", false);
  logLoad();

  initLcd(false);
  lcdLine(0, "Smart Water System");
  lcdLine(1, "Starting...");

  tdsInit();                    // หา ADS1115 + เปิดที่เก็บค่าคาลิเบรต TDS
  tdsLoadCal(!RAW_MODE);
  phLoadCal();

  // รายการน้ำยา
  phPick[0] = String(PH_BUFFER_MID, 2) + " (do first)";
  phPick[1] = String(PH_BUFFER_LOW, 2) + " (acid)";
  phPick[2] = String(PH_BUFFER_HIGH, 2) + " (base)";
  phPick[3] = "Back";
  for (int i = 0; i < SOL_COUNT; i++) tdsPick[i] = SOL_NAMES[i];
  tdsPick[SOL_COUNT] = "Back";

  startAp();
  bootId = esp_random() % 1000000;

  server.enableCORS(true);  // ให้หน้าเว็บที่เปิดจาก VS Code เรียก API ได้
  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/state", HTTP_GET, handleState);
  server.on("/api/log", HTTP_GET, handleLog);
  server.on("/api/log/clear", HTTP_POST, handleLogClear);
  server.on("/api/time", HTTP_POST, handleSetTime);
  server.on("/api/measure", HTTP_POST, handleMeasure);
  server.begin();

  Serial.printf("WiFi: %s  รหัส: %s  เปิดเว็บ: http://%s\n",
                AP_SSID, apPass() ? AP_PASS : "(ไม่มี)", WiFi.softAPIP().toString().c_str());
  printCalInfo();
  printHelp();
  String tdsLine = calOtherAdc ? String("TDS cal other ADC!") : nPts ? "TDS: " + String(nPts) + " cal pts" : String("TDS: standard");
  showMessage(adsOk ? "TDS ADS1115 0ppm+" : tdsBiased() ? "TDS ESP32+bias 0ppm+" : "TDS ESP32 35ppm+",
              phCalMid ? "pH: " + String(phPoints()) + " cal pts" : String("pH: standard"),
              tdsLine, "Hold GREEN = menu", 3500);
  if (esp_reset_reason() == ESP_RST_BROWNOUT) showStatus("Restart: low power!", 15000);
  else if (strcmp(resetText, "watchdog") == 0 || strcmp(resetText, "crash") == 0) showStatus("Auto restarted", 10000);
  drawLcd();
  startWatchdog();
}

void loop() {
  static unsigned long lastRead = 0;
  if (wdtOn) esp_task_wdt_reset();     // บอก watchdog ว่าโปรแกรมยังทำงานปกติ

  BtnEvent g = pollButton(green);
  BtnEvent r = pollButton(red);
  if (g != BTN_NONE) { handleGreen(g); drawLcd(); }
  if (r != BTN_NONE) { handleRed(); drawLcd(); }
  server.handleClient();
  handleSerial();
  lcdKeepAlive();
  apKeepAlive();

  if ((mode == M_MESSAGE || mode == M_WIFI) && (long)(millis() - msgUntil) >= 0) { mode = M_LIVE; drawLcd(); }

  if (mode == M_STD) {      // คาลิเบรต / ตรวจ / ตั้งศูนย์ อ่านค่าทุก 0.5 วินาที
    stepStd();
    return;
  }
  if (measureRequested && !measuring && mode == M_LIVE) {
    measureRequested = false;
    startMeasure();
  }
  if (measuring) {          // ระหว่างวัด อ่านค่าทุก 0.5 วินาที (เว็บยังตอบได้ตลอด)
    stepMeasure();
    return;
  }

  if (millis() - lastRead >= 1000) {
    lastRead = millis();
    live = readAll();
    drawLcd();
    Serial.printf("pH=%s TDS=%s T=%s | mV pH=%.0f TDS=%.2f(%s) T=%.0f\n",
                  fmt(live.ph, 2).c_str(), fmt(live.tds, 1).c_str(), fmt(live.temp, 1).c_str(),
                  rawPhMv, rawTdsMv, tdsRangeName(), rawTempMv);
  }
}
