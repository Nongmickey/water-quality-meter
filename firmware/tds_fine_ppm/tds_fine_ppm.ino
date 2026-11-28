/*
 * วัด TDS แบบละเอียด แสดงเป็น ppm (ต่อยอดจาก tds_fine)
 *
 * - อ่านแรงดันด้วยช่วงวัดละเอียด (0 dB อ่านได้ 0 ถึงประมาณ 950 mV) เฉลี่ย 256 ครั้ง
 *   ถ้าเกินช่วงละเอียด สลับไปช่วงกว้าง (11 dB อ่านได้ถึงประมาณ 3100 mV) ให้เอง
 * - แปลงเป็น ppm ด้วยสูตรของ DFRobot (ผู้ผลิตบอร์ด TDS) และชดเชยอุณหภูมิเป็นค่าที่ 25 °C
 *     V25 = V / (1 + 0.02 x (อุณหภูมิ - 25))
 *     TDS = (133.42 x V25^3 - 255.86 x V25^2 + 857.39 x V25) x 0.5
 *   ค่าดิบ ยังไม่คาลิเบรต (K = 1)
 * - ค่าวิ่งทุก 1 วินาที · กดปุ่มเขียว = วัดเฉลี่ย 10 วินาที
 *
 * ต่อสาย
 *   บอร์ด TDS  + -> 5V (หรือ 3V3)   - -> G   A -> S ของ D34
 *   หัววัดอุณหภูมิ NTC (ถ้ามี): 3V3 -> 4.7k -> D32, NTC ระหว่าง D32 กับ G (ไม่ได้ต่อ = ใช้ 25 °C)
 *   ปุ่มเขียว: ขั้ว 23 -> S ของ D15, ขั้ว 24 -> G
 *   LCD: SDA -> D21, SCL -> D22, VCC -> VIN, GND -> G
 * ไลบรารี: "LiquidCrystal I2C" (by Frank de Brabander)
 */

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <math.h>

LiquidCrystal_I2C lcd(0x27, 20, 4);   // ถ้าจอไม่ขึ้นตัวหนังสือ ลองเปลี่ยน 0x27 เป็น 0x3F
const int   PIN_TDS    = 34;          // ขา A ของบอร์ด TDS
const int   PIN_TEMP   = 32;          // NTC (ถ้าไม่ได้ต่อ ใช้ 25 °C)
const int   PIN_BUTTON = 15;
const float TDS_K      = 1.0;         // ค่าดิบ ยังไม่คาลิเบรต (ภายหลัง: K = ค่าจริง / ค่าที่วัดได้)

String avgText = "GREEN = avg 10s";

void lcdLine(int row, String s) {
  while (s.length() < 20) s += ' ';
  lcd.setCursor(0, row);
  lcd.print(s.substring(0, 20));
}

// อ่านแรงดัน TDS แบบละเอียด: คืน mV และบอกว่าใช้ช่วงไหน
// detect = false ถ้าค่าต่ำจนอ่านไม่ได้ (หัววัดอยู่ในอากาศ หรือน้ำบริสุทธิ์มาก)
float readTdsMv(bool &wide, bool &detect) {
  analogSetPinAttenuation(PIN_TDS, ADC_0db);    // ช่วงละเอียด
  analogRead(PIN_TDS);                           // ทิ้งค่าแรกหลังเปลี่ยนช่วงวัด
  long raw = 0, mv = 0;
  for (int i = 0; i < 256; i++) {
    raw += analogRead(PIN_TDS);
    mv += analogReadMilliVolts(PIN_TDS);
  }
  wide = raw / 256 > 4000;
  detect = raw / 256.0 >= 1.0;
  if (!wide) return mv / 256.0;

  analogSetPinAttenuation(PIN_TDS, ADC_11db);   // เกินช่วงละเอียด -> ช่วงกว้าง
  analogReadMilliVolts(PIN_TDS);
  mv = 0;
  for (int i = 0; i < 64; i++) mv += analogReadMilliVolts(PIN_TDS);
  return mv / 64.0;
}

// อุณหภูมิน้ำ (°C) หรือ NAN ถ้าไม่ได้ต่อ NTC
float readTemp() {
  long sum = 0;
  for (int i = 0; i < 16; i++) sum += analogReadMilliVolts(PIN_TEMP);
  float mv = sum / 16.0;
  if (mv > 3000 || mv < 100) return NAN;
  float r = 4700.0 * mv / (3300.0 - mv);
  float t = 1.0 / (1.0 / 298.15 + log(r / 10000.0) / 3950.0) - 273.15;
  return (t < 0 || t > 60) ? NAN : t;
}

// แรงดัน (mV) -> TDS (ppm) สูตร DFRobot + ชดเชยอุณหภูมิ
float mvToPpm(float mv, float tempC) {
  float v = (mv / 1000.0) / (1.0 + 0.02 * (tempC - 25.0));
  float tds = (133.42 * v * v * v - 255.86 * v * v + 857.39 * v) * 0.5 * TDS_K;
  return tds < 0 ? 0 : tds;
}

// วัด 1 ครั้ง: คืน ppm (0 ถ้าอ่านไม่ได้)
float measure(float &mv, bool &wide, bool &detect, float &t) {
  t = readTemp();
  mv = readTdsMv(wide, detect);
  return detect ? mvToPpm(mv, isnan(t) ? 25.0 : t) : 0;
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  analogReadResolution(12);
  Wire.begin(21, 22);
  lcd.init();
  lcd.backlight();
  lcdLine(3, avgText);
}

void loop() {
  static unsigned long next = 0;

  // กดปุ่มเขียว = วัดเฉลี่ย 10 วินาที
  if (digitalRead(PIN_BUTTON) == LOW) {
    while (digitalRead(PIN_BUTTON) == LOW) delay(10);
    float sum = 0;
    for (int i = 0; i < 10; i++) {
      lcdLine(3, "Measuring... " + String(10 - i) + "s");
      float mv, t;
      bool wide, detect;
      sum += measure(mv, wide, detect, t);
      delay(900);
    }
    avgText = "AVG10s: " + String(sum / 10, 0) + " ppm";
    lcdLine(3, avgText);
    Serial.printf("เฉลี่ย 10 วินาที: %.0f ppm\n", sum / 10);
    next = millis() + 1000;
  }

  if (millis() >= next) {
    next = millis() + 1000;
    float mv, t;
    bool wide, detect;
    float ppm = measure(mv, wide, detect, t);

    lcdLine(0, "TDS ppm  T:" + (isnan(t) ? String("25(set)") : String(t, 1) + "C"));
    lcdLine(1, "TDS : " + (detect ? String(ppm, 0) + " ppm" : String("0 (no signal)")));
    lcdLine(2, "mV  : " + String(mv, 1) + (wide ? " wide" : " fine"));
    Serial.printf("TDS=%.0f ppm  mV=%.1f (%s)  T=%s\n", ppm, mv, wide ? "wide" : "fine",
                  isnan(t) ? "25(set)" : String(t, 1).c_str());
  }
  delay(10);
}
