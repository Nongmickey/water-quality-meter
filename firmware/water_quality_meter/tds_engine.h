// ===== วัด TDS แบบละเอียด (ย้ายมาจาก firmware/tds_fine_ppm) =====
// - ใช้ ADS1115 (16 บิต ต่อ I2C ชุดที่ 2 ขา D18/D19) ถ้ามี · ไม่มี = ใช้ ADC ของ ESP32 ขา D34 แทน
// - อ่านแรงดันตลอด 100 ms (ไฟบ้าน 50 Hz ครบ 5 รอบ) ตัดค่าสูง/ต่ำสุดด้านละ 25% แล้วเฉลี่ย เลือกช่วงวัดเอง
// - ตั้งศูนย์ในอากาศ + คาลิเบรตหลายจุด ลากเส้นโค้งเรียบ (PCHIP) ผ่าน (0,0) และทุกจุด
// - ค่าคาลิเบรตเก็บใน Preferences "tdscal" ชุดเดียวกับโปรแกรม tds_fine_ppm (คาลิเบรตที่โปรแกรมไหนก็ใช้ได้ทั้งคู่)
#pragma once
#include <algorithm>

// ---------- ค่าตั้ง ----------
const long  TDS_WINDOW_US = 100000;   // อ่านแรงดันตลอด 100 ms
const int   ESP_SAMPLES   = 256;      // ESP32: อ่าน 256 ครั้งต่อรอบ
const int   ADS_MAX_N     = 1200;     // ADS1115: อ่านได้ประมาณ 800 ครั้งต่อรอบ
const float OVER_MV       = 2300;     // บอร์ด TDS ออกแรงดันได้สูงสุดประมาณ 2.3 V
const float R_FILTER      = 4700;     // ตัวต้านทานกรองระหว่างบอร์ด TDS กับขาอ่าน (ชดเชยแรงดันตก)
const int   MAX_PTS       = 8;        // จุดคาลิเบรตสูงสุด
const float K_MIN = 0.4, K_MAX = 2.5; // ตัวคูณที่ยอมรับได้ (เกินนี้ = น้ำยาผิดหรือสายผิด)
const float ZERO_MAX_MV   = 25;       // ศูนย์ต้องไม่เกิน 25 mV ถ้าเกิน = หัววัดเปียกหรืออยู่ในน้ำ
const float TOL_PCT = 2.0, TOL_MIN = 1.0;   // ตรวจ (Check): PASS = ผิดไม่เกิน 2% หรือไม่เกิน 1 ppm
const int   TDS_MIN_ESP   = 35;       // ไม่มี ADS1115 และไม่มีตัวต้านทานยกระดับ: วัดต่ำกว่าประมาณ 35 ppm ไม่ได้ (ส่งเป็น 0)

// ---------- ตัวต้านทานยกระดับ (TDS_BIAS_OHM ใน config.h) ----------
// ตัวต้านทานจาก 3V3 ไปจุด D34 ยกแรงดันขึ้นคงที่ประมาณ 150 mV (พ้นช่วงต่ำกว่า 75 mV ที่ ESP32 อ่านไม่ได้)
// โปรแกรมหักส่วนที่ยกออก (ค่าศูนย์) และชดเชยสัญญาณที่ลดลงเล็กน้อย (ตัวแบ่งแรงดัน 4.7k กับตัวต้านทานยกระดับ)
bool  tdsBiased()  { return TDS_BIAS_OHM > 0; }
float biasMv()     { return tdsBiased() ? VREF_MV * R_FILTER / (TDS_BIAS_OHM + R_FILTER) : 0; }   // ค่าศูนย์ตามทฤษฎี
float biasGain()   { return tdsBiased() ? (TDS_BIAS_OHM + R_FILTER) / TDS_BIAS_OHM : 1; }
float overMv()     { return OVER_MV / biasGain() + biasMv(); }   // แรงดันที่จุด D34 เมื่อบอร์ด TDS ออกสูงสุด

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
const char *SOL_NAMES[] = {"707 KCl 1413uS", "534 = 707+359 1:1", "359 = 707 + water", "271 = 359+182 1:1",
                           "182 = 359 + water", "137 = 182+92 1:1", "92 = 182 + water", "1000 KCl 1.066g/L"};
