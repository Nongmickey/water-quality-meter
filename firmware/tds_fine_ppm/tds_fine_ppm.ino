/*
 * วัด TDS (ppm) แบบละเอียดและแม่นยำ คาลิเบรตหลายจุด — บอร์ด TDS Meter V1.0 ต่อ ESP32
 *
 * ===== เป้าหมาย =====
 *   ช่วง 0–1000 ppm ผิดพลาดไม่เกิน ±2% (ค่าน้อยกว่า 50 ppm ไม่เกิน ±1 ppm) แสดงทศนิยม 1 ตำแหน่งเมื่อต่ำกว่า 100 ppm
 *   ต้องมี 2 อย่าง
 *   1) ADS1115 (ตัวแปลงสัญญาณ 16 บิต) อ่านแรงดันได้ตั้งแต่ 0 V ละเอียด 0.008 mV (= 0.003 ppm)
 *      ADC ของ ESP32 อ่านต่ำกว่าประมาณ 75 mV ไม่ได้ จึงวัดต่ำกว่าประมาณ 35 ppm ไม่ได้ และคลาดเคลื่อน 1–3%
 *      ไม่มี ADS1115 โปรแกรมก็ยังทำงาน (สลับไปใช้ ADC ของ ESP32 เอง วัดได้ประมาณ 35–1100 ppm)
 *   2) คาลิเบรตหลายจุด: ตั้งศูนย์ในอากาศ + น้ำยามาตรฐาน 4 ค่า (92 / 182 / 359 / 707 ppm)
 *      เครื่องลากเส้นโค้งเรียบผ่านทุกจุด แก้ความไม่เป็นเส้นตรงของบอร์ด TDS ได้ทั้งช่วง 0–1000 ppm
 *
 * ===== ปุ่มเขียว =====
 *   กด 1 ครั้ง        = วัด (รอค่านิ่งเอง แล้วค้างผลไว้แถวล่าง)
 *   กดค้าง 1.5 วินาที = เปิดเมนู
 *   ในเมนู: กด 1 ครั้ง = เลื่อน > , กดค้าง = เลือก (รายการเกิน 4 แถว เลื่อนลงได้ มี v ที่มุมขวา)
 *     Calibrate          = เพิ่มจุดคาลิเบรตด้วยน้ำยามาตรฐาน (เครื่องจำไว้แม้ปิดไฟ ได้สูงสุด 8 จุด)
 *     Check (verify)     = ตรวจความแม่นกับน้ำยามาตรฐาน: PASS = ผิดไม่เกิน 2% (หรือ 1 ppm)
 *     Zero (in air)      = ตั้งศูนย์ ตอนหัววัดแห้งอยู่ในอากาศ (ต้องมี ADS1115)
 *     Cal points         = ดูจุดคาลิเบรตทั้งหมด
 *     Erase calibration  = ลบค่าคาลิเบรตทั้งหมด (ถามยืนยันก่อน)
 *     Exit               = ออก
 *
 * ===== ปุ่มแดง (หยุด / ยกเลิก / ย้อนกลับ) กดสั้นหรือค้างก็ได้ =====
 *   ระหว่างวัด = หยุดวัด · หน้าปกติ = ล้างผลแถวล่าง · เมนู = ออก · หน้าย่อย = ย้อนกลับไปเมนู
 *   ระหว่างคาลิเบรต/ตรวจ/ตั้งศูนย์ = ยกเลิก · หน้าผลคาลิเบรต = ไม่บันทึก
 *
 * ===== เตรียมน้ำยามาตรฐาน (ใช้น้ำยา 1413 µS/cm ขวดเดียว) =====
 *   เจือจางทีละครึ่ง: น้ำยาเดิม 1 ส่วน + น้ำกลั่น 1 ส่วน (ใช้หลอดฉีดยาตวงให้เท่ากัน เช่น 20 mL + 20 mL)
 *     707 ppm = น้ำยา 1413 µS/cm ตรงๆ
 *     359 ppm = 707 + น้ำกลั่น 1:1
 *     182 ppm = 359 + น้ำกลั่น 1:1
 *      92 ppm = 182 + น้ำกลั่น 1:1
 *   น้ำยาตรวจ (ผสมน้ำยา 2 ขวดที่อยู่ติดกัน อย่างละเท่ากัน ใช้ตรวจจุดกึ่งกลางระหว่างจุดคาลิเบรต)
 *     534 ppm = 707 + 359 (1:1) ·  271 ppm = 359 + 182 (1:1) ·  137 ppm = 182 + 92 (1:1)
 *   (ถ้ามีตาชั่ง 0.01 g: 1000 ppm = KCl 1.066 g + น้ำกลั่นจนครบ 1 ลิตร ใช้คาลิเบรตช่วงบนได้)
 *   ค่าเหล่านี้คิดจากค่าการนำไฟฟ้าจริงของ KCl ตามความเข้มข้น (ข้อมูล CRC Handbook)
 *   ไม่ใช่หารครึ่งตรงๆ เพราะหารครึ่งตรงๆ จะผิด 1.6–3.7% (เกินเป้า 2%)
 *   ใช้น้ำกลั่นจริง (ร้านขายยา/น้ำกลั่นแบตเตอรี่) ห้ามใช้น้ำดื่ม เพราะน้ำดื่มมี TDS 5–100 ppm
 *
 * ===== ขั้นตอนคาลิเบรต (ทำครั้งเดียว) =====
 *   1. เช็ดหัววัดให้แห้ง ถือไว้ในอากาศ -> กดค้าง -> Zero (in air) -> รอ 10 วินาที
 *   2. Calibrate ทีละน้ำยา จากเจือจางไปเข้ม: 92 -> 182 -> 359 -> 707
 *      (ล้างหัววัดด้วยน้ำกลั่น แล้วจุ่มน้ำยาขวดใหม่ล้างอีกรอบก่อนทุกครั้ง)
 *      จุ่มกลางแก้ว ไม่ชนก้น/ข้างแก้ว วางนิ่ง เครื่องรอค่านิ่งแล้วเฉลี่ย 10 วินาที -> กดเขียว 1 ครั้ง = บันทึกจุด
 *   3. Check กับน้ำยาตรวจ 137, 271, 534 ทุกค่าต้องได้ PASS (ผิดไม่เกิน 2%) = เครื่องแม่นตามเป้า
 *   น้ำยาทุกขวดและหัววัดควรอยู่ที่อุณหภูมิห้องเท่ากัน (ต่างกันไม่เกิน 2 °C)
 *
 * ===== หลักการวัด (ทำซ้ำทุก 0.2 วินาที) =====
 *   1. อ่านแรงดัน 100 ms (ไฟบ้าน 50 Hz ครบ 5 รอบ สัญญาณรบกวนหักล้างกันหมด) ตัดค่าสูง/ต่ำสุดด้านละ 25% แล้วเฉลี่ย
 *      เลือกช่วงวัดให้เอง: ADS1115 5 ช่วง (±0.256 ถึง ±4.096 V) / ESP32 4 ช่วง (0 ถึง 11 dB)
 *   2. หักค่าศูนย์ แล้วชดเชยอุณหภูมิเป็นค่าที่ 25 °C (2% ต่อ °C)
 *   3. แปลงเป็น ppm ด้วยสูตรของ DFRobot: (133.42 V³ − 255.86 V² + 857.39 V) × 0.5
 *   4. ค่ากลาง 5 รอบล่าสุด + เฉลี่ยแบบค่อยๆ ตาม (น้ำเปลี่ยนจริงกระโดดตามทันที)
 *   5. แก้ด้วยเส้นคาลิเบรต: เส้นโค้งเรียบผ่าน (0,0) และทุกจุดคาลิเบรต (PCHIP ไม่แกว่งเกินจุด)
 *   6. นิ่ง = ค่า 3 วินาทีล่าสุดต่างกันไม่เกิน 1%
 *
 * Serial Monitor 115200 (ไม่จำเป็นต้องใช้): cal 92 / check 359 / zero / erase / show
 *
 * ต่อสาย
 *   บอร์ด TDS  + -> ราง + (3V3 หรือ 5V)  − -> GND  A -> 4.7k -> จุด D34 (มี 10µF + 104 ลง GND)
 *   ADS1115   VDD -> 3V3 (ห้าม 5V)  GND -> GND  SDA -> S ของ D18  SCL -> S ของ D19
 *             ADDR -> GND  A0 -> จุดเดียวกับ D34 (หลังตัวต้านทาน 4.7k)  ALRT, A1–A3 ไม่ต่อ
 *   หัววัดอุณหภูมิ NTC: 3V3 -> 4.7k -> D32, NTC ระหว่าง D32 กับ G (ไม่ได้ต่อ = ใช้ 25 °C)
 *   ปุ่มเขียว: S ของ D15 กับ G · ปุ่มแดง: S ของ D4 กับ G
 *   LCD: SDA -> D21, SCL -> D22, VCC -> VIN, GND -> G
 * ไลบรารี: "LiquidCrystal I2C" (by Frank de Brabander) · ADS1115 ไม่ต้องลงไลบรารี
 */

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Preferences.h>
#include <math.h>
#include <algorithm>

