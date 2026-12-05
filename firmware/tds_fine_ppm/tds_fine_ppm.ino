/*
 * วัด TDS (ppm) แบบละเอียด นิ่ง และคาลิเบรตได้ — บอร์ด TDS Meter V1.0 ต่อ ESP32
 *
 * ===== วิธีใช้ปุ่มเขียว =====
 *   กด 1 ครั้ง          = วัด (รอค่านิ่งเอง แล้วค้างผลไว้แถวล่าง)
 *   กดค้างจนจอเปลี่ยน   = เปิดเมนู (ประมาณ 1.5 วินาที)
 *   ในเมนู: กด 1 ครั้ง = เลื่อนลูกศร > , กดค้าง = เลือก
 *     Calibrate     = คาลิเบรตกับน้ำยามาตรฐาน (ทำครั้งเดียว เครื่องจำค่าไว้แม้ปิดไฟ)
 *     Check         = ตรวจความแม่นกับน้ำยามาตรฐาน บอกค่าผิดพลาด % (PASS ไม่เกิน 5%)
 *     Reset to raw  = ลบค่าคาลิเบรต กลับเป็นค่าดิบ
 *     Exit          = ออก
 *
 * ===== วิธีใช้ปุ่มแดง (หยุด / ยกเลิก / ย้อนกลับ) กดสั้นหรือค้างก็ได้ =====
 *   ระหว่างวัด           = หยุดวัด
 *   หน้าปกติ              = ล้างผลที่ค้างไว้แถวล่าง
 *   ในเมนู               = ออกจากเมนู (หน้าเลือกน้ำยา = ย้อนกลับไปเมนู)
 *   ระหว่างคาลิเบรต/ตรวจ  = ยกเลิก
 *   หน้าผล K ใหม่         = ไม่บันทึก
 *   หน้าผลตรวจ/ข้อความ    = กลับหน้าปกติ
 *
 * ===== คาลิเบรต =====
 *   1. ล้างหัววัดด้วยน้ำกลั่น แล้วจุ่มน้ำยามาตรฐานเล็กน้อยเพื่อล้างอีกรอบ
 *   2. กดค้าง -> Calibrate -> เลือกน้ำยา:
 *        707 KCl 1413uS   = น้ำยา 1413 µS/cm (หรือ KCl 0.7456 g ในน้ำกลั่น 1 ลิตร)
 *        500 NaCl 0.5g/L  = เกลือแกง 0.50 g ในน้ำกลั่น 1 ลิตร (แม่นประมาณ ±5%)
 *        359 KCl 1413 x1/2 = น้ำยา 1413 ผสมน้ำกลั่น 1:1
 *   3. จุ่มหัววัดกลางแก้ว ไม่ให้ชนก้นหรือข้างแก้ว แล้ววางนิ่งๆ
 *      เครื่องรอจนค่านิ่ง แล้วเฉลี่ยอีก 5 วินาที
 *   4. จอโชว์ค่า K ใหม่ -> กดปุ่มเขียว 1 ครั้ง = บันทึก, กดปุ่มแดง = ไม่บันทึก
 *   5. ตรวจด้วย Check กับน้ำยาอีกค่าหนึ่ง (เช่น 359) ควรได้ PASS
 *
 * ===== สิ่งที่ทำให้ค่าละเอียดและนิ่ง =====
 *  - เลือกช่วงวัดของ ADC ให้เอง 4 ช่วง (0 / 2.5 / 6 / 11 dB) ใช้ช่วงที่ละเอียดที่สุดที่ค่ายังไม่เกิน
 *    วัดได้ประมาณ 35 ถึง 1100 ppm (ขีดจำกัดของบอร์ด TDS เอง)
 *  - อ่าน 256 ครั้ง กระจายตลอด 100 ms (ไฟบ้าน 50 Hz ครบ 5 รอบ) ตัดค่าสูงสุด/ต่ำสุดด้านละ 25% ทิ้ง
 *  - ค่ากลางของ 5 รอบล่าสุด + เฉลี่ยแบบค่อยๆ ตาม ถ้าน้ำเปลี่ยนจริงกระโดดตามทันที
 *  - ชดเชยอุณหภูมิเป็นค่าที่ 25 °C (2% ต่อ °C)
 *  - ตั้งช่วงวัดให้ถูกทั้ง ESP32 core 2.x และ 3.x
 *
 * สูตร (DFRobot ผู้ผลิตบอร์ด TDS)
 *   V25 = V / (1 + 0.02 x (อุณหภูมิ - 25))
 *   TDS = (133.42 x V25^3 - 255.86 x V25^2 + 857.39 x V25) x 0.5 x K
 *   K = 1 คือค่าดิบ, คาลิเบรตแล้ว K = ค่าน้ำยา / ค่าที่วัดได้
 *
 * Serial Monitor 115200 (ไม่จำเป็นต้องใช้):  cal 707 / check 359 / reset / show
 *
 * ต่อสาย
 *   บอร์ด TDS  + -> 5V (หรือ 3V3)   - -> G   A -> S ของ D34
 *   หัววัดอุณหภูมิ NTC: 3V3 -> 4.7k -> D32, NTC ระหว่าง D32 กับ G (ไม่ได้ต่อ = ใช้ 25 °C)
 *   ปุ่มเขียว: ขั้วหนึ่ง -> S ของ D15, อีกขั้ว -> G
 *   ปุ่มแดง:  ขั้วหนึ่ง -> S ของ D4,  อีกขั้ว -> G   (ยังไม่ได้ต่อก็ใช้ได้: ใช้ปุ่มเขียวกดค้างแทน)
 *   LCD: SDA -> D21, SCL -> D22, VCC -> VIN, GND -> G
 * ไลบรารี: "LiquidCrystal I2C" (by Frank de Brabander)
 */

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Preferences.h>
#include <math.h>
#include <algorithm>

