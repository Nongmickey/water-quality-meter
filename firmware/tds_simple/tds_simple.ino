/*
 * TDS แบบง่ายที่สุด: อ่านค่าจากบอร์ด TDS แล้วขึ้นจอเลย ไม่มีสูตรคำนวณ
 * ค่าที่ขึ้นคือแรงดันที่ขา A ของบอร์ด TDS (mV) อ่านทุก 1 วินาที
 * ยิ่งน้ำมีสารละลายมาก ค่ายิ่งสูง
 *
 * ต่อสาย
 *   บอร์ด TDS  + -> 5V (หรือ 3V3)   - -> G   A -> S ของ D34
 *   LCD: SDA -> D21, SCL -> D22, VCC -> VIN, GND -> G
 * ไลบรารี: "LiquidCrystal I2C" (by Frank de Brabander)
 */

#include <Wire.h>
#include <LiquidCrystal_I2C.h>

LiquidCrystal_I2C lcd(0x27, 20, 4);   // ถ้าจอไม่ขึ้นตัวหนังสือ ลองเปลี่ยน 0x27 เป็น 0x3F
const int PIN_TDS = 34;               // ขา A ของบอร์ด TDS

void setup() {
  Serial.begin(115200);
  Wire.begin(21, 22);
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("TDS TEST");
}

void loop() {
  int tds = analogReadMilliVolts(PIN_TDS);   // ค่าที่อ่านได้จากบอร์ด TDS (mV)

  lcd.setCursor(0, 1);
  lcd.print("TDS: ");
  lcd.print(tds);
  lcd.print(" mV      ");                    // ช่องว่างลบตัวเลขเก่าที่ค้าง
  Serial.print("TDS: ");
  Serial.println(tds);

  delay(1000);
}