LiquidCrystal_I2C lcd(0x27, 20, 4);   // ถ้าจอไม่ขึ้นตัวหนังสือ ลองเปลี่ยน 0x27 เป็น 0x3F
const int PIN_TDS    = 34;            // ขา A ของบอร์ด TDS (ผ่าน 4.7k)
const int PIN_TEMP   = 32;            // NTC (ถ้าไม่ได้ต่อ ใช้ 25 °C)
const int PIN_BUTTON = 15;            // ปุ่มเขียว
const int PIN_RED    = 4;             // ปุ่มแดง
const int ADS_SDA    = 18;            // ADS1115 ใช้สาย I2C ชุดที่ 2 แยกจากจอ
const int ADS_SCL    = 19;
const uint8_t ADS_ADDR = 0x48;        // ขา ADDR ต่อ GND

// ---------- ค่าตั้ง ----------
const long  WINDOW_US   = 100000;     // อ่านแรงดันตลอด 100 ms (ไฟบ้าน 50 Hz ครบ 5 รอบ)
const int   ESP_SAMPLES = 256;        // ESP32: อ่าน 256 ครั้งต่อรอบ
const int   ADS_MAX_N   = 1200;       // ADS1115: อ่านได้ประมาณ 800 ครั้งต่อรอบ
const int   CYCLE_MS    = 200;        // วัดรอบละ 0.2 วินาที
const int   MED_N       = 5;          // ค่ากลางของ 5 รอบล่าสุด
const int   STAB_N      = 15;         // ดูความนิ่งย้อนหลัง 15 รอบ = 3 วินาที
const float STAB_PCT    = 0.01;       // นิ่ง = ต่างกันไม่เกิน 1%
const float SMOOTH      = 0.15;       // ความเร็วที่ค่าบนจอตามค่าจริง (น้อย = นิ่งแต่ช้า)
const float JUMP_PCT    = 0.05;       // ต่างเกิน 5% ติดกัน 3 รอบ = น้ำเปลี่ยนจริง กระโดดตามทันที
const long  MEASURE_MAX = 40000;      // กดวัดแล้วรอค่านิ่งได้นานสุด 40 วินาที
const float OVER_MV     = 2300;       // บอร์ด TDS ออกแรงดันได้สูงสุดประมาณ 2.3 V
const int   STD_N       = 50;         // คาลิเบรต/ตรวจ/ตั้งศูนย์: เฉลี่ยตอนนิ่ง 50 รอบ = 10 วินาที
const float K_MIN = 0.4, K_MAX = 2.5; // ตัวคูณที่ยอมรับได้ (เกินนี้ = น้ำยาผิดหรือสายผิด)
const float TOL_PCT     = 2.0;        // Check: PASS = ผิดไม่เกิน 2%
const float TOL_MIN     = 1.0;        //        หรือไม่เกิน 1 ppm (ตอนค่าน้อย)
const float ZERO_MAX_MV = 25;         // ศูนย์ต้องไม่เกิน 25 mV (ประมาณ 10 ppm) ถ้าเกิน = หัววัดเปียกหรืออยู่ในน้ำ
const float R_FILTER    = 4700;       // ตัวต้านทานกรองระหว่างบอร์ด TDS กับ A0 (ใช้ชดเชยแรงดันตก)
const int   MAX_PTS     = 8;          // จุดคาลิเบรตสูงสุด
const unsigned long LONG_MS = 1500;   // กดค้างนานเท่านี้ = เปิดเมนู / เลือก