LiquidCrystal_I2C lcd(0x27, 20, 4);   // ถ้าจอไม่ขึ้นตัวหนังสือ ลองเปลี่ยน 0x27 เป็น 0x3F
const int PIN_TDS    = 34;            // ขา A ของบอร์ด TDS
const int PIN_TEMP   = 32;            // NTC (ถ้าไม่ได้ต่อ ใช้ 25 °C)
const int PIN_BUTTON = 15;            // ปุ่มเขียว
const int PIN_RED    = 4;             // ปุ่มแดง

// ---------- ค่าตั้ง ----------
const int   SAMPLES     = 256;        // อ่านกี่ครั้งต่อ 1 รอบ
const long  WINDOW_US   = 100000;     // กระจายการอ่านตลอด 100 ms (ไฟบ้าน 50 Hz ครบ 5 รอบ)
const int   TRIM        = SAMPLES / 4;  // ตัดทิ้งด้านละ 25%
const int   CYCLE_MS    = 200;        // วัดรอบละ 0.2 วินาที (5 ครั้งต่อวินาที)
const int   MED_N       = 5;          // ค่ากลางของ 5 รอบล่าสุด (ตัดค่ากระโดด)
const int   STAB_N      = 15;         // ดูความนิ่งย้อนหลัง 15 รอบ = 3 วินาที
const float STAB_PCT    = 0.02;       // นิ่ง = ต่างกันไม่เกิน 2%
const float STAB_MIN    = 2.0;        // หรือไม่เกิน 2 ppm (ตอนค่าน้อย)
const float SMOOTH      = 0.15;       // ความเร็วที่ค่าบนจอตามค่าจริง (น้อย = นิ่งแต่ช้า)
const float JUMP_PCT    = 0.05;       // ต่างเกิน 5% ติดกัน 3 รอบ = น้ำเปลี่ยนจริง กระโดดตามทันที
const long  MEASURE_MAX = 30000;      // กดวัดแล้วรอค่านิ่งได้นานสุด 30 วินาที
const float OVER_MV     = 2300;       // บอร์ด TDS ออกแรงดันได้สูงสุดประมาณ 2.3 V
const int   STD_N       = 25;         // คาลิเบรต/ตรวจ: เฉลี่ยตอนนิ่งอีก 25 รอบ = 5 วินาที
const float K_MIN = 0.4, K_MAX = 2.5; // ค่า K ที่ยอมรับได้ (เกินนี้ = น้ำยาหรือสายผิด)
const float PASS_PCT    = 5.0;        // Check: ผิดไม่เกิน 5% = PASS
const float FAIR_PCT    = 10.0;       // ไม่เกิน 10% = FAIR (ตามสเปกบอร์ด ±10%)
const unsigned long LONG_MS = 1500;   // กดค้างนานเท่านี้ = เปิดเมนู / เลือก

