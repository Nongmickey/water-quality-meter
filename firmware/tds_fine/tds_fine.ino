/*
 * วัด TDS แบบละเอียด: ดูว่าค่าขยับไหมเวลาจุ่มน้ำ (ไม่มีสูตรแปลงเป็น ppm)
 *
 * - อ่านค่าดิบ 0-4095 เฉลี่ย 256 ครั้ง ด้วยช่วงวัดละเอียด (0 dB อ่านได้ 0 ถึงประมาณ 950 mV)
 *   ละเอียดกว่าปกติประมาณ 3 เท่า เห็นการขยับเล็กๆ ได้
 * - ถ้าค่าเกินช่วงละเอียด จะสลับไปช่วงกว้าง (11 dB อ่านได้ถึงประมาณ 3100 mV) ให้เอง
 * - กดปุ่มเขียวตอนหัววัดอยู่ในอากาศ (แห้ง) = ตั้งศูนย์
 *   จากนั้นจุ่มน้ำ แถว "chg" จะบอกว่าค่าเพิ่มขึ้นจากตอนอยู่ในอากาศเท่าไร
 *
 * ต่อสาย
 *   บอร์ด TDS  + -> 5V (หรือ 3V3)   - -> G   A -> S ของ D34
 *   ปุ่มเขียว: ขั้ว 23 -> S ของ D15, ขั้ว 24 -> G
 *   LCD: SDA -> D21, SCL -> D22, VCC -> VIN, GND -> G
 * ไลบรารี: "LiquidCrystal I2C" (by Frank de Brabander)
 */

#include <Wire.h>
#include <LiquidCrystal_I2C.h>

LiquidCrystal_I2C lcd(0x27, 20, 4);   // ถ้าจอไม่ขึ้นตัวหนังสือ ลองเปลี่ยน 0x27 เป็น 0x3F
const int PIN_TDS    = 34;            // ขา A ของบอร์ด TDS
const int PIN_BUTTON = 15;

float zeroRaw = 0;                    // ค่าตอนหัววัดอยู่ในอากาศ (ตั้งด้วยปุ่มเขียว)

void lcdLine(int row, String s) {
  while (s.length() < 20) s += ' ';
  lcd.setCursor(0, row);
  lcd.print(s.substring(0, 20));
}

// อ่านค่าดิบเฉลี่ย n ครั้ง ที่ช่วงวัดที่เลือก
float readRaw(adc_attenuation_t att, int n) {
  analogSetPinAttenuation(PIN_TDS, att);
  analogRead(PIN_TDS);                // ทิ้งค่าแรกหลังเปลี่ยนช่วงวัด
  long sum = 0;
  for (int i = 0; i < n; i++) {
    sum += analogRead(PIN_TDS);
    delayMicroseconds(200);
  }
  return sum / (float)n;
}

// แรงดันโดยประมาณ (mV) เฉลี่ย n ครั้ง ที่ช่วงวัดที่ตั้งไว้ล่าสุด
float readMv(int n) {
  long sum = 0;
  for (int i = 0; i < n; i++) sum += analogReadMilliVolts(PIN_TDS);
  return sum / (float)n;
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  analogReadResolution(12);
  Wire.begin(21, 22);
  lcd.init();
  lcd.backlight();
  lcdLine(0, "TDS FINE (D34)");
  lcdLine(3, "GREEN in air = zero");
}

void loop() {
  float raw = readRaw(ADC_0db, 256);         // ช่วงละเอียด
  bool wide = raw > 4000;                    // เกินช่วงละเอียด -> ใช้ช่วงกว้าง
  if (wide) raw = readRaw(ADC_11db, 64);
  float mv = readMv(32);

  // ปุ่มเขียว = ตั้งศูนย์ (หัววัดอยู่ในอากาศ)
  if (digitalRead(PIN_BUTTON) == LOW) {
    zeroRaw = wide ? 0 : raw;
    lcdLine(3, "Zero set: " + String(zeroRaw, 1));
    Serial.printf("ตั้งศูนย์ = %.1f\n", zeroRaw);
    while (digitalRead(PIN_BUTTON) == LOW) delay(10);
    delay(800);
  }

  lcdLine(1, "raw: " + String(raw, 1) + (wide ? " wide" : " fine"));
  lcdLine(2, "mV : " + String(mv, 1));
  if (wide) lcdLine(3, "chg: HIGH (wide)");
  else      lcdLine(3, "chg: " + String(raw - zeroRaw >= 0 ? "+" : "") + String(raw - zeroRaw, 1));

  Serial.printf("raw=%.1f (%s)  mV=%.1f  chg=%.1f\n", raw, wide ? "wide 11dB" : "fine 0dB", mv, raw - zeroRaw);
  delay(500);
}
