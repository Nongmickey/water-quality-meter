/*
 * วัด TDS (ppm) แบบละเอียดและนิ่ง — บอร์ด TDS Meter V1.0 ต่อ ESP32
 *
 * สิ่งที่ทำให้ค่าละเอียดและนิ่ง
 *  1. เลือกช่วงวัดของ ADC ให้เอง 4 ช่วง (0 / 2.5 / 6 / 11 dB) ใช้ช่วงที่ละเอียดที่สุดที่ค่ายังไม่เกิน
 *     วัดได้ตั้งแต่ประมาณ 35 ppm ถึงประมาณ 1100 ppm (ขีดจำกัดของบอร์ด TDS เอง)
 *  2. อ่าน 256 ครั้ง กระจายตลอด 100 มิลลิวินาที (= ไฟบ้าน 50 Hz ครบ 5 รอบ สัญญาณรบกวนหักล้างกันเอง)
 *     แล้วตัดค่าต่ำสุด 25% และสูงสุด 25% ทิ้ง เฉลี่ยเฉพาะตรงกลาง (ค่าที่กระโดดผิดปกติไม่มีผล)
 *  3. กรองซ้ำ: ค่ากลางของ 5 รอบล่าสุด แล้วเฉลี่ยแบบค่อยๆ ตาม ถ้าน้ำเปลี่ยนจริงจะกระโดดตามทันที
 *  4. ตัวเลขบนจอเปลี่ยนเมื่อค่าเปลี่ยนจริงเท่านั้น (ไม่กะพริบหลักสุดท้าย)
 *  5. ชดเชยอุณหภูมิเป็นค่าที่ 25 °C (อุณหภูมิกรองให้นิ่งด้วย)
 *  6. บอก "Stable" เมื่อค่า 3 วินาทีล่าสุดต่างกันไม่เกิน 2% (หรือ 2 ppm)
 *  7. กดปุ่มเขียว = วัด 1 ครั้ง: รอจนค่านิ่งเอง แล้วค้างผลไว้แถวล่าง (เกิน 30 วินาที = ใช้ค่าล่าสุด มี * ต่อท้าย)
 *  8. ตั้งช่วงวัดให้ถูกทั้ง ESP32 core 2.x และ 3.x (core 3.x ต้องตั้งแบบรวม ไม่งั้นแปลง mV ผิด)
 *
 * สูตร (DFRobot ผู้ผลิตบอร์ด TDS)
 *   V25 = V / (1 + 0.02 x (อุณหภูมิ - 25))
 *   TDS = (133.42 x V25^3 - 255.86 x V25^2 + 857.39 x V25) x 0.5 x K
 *   K = 1 คือค่าดิบ ยังไม่คาลิเบรต
 *
 * คาลิเบรต (ไม่บังคับ) ผ่าน Serial Monitor 115200 ตั้งส่งท้ายบรรทัดเป็น "New Line"
 *   จุ่มน้ำที่รู้ค่า รอจนจอขึ้น Stable แล้วพิมพ์  cal 500   (500 = ค่าจริงของน้ำนั้น ppm)
 *   พิมพ์  reset  = กลับเป็นค่าดิบ (K = 1)
 *
 * ต่อสาย
 *   บอร์ด TDS  + -> 5V (หรือ 3V3)   - -> G   A -> S ของ D34
 *   หัววัดอุณหภูมิ NTC (ถ้ามี): 3V3 -> 4.7k -> D32, NTC ระหว่าง D32 กับ G (ไม่ได้ต่อ = ใช้ 25 °C)
 *   ปุ่มเขียว: ขั้วหนึ่ง -> S ของ D15, อีกขั้ว -> G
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
const int PIN_BUTTON = 15;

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

// ช่วงวัดของ ADC: ใช้ช่วงแรกที่ค่ายังไม่เกิน maxMv
struct AdcRange { adc_attenuation_t att; float maxMv; const char *name; };
const AdcRange RANGES[] = {
  {ADC_0db,    900, "0dB"},
  {ADC_2_5db, 1200, "2.5dB"},
  {ADC_6db,   1700, "6dB"},
  {ADC_11db,  3300, "11dB"},
};
const int RANGE_COUNT = 4;

// ---------- ตัวแปร ----------
Preferences prefs;
float tdsK = 1.0;
int   rangeIdx = 0;
bool  lowState = false, overState = false;
float lastMv = 0;
float tempF = NAN;                    // อุณหภูมิที่กรองแล้ว

float recent[MED_N];   int recentCount = 0;
float medHist[STAB_N]; int medCount = 0;
float filt = NAN, shown = NAN;
int   jumpCount = 0;

volatile bool buttonFlag = false;
unsigned long lastPressMs = 0;
bool  measuring = false;
unsigned long measureStart = 0;
String resultText = "GREEN = measure";
String lcdCache[4];

void IRAM_ATTR onButton() { buttonFlag = true; }

void lcdLine(int row, String s) {
  while (s.length() < 20) s += ' ';
  s = s.substring(0, 20);
  if (s == lcdCache[row]) return;     // เขียนเฉพาะแถวที่เปลี่ยน จอไม่กะพริบ
  lcdCache[row] = s;
  lcd.setCursor(0, row);
  lcd.print(s);
}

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
    buf[i] = analogReadMilliVolts(PIN_TDS);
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

// ---------- คาลิเบรตผ่าน Serial ----------
void handleSerial() {
  if (!Serial.available()) return;
  String s = Serial.readStringUntil('\n');
  s.trim();
  s.toLowerCase();
  if (s.length() == 0) return;
  float mean;
  if (s.startsWith("cal")) {
    float ref = s.substring(3).toFloat();
    if (ref <= 0) { Serial.println("พิมพ์ค่าจริงต่อท้าย เช่น  cal 500"); return; }
    if (lowState || overState || !isStable(mean) || mean <= 0) {
      Serial.println("ค่ายังไม่นิ่ง (หรืออยู่นอกช่วงวัด) รอจนจอขึ้น Stable แล้วพิมพ์ใหม่");
      return;
    }
    tdsK *= ref / mean;
    prefs.putFloat("k", tdsK);
    resetFilter();
    Serial.printf("คาลิเบรตแล้ว: วัดได้ %.1f ppm -> ค่าจริง %.1f ppm  K = %.4f\n", mean, ref, tdsK);
  } else if (s == "reset") {
    tdsK = 1.0;
    prefs.remove("k");
    resetFilter();
    Serial.println("กลับเป็นค่าดิบ (K = 1)");
  } else {
    Serial.printf("K = %.4f %s\n", tdsK, tdsK == 1.0 ? "(ค่าดิบ ยังไม่คาลิเบรต)" : "(คาลิเบรตแล้ว)");
    Serial.println("คำสั่ง:  cal <ค่าจริง ppm>  = คาลิเบรต   |   reset = กลับเป็นค่าดิบ");
  }
}

void setup() {
  Serial.begin(115200);
  Serial.setTimeout(50);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_BUTTON), onButton, FALLING);
  analogReadResolution(12);
  analogRead(PIN_TDS);                // เปิดใช้ขาอนาล็อกก่อนตั้งช่วงวัด
  analogRead(PIN_TEMP);

  prefs.begin("tdsppm", false);
  tdsK = prefs.getFloat("k", 1.0);
  if (tdsK < 0.3 || tdsK > 3.0) tdsK = 1.0;

  Wire.begin(21, 22);
  lcd.init();
  lcd.backlight();

#ifdef ESP_ARDUINO_VERSION_MAJOR
  Serial.printf("\nESP32 core %d.%d.%d\n", ESP_ARDUINO_VERSION_MAJOR, ESP_ARDUINO_VERSION_MINOR, ESP_ARDUINO_VERSION_PATCH);
#endif
  Serial.printf("TDS ppm  K = %.4f %s\n", tdsK, tdsK == 1.0 ? "(ค่าดิบ ยังไม่คาลิเบรต)" : "(คาลิเบรตแล้ว)");
  Serial.println("กดปุ่มเขียว = วัด (รอค่านิ่งเอง)   |   Serial: cal <ppm> / reset");
}

void loop() {
  static unsigned long nextCycle = 0, nextPrint = 0;
  if ((long)(millis() - nextCycle) < 0) { handleSerial(); return; }
  nextCycle = millis() + CYCLE_MS;

  // ปุ่มเขียว = เริ่มวัด (กันปุ่มเด้ง 0.5 วินาที)
  if (buttonFlag) {
    buttonFlag = false;
    if (millis() - lastPressMs > 500) {
      lastPressMs = millis();
      measuring = true;
      measureStart = millis();
      medCount = 0;                   // นับความนิ่งใหม่ตั้งแต่ตอนกด
      Serial.println("เริ่มวัด... รอค่านิ่ง");
    }
  }

  // อุณหภูมิ (กรองให้นิ่ง)
  float t = readTemp();
  if (isnan(t)) tempF = NAN;
  else tempF = isnan(tempF) ? t : tempF + 0.1 * (t - tempF);

  // TDS
  lastMv = readTdsMv();
  if (lowState || overState) resetFilter();
  else addReading(mvToPpm(lastMv, tempUse()));

  float mean = 0;
  bool stable = !lowState && !overState && isStable(mean);

  // วัดด้วยปุ่ม: รอจนนิ่ง แล้วค้างผล
  if (measuring) {
    unsigned long el = millis() - measureStart;
    bool outOfRange = (lowState || overState) && el >= 3000;
    if (stable || outOfRange || el >= (unsigned long)MEASURE_MAX) {
      measuring = false;
      if (lowState)       resultText = "Result: " + lowText();
      else if (overState) resultText = "Result: " + overText();
      else if (stable)    resultText = "Result: " + String(mean, 0) + " ppm";
      else                resultText = "Result: " + String(isnan(filt) ? 0 : filt, 0) + " ppm *";
      Serial.printf("ผลวัด: %s  (%s, %.1f วินาที, %.1f C)\n", resultText.substring(8).c_str(),
                    stable || outOfRange ? "นิ่ง" : "ไม่นิ่งภายใน 30 วินาที", el / 1000.0, tempUse());
    }
  }

  // จอ
  lcdLine(0, "TDS Meter  T:" + (isnan(tempF) ? String("25 set") : String(tempF, 1) + "C"));
  lcdLine(1, "TDS : " + ppmText());
  if (measuring)      lcdLine(2, "Measuring... " + String((millis() - measureStart) / 1000) + "s");
  else if (lowState)  lcdLine(2, "Too low / in air");
  else if (overState) lcdLine(2, "Over range");
  else if (stable)    lcdLine(2, "Stable");
  else                lcdLine(2, "Settling...");
  lcdLine(3, resultText);

  // Serial ทุก 1 วินาที
  if ((long)(millis() - nextPrint) >= 0) {
    nextPrint = millis() + 1000;
    Serial.printf("TDS: %-10s %-9s T: %s   (A: %.1f mV, %s)\n", ppmText().c_str(),
                  stable ? "Stable" : "Settling", isnan(tempF) ? "25 set" : String(tempF, 1).c_str(),
                  lastMv, RANGES[rangeIdx].name);
  }
}