// ช่วงวัดของ ADC: ใช้ช่วงแรกที่ค่ายังไม่เกิน maxMv
struct AdcRange { adc_attenuation_t att; float maxMv; const char *name; };
const AdcRange RANGES[] = {
  {ADC_0db,    900, "0dB"},
  {ADC_2_5db, 1200, "2.5dB"},
  {ADC_6db,   1700, "6dB"},
  {ADC_11db,  3300, "11dB"},
};
const int RANGE_COUNT = 4;

// น้ำยามาตรฐาน (ppm แบบตัวคูณ 0.5)
struct StdSol { float ppm; const char *label; };
const StdSol SOLS[] = {
  {707, "707 KCl 1413uS"},     // 1413 µS/cm x 0.5
  {500, "500 NaCl 0.5g/L"},    // เกลือแกง 0.50 g / น้ำกลั่น 1 L
  {359, "359 KCl 1413 x1/2"},  // 1413 ผสมน้ำกลั่น 1:1 (ประมาณ 718 µS/cm)
};
const int SOL_COUNT = 3;
const char *MENU_ITEMS[] = {"Calibrate", "Check (verify)", "Reset to raw", "Exit"};

// ---------- ตัวแปร ----------
Preferences prefs;
float tdsK = 1.0, calRef = 0, calTemp = 25;   // calRef = 0 คือยังไม่คาลิเบรต
int   rangeIdx = 0;
bool  lowState = false, overState = false;
float lastMv = 0, lastMed = 0;
float tempF = NAN;                    // อุณหภูมิที่กรองแล้ว
bool  lastStable = false;

float recent[MED_N];   int recentCount = 0;
float medHist[STAB_N]; int medCount = 0;
float filt = NAN, shown = NAN;
int   jumpCount = 0;

enum Mode { M_LIVE, M_MENU, M_PICK, M_STD, M_CAL_DONE, M_CHECK_DONE, M_MESSAGE };
Mode  mode = M_LIVE;
int   menuPos = 0;
bool  stdIsCal = true;                // true = คาลิเบรต, false = ตรวจ
float stdRef = 0, stdSum = 0, stdMean = 0, pendingK = 1;
int   stdN = 0;
String msg[4];
unsigned long msgUntil = 0;

bool  measuring = false;
unsigned long measureStart = 0;
String resultText = "GREEN = measure";
String lcdCache[4];

volatile bool edgeGreen = false, edgeRed = false;   // จำว่ามีการกด (กดเร็วแค่ไหนก็ไม่หลุด)
void IRAM_ATTR onGreen() { edgeGreen = true; }
void IRAM_ATTR onRed()   { edgeRed = true; }

void lcdLine(int row, String s) {
  while (s.length() < 20) s += ' ';
  s = s.substring(0, 20);
  if (s == lcdCache[row]) return;     // เขียนเฉพาะแถวที่เปลี่ยน จอไม่กะพริบ
  lcdCache[row] = s;
  lcd.setCursor(0, row);
  lcd.print(s);
}

// ---------- อ่านเซนเซอร์ ----------
// ตั้งช่วงวัดของขา ให้ถูกทั้ง core 2.x และ 3.x
void useAtten(int pin, adc_attenuation_t att) {
  analogSetAttenuation(att);          // core 3.x: ตั้งการแปลงเป็น mV ให้ตรงช่วงวัด
  analogSetPinAttenuation(pin, att);  // core 2.x: ตั้งช่วงวัดของขานี้
  analogRead(pin);                    // ทิ้งค่าแรกหลังเปลี่ยนช่วง
}