// ช่วงวัด ADC ของ ESP32: ใช้ช่วงแรกที่ค่ายังไม่เกิน maxMv
struct EspRange { adc_attenuation_t att; float maxMv; const char *name; };
const EspRange ESP_RANGES[] = {
  {ADC_0db,    900, "0dB"},
  {ADC_2_5db, 1200, "2.5dB"},
  {ADC_6db,   1700, "6dB"},
  {ADC_11db,  3300, "11dB"},
};
const int ESP_RANGE_COUNT = 4;

// ช่วงวัด ADS1115 (zin = ความต้านทานขาเข้าจาก datasheet ใช้ชดเชยแรงดันตกคร่อม 4.7k)
struct AdsRange { uint16_t pga; float fsMv, maxMv, zin; const char *name; };
const AdsRange ADS_RANGES[] = {
  {5,  256.0,  243, 710e3, "0.256V"},
  {4,  512.0,  486, 710e3, "0.512V"},
  {3, 1024.0,  972, 2.4e6, "1.024V"},
  {2, 2048.0, 1945, 4.9e6, "2.048V"},
  {1, 4096.0, 3300, 15e6,  "4.096V"},
};
const int ADS_RANGE_COUNT = 5;

// น้ำยามาตรฐาน: ค่า ppm (ตัวคูณ 0.5) ของ KCl คิดจากค่าการนำไฟฟ้าจริงตามความเข้มข้น
const float SOL_PPM[] = {706.5, 533.7, 358.9, 270.7, 181.7, 136.8, 91.6, 1000.0};
const char *PICK_ITEMS[] = {"707 KCl 1413uS", "534 = 707+359 1:1", "359 = 707 + water", "271 = 359+182 1:1",
                            "182 = 359 + water", "137 = 182+92 1:1", "92 = 182 + water", "1000 KCl 1.066g/L", "Back"};
const int SOL_COUNT = 8;
const char *MENU_ITEMS[] = {"Calibrate", "Check (verify)", "Zero (in air)", "Cal points", "Erase calibration", "Exit"};
const int MENU_COUNT = 6;

// ---------- ตัวแปร ----------
Preferences prefs;
bool  adsOk = false;                  // พบ ADS1115 ตอนเปิดเครื่อง
int   espRange = 0, adsRange = 0, adsRangeSet = -1;
bool  lowState = false, overState = false, adcError = false;
float lastMv = 0, lastMed = 0;
float tempF = NAN;                    // อุณหภูมิที่กรองแล้ว
bool  lastStable = false;

// จุดคาลิเบรต: เก็บแรงดันกับอุณหภูมิไว้ คิดค่าดิบใหม่ได้เมื่อตั้งศูนย์ใหม่
struct CalPt { float mv, tempC, ref; };
CalPt pts[MAX_PTS];  int nPts = 0;    // เรียงจากน้ำยาเจือจางไปเข้ม
float ptRaw[MAX_PTS];                 // ค่าดิบ (ppm สูตรมาตรฐาน) ของแต่ละจุด
float zeroMv = 0;                     // แรงดันตอนหัววัดอยู่ในอากาศ
bool  calOtherAdc = false;            // ค่าคาลิเบรตที่จำไว้ทำกับตัวแปลงอีกแบบ (ใช้ไม่ได้)
CalPt newPts[MAX_PTS]; int newN = 0;  // จุดชุดใหม่ รอกดบันทึก

float recent[MED_N];   int recentCount = 0;
float medHist[STAB_N]; int medCount = 0;
float filt = NAN, shown = NAN;        // filt = ค่าดิบที่กรองแล้ว, shown = ค่าบนจอ (แก้คาลิเบรตแล้ว)
int   jumpCount = 0;

enum Mode { M_LIVE, M_MENU, M_PICK, M_STD, M_CAL_DONE, M_CHECK_DONE, M_MESSAGE, M_INFO, M_CONFIRM };
enum StdKind { SK_CAL, SK_CHECK, SK_ZERO };
// ปุ่ม (ชนิดข้อมูลทุกตัวต้องประกาศก่อนฟังก์ชันแรก ไม่งั้น Arduino IDE คอมไพล์ไม่ผ่าน)
enum BtnEvent { BTN_NONE, BTN_SHORT, BTN_LONG };
struct Button {
  int pin;
  volatile bool *edge;
  bool down, longSent;
  unsigned long downMs, lastEventMs;
};
Mode    mode = M_LIVE;
int     menuPos = 0, pickPos = 0;
StdKind stdKind = SK_CAL;
float   stdRef = 0, stdSumMv = 0, stdSumT = 0, stdMv = 0, stdT = 25, stdRaw = 0, stdRead = 0;
int     stdN = 0;
String  msg[4];
unsigned long msgUntil = 0;
String  infoLines[MAX_PTS + 3];
int     infoN = 0, infoTop = 0;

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

// ---------- ADC ของ ESP32 ----------
// ตั้งช่วงวัดของขา ให้ถูกทั้ง core 2.x และ 3.x
void useAtten(int pin, adc_attenuation_t att) {
  analogSetAttenuation(att);          // core 3.x: ตั้งการแปลงเป็น mV ให้ตรงช่วงวัด
  analogSetPinAttenuation(pin, att);  // core 2.x: ตั้งช่วงวัดของขานี้
  analogRead(pin);                    // ทิ้งค่าแรกหลังเปลี่ยนช่วง
}