const int SOL_COUNT = 8;

// ---------- ตัวแปร ----------
Preferences tdsPrefs;
bool  adsOk = false;                  // พบ ADS1115 ตอนเปิดเครื่อง
int   espRange = 0, adsRange = 0, adsRangeSet = -1;
bool  tdsLow = false, tdsOver = false, tdsAdcError = false;
float tdsSpread = 0;                  // ความแกว่งของสัญญาณ (mV) ใช้ดูว่าสายหลุด

struct CalPt { float mv, tempC, ref; };
CalPt pts[MAX_PTS];  int nPts = 0;    // เรียงจากน้ำยาเจือจางไปเข้ม
float ptRaw[MAX_PTS];                 // ค่าดิบ (ppm สูตรมาตรฐาน) ของแต่ละจุด
float zeroMv = 0;                     // แรงดันตอนหัววัดอยู่ในอากาศ
bool  calOtherAdc = false;            // ค่าคาลิเบรตที่จำไว้ทำกับตัวแปลงอีกแบบ (ใช้ไม่ได้)
CalPt newPts[MAX_PTS]; int newN = 0;  // จุดชุดใหม่ รอกดบันทึก
int   adcKind() { return (adsOk ? 1 : 0) + (tdsBiased() ? 2 : 0); }   // ค่าคาลิเบรตใช้ได้เฉพาะวงจรแบบเดียวกัน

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
    while (micros() - t0 < (unsigned long)i * (TDS_WINDOW_US / ESP_SAMPLES)) { }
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
  tdsSpread = buf[ESP_SAMPLES - 1 - trim / 4] - buf[trim / 4];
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
  while (micros() - t0 < (unsigned long)TDS_WINDOW_US && n < ADS_MAX_N) {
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
  tdsSpread = (buf[n - 1 - trim / 4] - buf[trim / 4]) * R.fsMv / 32768.0;
  float mv = sum / (float)(n - 2 * trim) * R.fsMv / 32768.0;
  return mv * (1.0 + R_FILTER / R.zin);
}