// อ่าน TDS 1 ชุด ที่ช่วงวัดปัจจุบัน: คืน mV (เฉลี่ยแบบตัดหัวท้าย) + สัดส่วนค่าที่ติดล่าง/ติดบน
float sampleTds(float &zeroFrac, float &satFrac) {
  static int16_t buf[SAMPLES];
  int zeros = 0, sats = 0;
  useAtten(PIN_TDS, RANGES[rangeIdx].att);
  unsigned long t0 = micros();
  for (int i = 0; i < SAMPLES; i++) {
    while (micros() - t0 < (unsigned long)i * (WINDOW_US / SAMPLES)) { }
    int raw = analogRead(PIN_TDS);
    if (raw <= 0) zeros++;
    if (raw >= 4090) sats++;
    buf[i] = (int16_t)analogReadMilliVolts(PIN_TDS);
  }
  std::sort(buf, buf + SAMPLES);
  long sum = 0;
  for (int i = TRIM; i < SAMPLES - TRIM; i++) sum += buf[i];
  zeroFrac = zeros / (float)SAMPLES;
  satFrac = sats / (float)SAMPLES;
  return sum / (float)(SAMPLES - 2 * TRIM);
}

// อ่าน TDS เป็น mV โดยเลือกช่วงวัดให้เอง (ช่วงละเอียดที่สุดที่ค่ายังไม่เกิน)
float readTdsMv() {
  float mv = 0, zeroFrac = 0, satFrac = 0;
  for (int tries = 0; tries < 6; tries++) {
    mv = sampleTds(zeroFrac, satFrac);
    int next = rangeIdx;
    if ((satFrac > 0.01 || mv > RANGES[rangeIdx].maxMv) && rangeIdx < RANGE_COUNT - 1) next++;
    else if (rangeIdx > 0 && mv < 0.85 * RANGES[rangeIdx - 1].maxMv) next--;   // 0.85 = กันสลับไปมา
    if (next == rangeIdx) break;
    rangeIdx = next;
  }
  // ต่ำกว่าที่ ESP32 อ่านได้ (หัววัดอยู่ในอากาศ หรือน้ำบริสุทธิ์มาก)
  if (rangeIdx == 0 && zeroFrac > 0.3) lowState = true;
  else if (rangeIdx > 0 || zeroFrac < 0.1) lowState = false;
  // เกินที่บอร์ด TDS วัดได้
  if (mv > OVER_MV) overState = true;
  else if (mv < OVER_MV - 50) overState = false;
  return mv;
}

// อุณหภูมิน้ำ (°C) หรือ NAN ถ้าไม่ได้ต่อ NTC
float readTemp() {
  useAtten(PIN_TEMP, ADC_11db);
  long sum = 0;
  for (int i = 0; i < 64; i++) sum += analogReadMilliVolts(PIN_TEMP);
  float mv = sum / 64.0;
  if (mv > 3000 || mv < 100) return NAN;
  float r = 4700.0 * mv / (3300.0 - mv);
  float t = 1.0 / (1.0 / 298.15 + log(r / 10000.0) / 3950.0) - 273.15;
  return (t < 0 || t > 60) ? NAN : t;
}

float tempUse() { return isnan(tempF) ? 25.0 : tempF; }

// แรงดัน (mV) -> TDS (ppm) สูตร DFRobot + ชดเชยอุณหภูมิ
float mvToPpm(float mv, float tempC) {
  float v = (mv / 1000.0) / (1.0 + 0.02 * (tempC - 25.0));
  float tds = (133.42 * v * v * v - 255.86 * v * v + 857.39 * v) * 0.5 * tdsK;
  return tds < 0 ? 0 : tds;
}

// ---------- ตัวกรอง ----------
void resetFilter() {
  recentCount = medCount = jumpCount = 0;
  filt = shown = NAN;
}

float medianRecent() {
  int n = recentCount < MED_N ? recentCount : MED_N;
  float tmp[MED_N];
  for (int i = 0; i < n; i++) tmp[i] = recent[i];
  std::sort(tmp, tmp + n);
  return (n % 2) ? tmp[n / 2] : (tmp[n / 2 - 1] + tmp[n / 2]) / 2;
}

void addReading(float ppm) {
  recent[recentCount % MED_N] = ppm;
  recentCount++;
  float m = medianRecent();
  lastMed = m;
  medHist[medCount % STAB_N] = m;
  medCount++;

  if (isnan(filt)) {
    filt = m;
  } else if (fabs(m - filt) > max(STAB_MIN * 2, JUMP_PCT * filt)) {
    if (++jumpCount >= 3) { filt = m; jumpCount = 0; }   // น้ำเปลี่ยนจริง กระโดดตาม
  } else {
    jumpCount = 0;
    filt += SMOOTH * (m - filt);
  }
  // ตัวเลขบนจอเปลี่ยนเมื่อค่าเปลี่ยนจริง (ไม่กะพริบหลักสุดท้าย)
  if (isnan(shown) || fabs(filt - shown) >= max(0.6f, 0.004f * filt)) shown = filt;
}