// อ่าน 1 ชุดที่ช่วงวัดปัจจุบัน: คืน mV (เฉลี่ยแบบตัดหัวท้าย) + สัดส่วนค่าที่ติดล่าง/ติดบน
float sampleEsp(float &zeroFrac, float &satFrac) {
  static int16_t buf[ESP_SAMPLES];
  int zeros = 0, sats = 0;
  useAtten(PIN_TDS, ESP_RANGES[espRange].att);
  unsigned long t0 = micros();
  for (int i = 0; i < ESP_SAMPLES; i++) {
    while (micros() - t0 < (unsigned long)i * (WINDOW_US / ESP_SAMPLES)) { }
    int raw = analogRead(PIN_TDS);
    if (raw <= 0) zeros++;
    if (raw >= 4090) sats++;
    buf[i] = (int16_t)analogReadMilliVolts(PIN_TDS);
  }
  std::sort(buf, buf + ESP_SAMPLES);
  const int trim = ESP_SAMPLES / 4;
  long sum = 0;
  for (int i = trim; i < ESP_SAMPLES - trim; i++) sum += buf[i];
  zeroFrac = zeros / (float)ESP_SAMPLES;
  satFrac = sats / (float)ESP_SAMPLES;
  return sum / (float)(ESP_SAMPLES - 2 * trim);
}

// ---------- ADS1115 (ตัวแปลง 16 บิต ต่อผ่าน I2C ชุดที่ 2) ----------
bool adsWriteReg(uint8_t reg, uint16_t v) {
  Wire1.beginTransmission(ADS_ADDR);
  Wire1.write(reg);
  Wire1.write((uint8_t)(v >> 8));
  Wire1.write((uint8_t)(v & 0xFF));
  return Wire1.endTransmission() == 0;
}

// ตั้งช่วงวัด แล้วให้แปลงต่อเนื่อง 860 ครั้งต่อวินาที
bool adsSetRange(int r) {
  if (r == adsRangeSet) return true;
  uint16_t cfg = (0x4 << 12)               // วัด A0 เทียบ GND
               | (ADS_RANGES[r].pga << 9)  // ช่วงวัด
               | (0 << 8)                  // แปลงต่อเนื่อง
               | (0x7 << 5)                // 860 ครั้งต่อวินาที
               | 0x3;                      // ไม่ใช้ขา ALERT
  if (!adsWriteReg(0x01, cfg)) return false;
  Wire1.beginTransmission(ADS_ADDR);
  Wire1.write((uint8_t)0x00);              // ต่อไปอ่านค่าที่แปลงแล้ว
  if (Wire1.endTransmission() != 0) return false;
  adsRangeSet = r;
  delay(4);                                // ทิ้งช่วงเปลี่ยนช่วงวัด (แปลง 1 ครั้ง = 1.2 ms)
  return true;
}

bool adsRead(int16_t &v) {
  if (Wire1.requestFrom((int)ADS_ADDR, 2) != 2) return false;
  uint8_t hi = Wire1.read();
  uint8_t lo = Wire1.read();
  v = (int16_t)((hi << 8) | lo);
  return true;
}

// อ่านต่อเนื่อง 100 ms ที่ช่วงวัดปัจจุบัน: คืน mV (เฉลี่ยแบบตัดหัวท้าย) หรือ NAN ถ้าอ่านไม่ได้
float sampleAds(float &satFrac) {
  static int16_t buf[ADS_MAX_N];
  if (!adsSetRange(adsRange)) { adsRangeSet = -1; return NAN; }
  int n = 0, sats = 0, errs = 0;
  unsigned long t0 = micros();
  while (micros() - t0 < (unsigned long)WINDOW_US && n < ADS_MAX_N) {
    int16_t v;
    if (!adsRead(v)) { if (++errs > 20) break; continue; }
    if (v >= 32000) sats++;
    buf[n++] = v;
  }
  if (n < 20) { adsRangeSet = -1; return NAN; }
  std::sort(buf, buf + n);
  int trim = n / 4;
  long sum = 0;
  for (int i = trim; i < n - trim; i++) sum += buf[i];
  satFrac = sats / (float)n;
  const AdsRange &R = ADS_RANGES[adsRange];
  float mv = sum / (float)(n - 2 * trim) * R.fsMv / 32768.0;
  return mv * (1.0 + R_FILTER / R.zin);
}

// อ่าน TDS เป็น mV โดยเลือกช่วงวัดให้เอง (ช่วงละเอียดที่สุดที่ค่ายังไม่เกิน)
float readTdsMv() {
  float mv = 0, zeroFrac = 0, satFrac = 0;
  for (int tries = 0; tries < 6; tries++) {
    if (adsOk) {
      mv = sampleAds(satFrac);
      if (isnan(mv)) { adcError = true; return NAN; }
      int next = adsRange;
      if ((satFrac > 0.01 || mv > ADS_RANGES[adsRange].maxMv) && adsRange < ADS_RANGE_COUNT - 1) next++;
      else while (next > 0 && mv < 0.85 * ADS_RANGES[next - 1].maxMv) next--;   // 0.85 = กันสลับไปมา
      if (next == adsRange) break;
      adsRange = next;
    } else {
      mv = sampleEsp(zeroFrac, satFrac);
      int next = espRange;
      if ((satFrac > 0.01 || mv > ESP_RANGES[espRange].maxMv) && espRange < ESP_RANGE_COUNT - 1) next++;
      else while (next > 0 && mv < 0.85 * ESP_RANGES[next - 1].maxMv) next--;
      if (next == espRange) break;
      espRange = next;
    }
  }
  adcError = false;
  // ESP32 อ่านต่ำกว่าประมาณ 75 mV ไม่ได้ (หัววัดอยู่ในอากาศ หรือน้ำบริสุทธิ์มาก)
  if (adsOk) lowState = false;
  else if (espRange == 0 && zeroFrac > 0.3) lowState = true;
  else if (espRange > 0 || zeroFrac < 0.1) lowState = false;
  // เกินที่บอร์ด TDS วัดได้
  if (mv > OVER_MV) overState = true;
  else if (mv < OVER_MV - 50) overState = false;
  return mv;
}

const char *rangeName() { return adsOk ? ADS_RANGES[adsRange].name : ESP_RANGES[espRange].name; }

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