// อ่าน TDS เป็น mV โดยเลือกช่วงวัดให้เอง (ช่วงละเอียดที่สุดที่ค่ายังไม่เกิน)
float readTdsMv() {
  float mv = 0, zeroFrac = 0, satFrac = 0;
  for (int tries = 0; tries < 6; tries++) {
    if (adsOk) {
      mv = sampleAds(satFrac);
      if (isnan(mv)) { tdsAdcError = true; return NAN; }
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
  tdsAdcError = false;
  // ESP32 อ่านต่ำกว่าประมาณ 75 mV ไม่ได้ (หัววัดอยู่ในอากาศ หรือน้ำบริสุทธิ์มาก)
  if (adsOk) tdsLow = false;
  else if (espRange == 0 && zeroFrac > 0.3) tdsLow = true;
  else if (espRange > 0 || zeroFrac < 0.1) tdsLow = false;
  // เกินที่บอร์ด TDS วัดได้
  if (mv > overMv()) tdsOver = true;
  else if (mv < overMv() - 50) tdsOver = false;
  return mv;
}

const char *tdsRangeName() { return adsOk ? ADS_RANGES[adsRange].name : ESP_RANGES[espRange].name; }

// ---------- แปลงเป็น ppm ----------
// ค่าดิบ: หักศูนย์ + ชดเชยอุณหภูมิเป็น 25 °C + สูตร DFRobot (ยังไม่แก้คาลิเบรต)
float rawPpm(float mv, float tempC) {
  float t = isnan(tempC) ? 25.0 : tempC;
  float v = (mv - zeroMv) * biasGain() / 1000.0 / (1.0 + 0.02 * (t - 25.0));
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
  return y > 0 ? y : 0;
}

float tdsPpm(float mv, float tempC) { return calPpm(rawPpm(mv, tempC)); }
float tdsLowPpm(float mv, float tempC) { return calPpm(rawPpm(mv, tempC)); }
String fmtPpm(float p) { return p < 99.95 ? String(p, 1) : String(p, 0); }   // ต่ำกว่า 100 แสดงทศนิยม 1 ตำแหน่ง

// ---------- เก็บ/โหลดค่าคาลิเบรต ----------
void tdsSaveCal() {
  tdsPrefs.putInt("n", nPts);
  tdsPrefs.putBytes("pts", pts, sizeof(pts));
  tdsPrefs.putFloat("zero", zeroMv);
  tdsPrefs.putInt("adc", adcKind());
  calOtherAdc = false;
}

// use = false: โหมดค่าดิบ ไม่ใช้ค่าคาลิเบรต
void tdsLoadCal(bool use) {
  nPts = 0;
  zeroMv = biasMv();                  // ยังไม่ตั้งศูนย์ = ใช้ค่าตามทฤษฎี (ไม่มีตัวต้านทานยกระดับ = 0)
  calOtherAdc = false;
  if (use) {
    int adc = tdsPrefs.getInt("adc", -1);
    nPts = tdsPrefs.getInt("n", 0);
    zeroMv = tdsPrefs.getFloat("zero", biasMv());
    if (nPts < 0 || nPts > MAX_PTS) nPts = 0;
    if (nPts > 0 && tdsPrefs.getBytes("pts", pts, sizeof(pts)) != sizeof(pts)) nPts = 0;
    if (adc >= 0 && adc != adcKind() && (nPts > 0 || zeroMv != biasMv())) {
      calOtherAdc = true;             // เช่น คาลิเบรตตอนมี ADS1115 แล้วถอดออก หรือเพิ่งใส่ตัวต้านทานยกระดับ
      nPts = 0;
      zeroMv = biasMv();
    }
  }
  updateRaw();
}

// ค่าศูนย์ที่วัดได้สมเหตุสมผลไหม (หัววัดแห้งอยู่ในอากาศ)
bool zeroOk(float mv) {
  if (!tdsBiased()) return fabs(mv) <= ZERO_MAX_MV;
  if (!adsOk && tdsLow) return false;              // ยังอยู่ในช่วงที่ ESP32 อ่านไม่ได้ = ไม่ได้ต่อตัวต้านทานจริง
  return fabs(mv - biasMv()) <= 0.4 * biasMv();   // ตัวต้านทาน ±5% + ไฟ 3V3 ±3% + ความต้านทานขาออกบอร์ด
}

// รวมจุดใหม่เข้ากับจุดเดิม (น้ำยาค่าเดียวกัน = แทนที่) แล้วตรวจลำดับ
bool tdsBuildNewPoints(CalPt p, String &why) {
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

void tdsSaveNewPoints() {
  for (int i = 0; i < newN; i++) pts[i] = newPts[i];
  nPts = newN;
  updateRaw();
  tdsSaveCal();
}

void tdsEraseCal() {
  nPts = 0;
  zeroMv = biasMv();
  calOtherAdc = false;
  tdsPrefs.remove("n");
  tdsPrefs.remove("pts");
  tdsPrefs.remove("zero");
  tdsPrefs.remove("adc");
}

// หา ADS1115 ตอนเปิดเครื่อง (ไม่เจอ = ใช้ ADC ของ ESP32 แทน)
void tdsInit() {
  analogRead(PIN_TDS);                // เปิดใช้ขาอนาล็อกก่อนตั้งช่วงวัด
  Wire1.begin(ADS_SDA, ADS_SCL, (uint32_t)400000);
  Wire1.beginTransmission(ADS_ADDR);
  adsOk = Wire1.endTransmission() == 0 && adsSetRange(0);
  tdsPrefs.begin("tdscal", false);
}