// นิ่ง = ค่า 3 วินาทีล่าสุดต่างกันไม่เกิน 2% (หรือ 2 ppm)
bool isStable(float &mean) {
  if (medCount < STAB_N) return false;
  float lo = 1e9, hi = -1e9, sum = 0;
  for (int i = 0; i < STAB_N; i++) {
    lo = min(lo, medHist[i]);
    hi = max(hi, medHist[i]);
    sum += medHist[i];
  }
  mean = sum / STAB_N;
  return (hi - lo) <= max(STAB_MIN, STAB_PCT * mean);
}

String lowText()  { return "<" + String((int)(ceil(mvToPpm(lastMv, tempUse()) / 5.0) * 5)) + " ppm"; }
String overText() { return ">" + String((int)(floor(mvToPpm(OVER_MV, tempUse()) / 10.0) * 10)) + " ppm"; }
String ppmText()  {
  if (lowState) return lowText();
  if (overState) return overText();
  if (isnan(shown)) return "---";
  return String(shown, 0) + " ppm";
}
String tempText() { return isnan(tempF) ? String("25 set") : String(tempF, 1) + "C"; }

// ---------- คาลิเบรต / ตรวจ ----------
void showMessage(String a, String b, String c, String d, unsigned long ms) {
  msg[0] = a; msg[1] = b; msg[2] = c; msg[3] = d;
  msgUntil = millis() + ms;
  mode = M_MESSAGE;
}

void printCalInfo() {
  if (calRef > 0)
    Serial.printf("คาลิเบรตแล้ว: K = %.4f (น้ำยา %.0f ppm ที่ %.1f C)\n", tdsK, calRef, calTemp);
  else
    Serial.println("ยังไม่คาลิเบรต (ค่าดิบ K = 1)");
}

void startStd(bool isCal, float ref) {
  stdIsCal = isCal;
  stdRef = ref;
  stdSum = 0;
  stdN = 0;
  measuring = false;
  resetFilter();
  mode = M_STD;
  Serial.printf("%s กับน้ำยา %.0f ppm: จุ่มหัววัด แล้ววางนิ่งๆ\n", isCal ? "คาลิเบรต" : "ตรวจ", ref);
  if (isnan(tempF)) Serial.println("  ไม่พบหัววัดอุณหภูมิ: ใช้น้ำยาที่ประมาณ 25 C");
}

void finishStd() {
  stdMean = stdSum / stdN;
  if (stdIsCal) {
    pendingK = tdsK * stdRef / stdMean;
    Serial.printf("วัดได้ %.1f ppm, น้ำยา %.0f ppm, K ใหม่ = %.4f (เดิม %.4f)\n", stdMean, stdRef, pendingK, tdsK);
    if (pendingK < K_MIN || pendingK > K_MAX) {
      Serial.println("K ผิดปกติ ไม่บันทึก: ตรวจน้ำยา การต่อสาย และหัววัด แล้วลองใหม่");
      showMessage("K out of range!", "K = " + String(pendingK, 3), "Check solution", "and wiring", 5000);
      return;
    }
    Serial.println("กดปุ่มเขียว 1 ครั้ง (หรือพิมพ์ y) = บันทึก   |   ปุ่มแดง (หรือพิมพ์ n) = ยกเลิก");
    mode = M_CAL_DONE;
  } else {
    float err = (stdMean - stdRef) / stdRef * 100.0;
    const char *grade = fabs(err) <= PASS_PCT ? "PASS" : (fabs(err) <= FAIR_PCT ? "FAIR" : "FAIL");
    Serial.printf("ตรวจ: วัดได้ %.1f ppm, น้ำยา %.0f ppm, ผิด %+.1f%% -> %s (%.1f C)\n",
                  stdMean, stdRef, err, grade, tempUse());
    mode = M_CHECK_DONE;
  }
}