// ---------- แปลงเป็น ppm ----------
// ค่าดิบ: หักศูนย์ + ชดเชยอุณหภูมิเป็น 25 °C + สูตร DFRobot (ยังไม่แก้คาลิเบรต)
float rawPpm(float mv, float tempC) {
  float v = (mv - zeroMv) / 1000.0 / (1.0 + 0.02 * (tempC - 25.0));
  if (v <= 0) return 0;
  return (133.42 * v * v * v - 255.86 * v * v + 857.39 * v) * 0.5;
}

void updateRaw() {
  for (int i = 0; i < nPts; i++) ptRaw[i] = rawPpm(pts[i].mv, pts[i].tempC);
}

// ความชันที่ปลายเส้น (สูตรเดียวกับ PCHIP ใน SciPy)
float endSlope(float h0, float h1, float d0, float d1) {
  float m = ((2 * h0 + h1) * d0 - h0 * d1) / (h0 + h1);
  if (m * d0 <= 0) return 0;
  if (d0 * d1 < 0 && fabs(m) > fabs(3 * d0)) return 3 * d0;
  return m;
}

// แก้ค่าดิบด้วยเส้นคาลิเบรต: เส้นโค้งเรียบผ่าน (0,0) และทุกจุด (PCHIP: โค้งตามจุด ไม่แกว่งเกินจุด)
float calPpm(float raw) {
  float xs[MAX_PTS + 1], ys[MAX_PTS + 1], m[MAX_PTS + 1], d[MAX_PTS];
  int n = 1;
  xs[0] = 0;
  ys[0] = 0;
  for (int i = 0; i < nPts; i++)
    if (ptRaw[i] > xs[n - 1] + 0.01) { xs[n] = ptRaw[i]; ys[n] = pts[i].ref; n++; }
  if (n == 1) return raw;                               // ยังไม่คาลิเบรต
  for (int k = 0; k < n - 1; k++) d[k] = (ys[k + 1] - ys[k]) / (xs[k + 1] - xs[k]);
  if (n == 2) {
    m[0] = m[1] = d[0];                                 // จุดเดียว = เส้นตรงผ่านศูนย์
  } else {
    for (int k = 1; k < n - 1; k++) {
      float h0 = xs[k] - xs[k - 1], h1 = xs[k + 1] - xs[k];
      float w1 = 2 * h1 + h0, w2 = h1 + 2 * h0;
      m[k] = (d[k - 1] * d[k] <= 0) ? 0 : (w1 + w2) / (w1 / d[k - 1] + w2 / d[k]);
    }
    m[0] = endSlope(xs[1] - xs[0], xs[2] - xs[1], d[0], d[1]);
    m[n - 1] = endSlope(xs[n - 1] - xs[n - 2], xs[n - 2] - xs[n - 3], d[n - 2], d[n - 3]);
  }
  if (raw >= xs[n - 1]) {                               // เกินจุดสุดท้าย: ต่อเส้นตรงตามความชันปลาย
    float slope = constrain(m[n - 1], 0.5f * d[n - 2], 1.5f * d[n - 2]);
    return ys[n - 1] + (raw - xs[n - 1]) * slope;
  }
  int k = 0;
  while (raw > xs[k + 1]) k++;
  float h = xs[k + 1] - xs[k], t = (raw - xs[k]) / h, t2 = t * t, t3 = t2 * t;
  float y = (2 * t3 - 3 * t2 + 1) * ys[k] + (t3 - 2 * t2 + t) * h * m[k]
          + (-2 * t3 + 3 * t2) * ys[k + 1] + (t3 - t2) * h * m[k + 1];
  return max(0.0f, y);
}

// ---------- ตัวกรอง (ทำกับค่าดิบ) ----------
float stabMin() { return adsOk ? 0.3 : 1.0; }   // ค่าน้อยๆ: นิ่ง = แกว่งไม่เกินกี่ ppm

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

void addReading(float raw) {
  recent[recentCount % MED_N] = raw;
  recentCount++;
  float m = medianRecent();
  lastMed = m;
  medHist[medCount % STAB_N] = m;
  medCount++;

  if (isnan(filt)) {
    filt = m;
  } else if (fabs(m - filt) > max(stabMin() * 2, JUMP_PCT * filt)) {
    if (++jumpCount >= 3) { filt = m; jumpCount = 0; }   // น้ำเปลี่ยนจริง กระโดดตาม
  } else {
    jumpCount = 0;
    filt += SMOOTH * (m - filt);
  }
  // ตัวเลขบนจอเปลี่ยนเมื่อค่าเปลี่ยนจริง (ไม่กะพริบหลักสุดท้าย)
  float c = calPpm(filt);
  if (isnan(shown) || fabs(c - shown) >= max(0.08f, 0.003f * c)) shown = c;
}

// นิ่ง = ค่า 3 วินาทีล่าสุดต่างกันไม่เกิน 1% (หรือ 0.3 ppm ตอนค่าน้อย)
bool isStable(float &mean) {
  if (medCount < STAB_N) return false;
  float lo = 1e9, hi = -1e9, sum = 0;
  for (int i = 0; i < STAB_N; i++) {
    lo = min(lo, medHist[i]);
    hi = max(hi, medHist[i]);
    sum += medHist[i];
  }
  mean = sum / STAB_N;
  return (hi - lo) <= max(stabMin(), STAB_PCT * mean);
}

// ---------- ข้อความ ----------
String fmtPpm(float p) { return p < 99.95 ? String(p, 1) : String(p, 0); }   // ต่ำกว่า 100 แสดงทศนิยม 1 ตำแหน่ง
String lowText()  { return "<" + String((int)ceil(calPpm(rawPpm(lastMv, tempUse())))) + " ppm"; }
String overText() { return ">" + String((int)(floor(calPpm(rawPpm(OVER_MV, tempUse())) / 10.0) * 10)) + " ppm"; }
String ppmText() {
  if (adcError) return "ADC error";
  if (lowState) return lowText();
  if (overState) return overText();
  if (isnan(shown)) return "---";
  return fmtPpm(shown) + " ppm";
}
String tempText() { return isnan(tempF) ? String("25 set") : String(tempF, 1) + "C"; }
String signedText(float v, int d) { return String(v >= 0 ? "+" : "") + String(v, d); }