void saveCal() {
  tdsK = pendingK;
  calRef = stdRef;
  calTemp = tempUse();
  prefs.putFloat("k", tdsK);
  prefs.putFloat("kref", calRef);
  prefs.putFloat("ktemp", calTemp);
  resetFilter();
  printCalInfo();
  Serial.println("ต่อไป: ตรวจด้วยน้ำยาอีกค่า (เมนู Check)");
  showMessage("Calibrated! Saved", "K = " + String(tdsK, 4), "Next: menu > Check", "with other solution", 4000);
}

void resetCal() {
  tdsK = 1.0;
  calRef = 0;
  prefs.remove("k");
  prefs.remove("kref");
  prefs.remove("ktemp");
  resetFilter();
  Serial.println("ลบค่าคาลิเบรตแล้ว กลับเป็นค่าดิบ (K = 1)");
  showMessage("Reset done", "Raw values (K = 1)", "", "", 2500);
}

// ---------- ปุ่ม: แยกกด 1 ครั้ง / กดค้าง ----------
enum BtnEvent { BTN_NONE, BTN_SHORT, BTN_LONG };

struct Button {
  int pin;
  volatile bool *edge;
  bool down, longSent;
  unsigned long downMs, lastEventMs;
};
Button green = {PIN_BUTTON, &edgeGreen, false, false, 0, 0};
Button red   = {PIN_RED,    &edgeRed,   false, false, 0, 0};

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

void handleButton(BtnEvent ev) {
  switch (mode) {
    case M_LIVE:
      if (ev == BTN_SHORT) {
        measuring = true;
        measureStart = millis();
        medCount = 0;                 // นับความนิ่งใหม่ตั้งแต่ตอนกด
        Serial.println("เริ่มวัด... รอค่านิ่ง");
      } else {
        measuring = false;
        mode = M_MENU;
        menuPos = 0;
      }
      break;
    case M_MENU:
      if (ev == BTN_SHORT) menuPos = (menuPos + 1) % 4;
      else if (menuPos <= 1) { stdIsCal = (menuPos == 0); mode = M_PICK; menuPos = 0; }
      else if (menuPos == 2) resetCal();
      else mode = M_LIVE;
      break;
    case M_PICK:
      if (ev == BTN_SHORT) menuPos = (menuPos + 1) % (SOL_COUNT + 1);
      else if (menuPos < SOL_COUNT) startStd(stdIsCal, SOLS[menuPos].ppm);
      else { mode = M_MENU; menuPos = stdIsCal ? 0 : 1; }
      break;
    case M_STD:
      if (ev == BTN_LONG) { mode = M_LIVE; Serial.println("ยกเลิก"); }
      break;
    case M_CAL_DONE:
      if (ev == BTN_SHORT) saveCal();
      else { mode = M_LIVE; Serial.println("ยกเลิก ไม่บันทึก"); }
      break;
    case M_CHECK_DONE:
    case M_MESSAGE:
      mode = M_LIVE;
      break;
  }
}

// ปุ่มแดง = หยุด / ยกเลิก / ย้อนกลับ
void handleRed() {
  switch (mode) {
    case M_LIVE:
      if (measuring) {
        measuring = false;
        resultText = "Stopped";
        Serial.println("หยุดวัด");
      } else {
        resultText = "GREEN = measure";   // ล้างผลที่ค้างไว้
      }
      break;
    case M_PICK:
      mode = M_MENU;
      menuPos = stdIsCal ? 0 : 1;
      break;
    case M_STD:
      mode = M_LIVE;
      Serial.println("ยกเลิก");
      break;
    case M_CAL_DONE:
      mode = M_LIVE;
      Serial.println("ยกเลิก ไม่บันทึก");
      break;
    case M_MENU:
    case M_CHECK_DONE:
    case M_MESSAGE:
      mode = M_LIVE;
      break;
  }
}