// ---------- คาลิเบรต / ตรวจ / ตั้งศูนย์ ----------
void showMessage(String a, String b, String c, String d, unsigned long ms) {
  msg[0] = a; msg[1] = b; msg[2] = c; msg[3] = d;
  msgUntil = millis() + ms;
  mode = M_MESSAGE;
}

void printCalInfo() {
  Serial.printf("ตัวแปลงสัญญาณ: %s\n", adsOk ? "ADS1115 16 บิต (วัดได้ 0 ถึงประมาณ 1100 ppm)"
                                             : "ADC ของ ESP32 (วัดได้ประมาณ 35 ถึง 1100 ppm, ต่อ ADS1115 จะละเอียดกว่า)");
  if (calOtherAdc) Serial.println("ค่าคาลิเบรตที่จำไว้ทำกับตัวแปลงอีกแบบ ใช้ไม่ได้: คาลิเบรตใหม่");
  Serial.printf("ศูนย์: %+.2f mV\n", zeroMv);
  if (nPts == 0) Serial.println("ยังไม่คาลิเบรต (ใช้สูตรมาตรฐาน)");
  for (int i = 0; i < nPts; i++)
    Serial.printf("  จุด %d: น้ำยา %.1f ppm  ค่าดิบ %.2f  ตัวคูณ x%.4f  (%.2f mV, %.1f C)\n",
                  i + 1, pts[i].ref, ptRaw[i], pts[i].ref / ptRaw[i], pts[i].mv, pts[i].tempC);
}

void saveCal() {
  prefs.putInt("n", nPts);
  prefs.putBytes("pts", pts, sizeof(pts));
  prefs.putFloat("zero", zeroMv);
  prefs.putInt("adc", adsOk ? 1 : 0);
  calOtherAdc = false;
}

void loadCal() {
  int adc = prefs.getInt("adc", -1);
  nPts = prefs.getInt("n", 0);
  zeroMv = prefs.getFloat("zero", 0);
  if (nPts < 0 || nPts > MAX_PTS) nPts = 0;
  if (nPts > 0 && prefs.getBytes("pts", pts, sizeof(pts)) != sizeof(pts)) nPts = 0;
  if (adc >= 0 && adc != (adsOk ? 1 : 0) && (nPts > 0 || zeroMv != 0)) {
    calOtherAdc = true;               // เช่น คาลิเบรตตอนมี ADS1115 แล้วถอดออก
    nPts = 0;
    zeroMv = 0;
  }
  updateRaw();
}

void startStd(StdKind kind, float ref) {
  stdKind = kind;
  stdRef = ref;
  stdSumMv = stdSumT = 0;
  stdN = 0;
  measuring = false;
  resetFilter();
  mode = M_STD;
  if (kind == SK_ZERO) Serial.println("ตั้งศูนย์: เช็ดหัววัดให้แห้ง ถือไว้ในอากาศนิ่งๆ");
  else Serial.printf("%s กับน้ำยา %.1f ppm: จุ่มหัววัด แล้ววางนิ่งๆ\n", kind == SK_CAL ? "คาลิเบรต" : "ตรวจ", ref);
  if (kind != SK_ZERO && isnan(tempF)) Serial.println("  ไม่พบหัววัดอุณหภูมิ: ใช้น้ำยาที่ประมาณ 25 C");
}

void startZero() {
  if (!adsOk) {
    Serial.println("ตั้งศูนย์ได้เฉพาะเมื่อต่อ ADS1115 (ADC ของ ESP32 อ่านใกล้ 0 V ไม่ได้)");
    showMessage("Zero needs ADS1115", "ESP32 ADC can't", "read near 0 V", "", 3000);
    return;
  }
  startStd(SK_ZERO, 0);
}

// รวมจุดใหม่เข้ากับจุดเดิม (น้ำยาค่าเดียวกัน = แทนที่) แล้วตรวจลำดับ
bool buildNewPoints(CalPt p, String &why) {
  newN = 0;
  for (int i = 0; i < nPts; i++)
    if (fabs(pts[i].ref - p.ref) > 0.1 * p.ref) newPts[newN++] = pts[i];
  if (newN >= MAX_PTS) { why = "Max 8 points"; return false; }
  int k = newN;
  while (k > 0 && newPts[k - 1].ref > p.ref) { newPts[k] = newPts[k - 1]; k--; }
  newPts[k] = p;
  newN++;
  float prev = 0;                     // น้ำยาเข้มกว่า ต้องได้ค่าดิบสูงกว่าเสมอ
  for (int i = 0; i < newN; i++) {
    float r = rawPpm(newPts[i].mv, newPts[i].tempC);
    if (r <= prev) { why = "Order wrong"; return false; }
    prev = r;
  }
  return true;
}