// ---------- Serial (ไม่จำเป็นต้องใช้) ----------
void handleSerial() {
  if (!Serial.available()) return;
  String s = Serial.readStringUntil('\n');
  s.trim();
  s.toLowerCase();
  if (s.length() == 0) return;
  if (mode == M_CAL_DONE && (s == "y" || s == "save")) { saveCal(); return; }
  if (mode == M_CAL_DONE && s == "n") { mode = M_LIVE; Serial.println("ยกเลิก ไม่บันทึก"); return; }
  if (s.startsWith("cal") || s.startsWith("check")) {
    bool isCal = s.startsWith("cal");
    float ref = s.substring(isCal ? 3 : 5).toFloat();
    if (ref < 40 || ref > 1000) { Serial.println("ใส่ค่าน้ำยา 40-1000 ppm เช่น  cal 707  หรือ  check 359"); return; }
    startStd(isCal, ref);
  } else if (s == "reset") {
    resetCal();
  } else {
    printCalInfo();
    Serial.println("คำสั่ง: cal <ppm> = คาลิเบรต | check <ppm> = ตรวจ | reset = กลับค่าดิบ | show");
  }
}

// ---------- จอ ----------
void drawLcd() {
  switch (mode) {
    case M_LIVE:
      lcdLine(0, String(calRef > 0 ? "TDS(cal)" : "TDS(raw)") + "  T:" + tempText());
      lcdLine(1, "TDS : " + ppmText());
      if (measuring)       lcdLine(2, "Measuring... " + String((millis() - measureStart) / 1000) + "s");
      else if (lowState)   lcdLine(2, "Too low / in air");
      else if (overState)  lcdLine(2, "Over range");
      else if (lastStable) lcdLine(2, "Stable");
      else                 lcdLine(2, "Settling...");
      lcdLine(3, measuring ? String("RED = stop") : resultText);
      break;
    case M_MENU:
      for (int i = 0; i < 4; i++) lcdLine(i, String(i == menuPos ? "> " : "  ") + MENU_ITEMS[i]);
      break;
    case M_PICK:
      for (int i = 0; i < 4; i++)
        lcdLine(i, String(i == menuPos ? "> " : "  ") + (i < SOL_COUNT ? SOLS[i].label : "Back"));
      break;
    case M_STD:
      lcdLine(0, String(stdIsCal ? "CAL " : "CHECK ") + String(stdRef, 0) + "  T:" + tempText());
      lcdLine(1, "Now : " + ppmText());
      if (lowState)        lcdLine(2, "Dip probe in std");
      else if (overState)  lcdLine(2, "Over range");
      else if (stdN > 0)   lcdLine(2, "Averaging " + String((stdN + 4) / 5) + "/5s");
      else                 lcdLine(2, "Settling...");
      lcdLine(3, "RED = cancel");
      break;
    case M_CAL_DONE:
      lcdLine(0, "Read : " + String(stdMean, 1) + " ppm");
      lcdLine(1, "Std  : " + String(stdRef, 0) + " ppm");
      lcdLine(2, "New K: " + String(pendingK, 4));
      lcdLine(3, "GREEN=save  RED=no");
      break;
    case M_CHECK_DONE: {
      float err = (stdMean - stdRef) / stdRef * 100.0;
      const char *grade = fabs(err) <= PASS_PCT ? "PASS" : (fabs(err) <= FAIR_PCT ? "FAIR" : "FAIL");
      lcdLine(0, "Read : " + String(stdMean, 1) + " ppm");
      lcdLine(1, "Std  : " + String(stdRef, 0) + " ppm");
      lcdLine(2, "Error: " + String(err >= 0 ? "+" : "") + String(err, 1) + "% " + grade);
      lcdLine(3, "GREEN/RED = back");
      break;
    }
    case M_MESSAGE:
      for (int i = 0; i < 4; i++) lcdLine(i, msg[i]);
      break;
  }
}

// ---------- วัด 1 รอบ (ทุก 0.2 วินาที) ----------
void measureCycle() {
  // อุณหภูมิ (กรองให้นิ่ง)
  float t = readTemp();
  if (isnan(t)) tempF = NAN;
  else tempF = isnan(tempF) ? t : tempF + 0.1 * (t - tempF);

  // TDS
  lastMv = readTdsMv();
  if (lowState || overState) resetFilter();
  else addReading(mvToPpm(lastMv, tempUse()));

  float mean = 0;
  lastStable = !lowState && !overState && isStable(mean);

  // กดวัด 1 ครั้ง: รอจนนิ่ง แล้วค้างผล
  if (mode == M_LIVE && measuring) {
    unsigned long el = millis() - measureStart;
    bool outOfRange = (lowState || overState) && el >= 3000;
    if (lastStable || outOfRange || el >= (unsigned long)MEASURE_MAX) {
      measuring = false;
      if (lowState)        resultText = "Result: " + lowText();
      else if (overState)  resultText = "Result: " + overText();
      else if (lastStable) resultText = "Result: " + String(mean, 0) + " ppm";
      else                 resultText = "Result: " + String(isnan(filt) ? 0 : filt, 0) + " ppm *";
      Serial.printf("ผลวัด: %s  (%s, %.1f วินาที, %.1f C)\n", resultText.substring(8).c_str(),
                    lastStable || outOfRange ? "นิ่ง" : "ไม่นิ่งภายใน 30 วินาที", el / 1000.0, tempUse());
    }
  }

  // คาลิเบรต/ตรวจ: รอนิ่ง แล้วเฉลี่ยต่ออีก 5 วินาที (ถ้าไม่นิ่งระหว่างนั้น เริ่มนับใหม่)
  if (mode == M_STD) {
    if (!lastStable) { stdSum = 0; stdN = 0; }
    else { stdSum += lastMed; stdN++; }
    if (stdN >= STD_N) finishStd();
  }

  if (mode == M_MESSAGE && (long)(millis() - msgUntil) >= 0) mode = M_LIVE;
}

void setup() {
  Serial.begin(115200);
  Serial.setTimeout(50);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  pinMode(PIN_RED, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_BUTTON), onGreen, FALLING);
  attachInterrupt(digitalPinToInterrupt(PIN_RED), onRed, FALLING);
  analogReadResolution(12);
  analogRead(PIN_TDS);                // เปิดใช้ขาอนาล็อกก่อนตั้งช่วงวัด
  analogRead(PIN_TEMP);

  prefs.begin("tdsppm", false);
  tdsK = prefs.getFloat("k", 1.0);
  calRef = prefs.getFloat("kref", 0);
  calTemp = prefs.getFloat("ktemp", 25);
  if (tdsK < K_MIN || tdsK > K_MAX) { tdsK = 1.0; calRef = 0; }
  if (calRef <= 0) tdsK = 1.0;

  Wire.begin(21, 22);
  lcd.init();
  lcd.backlight();

#ifdef ESP_ARDUINO_VERSION_MAJOR
  Serial.printf("\nESP32 core %d.%d.%d\n", ESP_ARDUINO_VERSION_MAJOR, ESP_ARDUINO_VERSION_MINOR, ESP_ARDUINO_VERSION_PATCH);
#endif
  printCalInfo();
  Serial.println("ปุ่มเขียว: กด 1 ครั้ง = วัด | กดค้าง = เมนู (Calibrate / Check / Reset)");
  Serial.println("ปุ่มแดง: หยุดวัด / ยกเลิก / ย้อนกลับ");
  if (calRef > 0) showMessage("TDS meter (ppm)", "Calibrated K=" + String(tdsK, 3),
                              "Std " + String(calRef, 0) + " ppm", "Hold GREEN = menu", 3000);
  else            showMessage("TDS meter (ppm)", "Not calibrated (raw)",
                              "Hold GREEN = menu", "to calibrate", 3000);
  drawLcd();
}

void loop() {
  static unsigned long nextCycle = 0, nextPrint = 0;

  BtnEvent ev = pollButton(green);
  if (ev != BTN_NONE) {
    handleButton(ev);
    drawLcd();                        // ตอบสนองปุ่มทันที
  }
  if (pollButton(red) != BTN_NONE) {  // ปุ่มแดง กดสั้นหรือค้างก็ได้
    handleRed();
    drawLcd();
  }
  handleSerial();
  if ((long)(millis() - nextCycle) < 0) return;
  nextCycle = millis() + CYCLE_MS;

  measureCycle();
  drawLcd();

  // Serial ทุก 1 วินาที
  if ((mode == M_LIVE || mode == M_STD) && (long)(millis() - nextPrint) >= 0) {
    nextPrint = millis() + 1000;
    Serial.printf("TDS: %-10s %-9s T: %s   (A: %.1f mV, %s, K=%.4f)\n", ppmText().c_str(),
                  lastStable ? "Stable" : "Settling", tempText().c_str(), lastMv,
                  RANGES[rangeIdx].name, tdsK);
  }
}