void finishStd() {
  stdMv = stdSumMv / stdN;
  stdT = stdSumT / stdN;
  stdRaw = rawPpm(stdMv, stdT);

  if (stdKind == SK_ZERO) {
    if (fabs(stdMv) > ZERO_MAX_MV) {
      Serial.printf("ศูนย์ %.2f mV สูงเกินไป: หัววัดเปียกหรืออยู่ในน้ำ เช็ดให้แห้งแล้วลองใหม่\n", stdMv);
      showMessage("Zero failed!", "A0 = " + String(stdMv, 1) + " mV", "Dry the probe and", "hold it in air", 5000);
      return;
    }
    zeroMv = stdMv;
    updateRaw();
    saveCal();
    resetFilter();
    Serial.printf("ตั้งศูนย์แล้ว: %+.2f mV (จุดคาลิเบรตเดิมคิดใหม่ตามศูนย์ให้แล้ว)\n", zeroMv);
    showMessage("Zero set!", "Offset " + signedText(zeroMv, 2) + " mV",
                nPts ? String(nPts) + " cal points kept" : String("Next: Calibrate"), "", 3500);
    return;
  }

  if (stdKind == SK_CAL) {
    float f = stdRaw > 0 ? stdRef / stdRaw : 0;
    Serial.printf("วัดได้ค่าดิบ %.2f ppm, น้ำยา %.1f ppm, ตัวคูณ x%.4f (%.2f mV, %.1f C)\n", stdRaw, stdRef, f, stdMv, stdT);
    if (stdRaw < 0.5 || f < K_MIN || f > K_MAX) {
      Serial.println("ตัวคูณผิดปกติ ไม่บันทึก: ตรวจน้ำยา การต่อสาย และหัววัด แล้วลองใหม่");
      showMessage("Factor out of range", "x" + String(f, 3), "Check solution", "and wiring", 5000);
      return;
    }
    String why;
    if (!buildNewPoints({stdMv, stdT, stdRef}, why)) {
      Serial.println(why == "Order wrong" ? "ลำดับผิด: น้ำยาเข้มกว่าแต่ได้ค่าต่ำกว่าจุดเดิม (เลือกน้ำยาผิด?) ไม่บันทึก"
                                          : "จุดเต็ม 8 จุดแล้ว: ลบค่าคาลิเบรต (Erase) แล้วเริ่มใหม่");
      showMessage("Not saved:", why, "Check solution or", "erase & redo", 5000);
      return;
    }
    Serial.println("กดปุ่มเขียว 1 ครั้ง (หรือพิมพ์ y) = บันทึก   |   ปุ่มแดง (หรือพิมพ์ n) = ไม่บันทึก");
    mode = M_CAL_DONE;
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

void saveNewPoints() {
  for (int i = 0; i < newN; i++) pts[i] = newPts[i];
  nPts = newN;
  updateRaw();
  saveCal();
  resetFilter();
  printCalInfo();
  if (nPts < 4) Serial.println("ต่อไป: คาลิเบรตน้ำยาค่าอื่นเพิ่ม (แนะนำ 92, 182, 359, 707)");
  else          Serial.println("ต่อไป: ตรวจด้วยน้ำยาตรวจ 137, 271, 534 (เมนู Check) ทุกค่าต้องได้ PASS");
  showMessage("Saved! " + String(nPts) + " cal points", "Point " + fmtPpm(stdRef) + " x" + String(stdRef / stdRaw, 4),
              nPts < 4 ? "Next: 92/182/359/707" : "Next: Check 137/271/", nPts < 4 ? "" : "534 -> all PASS", 4000);
}

void eraseCal() {
  nPts = 0;
  zeroMv = 0;
  calOtherAdc = false;
  prefs.remove("n");
  prefs.remove("pts");
  prefs.remove("zero");
  prefs.remove("adc");
  resetFilter();
  Serial.println("ลบค่าคาลิเบรตทั้งหมดแล้ว (ศูนย์ + ทุกจุด) กลับเป็นสูตรมาตรฐาน");
  showMessage("Calibration erased", "Raw formula now", "", "", 2500);
}

void buildInfo() {
  infoN = 0;
  infoLines[infoN++] = adsOk ? "ADC: ADS1115 16-bit" : "ADC: ESP32 12-bit";
  infoLines[infoN++] = "Zero: " + signedText(zeroMv, 2) + " mV";
  if (nPts == 0) infoLines[infoN++] = "No cal points (raw)";
  for (int i = 0; i < nPts; i++)
    infoLines[infoN++] = fmtPpm(pts[i].ref) + " x" + String(pts[i].ref / ptRaw[i], 4) + " " + String(pts[i].tempC, 1) + "C";
  infoTop = 0;
}

// ---------- ปุ่ม: แยกกด 1 ครั้ง / กดค้าง ----------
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

void selectMenu() {
  switch (menuPos) {
    case 0: case 1: stdKind = menuPos == 0 ? SK_CAL : SK_CHECK; mode = M_PICK; pickPos = 0; break;
    case 2: startZero(); break;
    case 3: buildInfo(); mode = M_INFO; break;
    case 4: mode = M_CONFIRM; break;
    default: mode = M_LIVE; break;
  }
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
      if (ev == BTN_SHORT) menuPos = (menuPos + 1) % MENU_COUNT;
      else selectMenu();
      break;
    case M_PICK:
      if (ev == BTN_SHORT) pickPos = (pickPos + 1) % (SOL_COUNT + 1);
      else if (pickPos < SOL_COUNT) startStd(stdKind, SOL_PPM[pickPos]);
      else { mode = M_MENU; menuPos = stdKind == SK_CAL ? 0 : 1; }
      break;
    case M_STD:
      if (ev == BTN_LONG) { mode = M_LIVE; Serial.println("ยกเลิก"); }
      break;
    case M_CAL_DONE:
      if (ev == BTN_SHORT) saveNewPoints();
      else { mode = M_LIVE; Serial.println("ยกเลิก ไม่บันทึก"); }
      break;
    case M_INFO:
      if (ev == BTN_SHORT) infoTop = (infoTop + 3 < infoN) ? infoTop + 1 : 0;   // เลื่อนดูจุดถัดไป
      else { mode = M_MENU; menuPos = 3; }
      break;
    case M_CONFIRM:
      if (ev == BTN_SHORT) eraseCal();
      else { mode = M_MENU; menuPos = 4; }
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
      menuPos = stdKind == SK_CAL ? 0 : 1;
      break;
    case M_INFO:
      mode = M_MENU;
      menuPos = 3;
      break;
    case M_CONFIRM:
      mode = M_MENU;
      menuPos = 4;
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
  if (mode == M_CAL_DONE && (s == "y" || s == "save")) { saveNewPoints(); return; }
  if (mode == M_CAL_DONE && s == "n") { mode = M_LIVE; Serial.println("ยกเลิก ไม่บันทึก"); return; }
  if (s.startsWith("cal") || s.startsWith("check")) {
    bool isCal = s.startsWith("cal");
    float ref = s.substring(isCal ? 3 : 5).toFloat();
    if (ref < 5 || ref > 1200) { Serial.println("ใส่ค่าน้ำยา 5-1200 ppm เช่น  cal 92  หรือ  check 359"); return; }
    startStd(isCal ? SK_CAL : SK_CHECK, ref);
  } else if (s == "zero") {
    startZero();
  } else if (s == "erase" || s == "reset") {
    eraseCal();
  } else {
    printCalInfo();
    Serial.println("คำสั่ง: zero = ตั้งศูนย์ | cal <ppm> = เพิ่มจุดคาลิเบรต | check <ppm> = ตรวจ | erase = ลบทั้งหมด | show");
  }
}

// ---------- จอ ----------
// รายการเกิน 4 แถว: เลื่อนตามลูกศร มี ^ v ที่มุมขวาบอกว่ายังมีอีก
void drawList(const char *const items[], int count, int pos) {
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

void drawLcd() {
  switch (mode) {
    case M_LIVE:
      lcdLine(0, String(nPts ? "TDS cal" + String(nPts) : String("TDS raw")) + "  T:" + tempText());
      lcdLine(1, "TDS : " + ppmText());
      if (measuring)       lcdLine(2, "Measuring... " + String((millis() - measureStart) / 1000) + "s");
      else if (adcError)   lcdLine(2, "Check ADS1115 wires");
      else if (lowState)   lcdLine(2, "Too low / in air");
      else if (overState)  lcdLine(2, "Over range");
      else if (lastStable) lcdLine(2, "Stable");
      else                 lcdLine(2, "Settling...");
      lcdLine(3, measuring ? String("RED = stop") : resultText);
      break;
    case M_MENU:
      drawList(MENU_ITEMS, MENU_COUNT, menuPos);
      break;
    case M_PICK:
      drawList(PICK_ITEMS, SOL_COUNT + 1, pickPos);
      break;
    case M_STD:
      if (stdKind == SK_ZERO) {
        lcdLine(0, "ZERO: probe in air");
        lcdLine(1, "A0  : " + (isnan(lastMv) ? String("---") : String(lastMv, 2) + " mV"));
      } else {
        lcdLine(0, String(stdKind == SK_CAL ? "CAL " : "CHECK ") + fmtPpm(stdRef) + "  T:" + tempText());
        lcdLine(1, "Now : " + ppmText());
      }
      if (adcError)                           lcdLine(2, "Check ADS1115 wires");
      else if (lowState)                      lcdLine(2, "Dip probe in std");
      else if (overState)                     lcdLine(2, "Over range");
      else if (stdN > 0)                      lcdLine(2, "Averaging " + String((stdN + 4) / 5) + "/10s");
      else                                    lcdLine(2, "Settling...");
      lcdLine(3, "RED = cancel");
      break;
    case M_CAL_DONE:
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
      lcdLine(0, "Erase calibration?");
      lcdLine(1, String(nPts) + " pts + zero");
      lcdLine(2, "GREEN = erase");
      lcdLine(3, "RED = keep");
      break;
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
  if (isnan(lastMv) || lowState || overState) resetFilter();
  else addReading(rawPpm(lastMv, tempUse()));

  float mean = 0;
  lastStable = !isnan(lastMv) && !lowState && !overState && isStable(mean);

  // กดวัด 1 ครั้ง: รอจนนิ่ง แล้วค้างผล
  if (mode == M_LIVE && measuring) {
    unsigned long el = millis() - measureStart;
    bool outOfRange = (lowState || overState) && el >= 3000;
    if (lastStable || outOfRange || el >= (unsigned long)MEASURE_MAX) {
      measuring = false;
      if (lowState)        resultText = "Result: " + lowText();
      else if (overState)  resultText = "Result: " + overText();
      else if (lastStable) resultText = "Result: " + fmtPpm(calPpm(mean)) + " ppm";
      else                 resultText = "Result: " + fmtPpm(isnan(filt) ? 0 : calPpm(filt)) + " ppm *";
      Serial.printf("ผลวัด: %s  (%s, %.1f วินาที, %.1f C)\n", resultText.substring(8).c_str(),
                    lastStable || outOfRange ? "นิ่ง" : "ไม่นิ่งภายใน 40 วินาที", el / 1000.0, tempUse());
    }
  }

  // คาลิเบรต/ตรวจ/ตั้งศูนย์: รอนิ่ง แล้วเฉลี่ยต่ออีก 10 วินาที (ถ้าไม่นิ่งระหว่างนั้น เริ่มนับใหม่)
  if (mode == M_STD) {
    if (!lastStable) { stdSumMv = stdSumT = 0; stdN = 0; }
    else { stdSumMv += lastMv; stdSumT += tempUse(); stdN++; }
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

  Wire.begin(21, 22);
  lcd.init();
  lcd.backlight();

  // หา ADS1115 (ไม่เจอ = ใช้ ADC ของ ESP32 แทน)
  Wire1.begin(ADS_SDA, ADS_SCL, (uint32_t)400000);
  Wire1.beginTransmission(ADS_ADDR);
  adsOk = Wire1.endTransmission() == 0 && adsSetRange(0);

  prefs.begin("tdscal", false);
  loadCal();

#ifdef ESP_ARDUINO_VERSION_MAJOR
  Serial.printf("\nESP32 core %d.%d.%d\n", ESP_ARDUINO_VERSION_MAJOR, ESP_ARDUINO_VERSION_MINOR, ESP_ARDUINO_VERSION_PATCH);
#endif
  printCalInfo();
  Serial.println("ปุ่มเขียว: กด 1 ครั้ง = วัด | กดค้าง = เมนู (Calibrate / Check / Zero / Cal points / Erase)");
  Serial.println("ปุ่มแดง: หยุดวัด / ยกเลิก / ย้อนกลับ");
  String calLine = calOtherAdc ? String("Cal was other ADC!")
                 : nPts ? "Cal: " + String(nPts) + " pts" + (zeroMv != 0 ? " + zero" : "")
                 : String("Not calibrated");
  showMessage("TDS meter (ppm)", adsOk ? "ADS1115: 0-1100 ppm" : "ESP32 ADC: 35+ ppm", calLine, "Hold GREEN = menu", 4000);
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
    Serial.printf("TDS: %-10s %-9s T: %s   (A: %.2f mV, %s, ค่าดิบ %.2f)\n", ppmText().c_str(),
                  lastStable ? "Stable" : "Settling", tempText().c_str(), lastMv, rangeName(),
                  isnan(lastMv) ? 0.0 : rawPpm(lastMv, tempUse()));
  }
}
