/**
 * หลังบ้านแบบสอบถาม "เรื่องเล่าของน้ำ"
 * เก็บคำตอบลง Google Sheets และส่งข้อมูลให้หน้า admin.html
 *
 * วิธีติดตั้ง (ทำครั้งเดียว) ดูใน survey/README.md
 *   1. สร้าง Google Sheet ใหม่ > ส่วนขยาย (Extensions) > Apps Script
 *   2. ลบโค้ดเดิม แล้ววางโค้ดทั้งไฟล์นี้ > เปลี่ยน ADMIN_KEY ด้านล่าง > บันทึก
 *   3. ทำให้ใช้งานได้ (Deploy) > การทำให้ใช้งานได้รายการใหม่ (New deployment) > เว็บแอป (Web app)
 *      - ดำเนินการในฐานะ (Execute as): ฉัน (Me)
 *      - ผู้ที่มีสิทธิ์เข้าถึง (Who has access): ทุกคน (Anyone)
 *   4. คัดลอก URL ที่ลงท้ายด้วย /exec ไปใส่ใน survey/config.js
 */

// รหัสผ่านสำหรับเข้าหน้าหลังบ้าน — เปลี่ยนเป็นของตัวเองก่อนใช้งานจริง
const ADMIN_KEY = 'water2569';

const SHEET_NAME = 'คำตอบ';
const FIELDS = [
  ['id', 'รหัสคำตอบ'],
  ['submittedAt', 'เวลาส่ง'],
  ['name', 'ชื่อ'],
  ['surname', 'นามสกุล'],
  ['grade', 'ชั้น'],
  ['room', 'ห้อง'],
  ['used', '1. เคยใช้น้ำในโรงเรียน'],
  ['clean', '2. น้ำในโรงเรียนสะอาดแค่ไหน'],
  ['drink', '3. น้ำกรองสะอาดพอจะดื่มไหม'],
  ['safer', '4. หลังรู้ผล ปลอดภัยขึ้นไหม'],
  ['trust', '5. เชื่อใจการใช้น้ำมากขึ้นไหม'],
  ['completed', 'ตอบครบ'],
  ['durationSec', 'ใช้เวลา (วินาที)'],
  ['device', 'อุปกรณ์'],
  ['suggest', 'ข้อเสนอแนะ']
];

function doPost(e) {
  let body;
  try {
    body = JSON.parse((e && e.postData && e.postData.contents) || '{}');
  } catch (err) {
    return json_({ ok: false, error: 'bad json' });
  }
  if (body.action === 'list') return list_(body.key);
  if (body.action === 'submit') return submit_(body.record || {});
  return json_({ ok: false, error: 'unknown action' });
}

function doGet(e) {
  const p = (e && e.parameter) || {};
  if (p.action === 'list') return list_(p.key);
  return json_({ ok: true, service: 'water-survey', time: new Date().toISOString() });
}

function submit_(rec) {
  if (!rec.id || !rec.name) return json_({ ok: false, error: 'missing fields' });
  const lock = LockService.getScriptLock();
  lock.waitLock(15000);
  try {
    const sh = sheet_();
    // กันการส่งซ้ำ (เช่น เน็ตหลุดแล้วส่งใหม่)
    if (sh.getLastRow() > 1) {
      const found = sh.getRange(2, 1, sh.getLastRow() - 1, 1)
        .createTextFinder(String(rec.id)).matchEntireCell(true).findNext();
      if (found) return json_({ ok: true, duplicate: true });
    }
    const row = FIELDS.map(([k]) => {
      if (k === 'submittedAt') return new Date();
      if (k === 'completed') return rec.completed === true;
      if (k === 'durationSec') return Number(rec.durationSec) || 0;
      return clean_(rec[k], k === 'suggest' ? 500 : 120);
    });
    sh.appendRow(row);
    return json_({ ok: true });
  } finally {
    lock.releaseLock();
  }
}

function list_(key) {
  if (String(key || '') !== ADMIN_KEY) return json_({ ok: false, error: 'unauthorized' });
  const sh = sheet_();
  const values = sh.getDataRange().getValues();
  values.shift(); // หัวตาราง
  const rows = values
    .filter((r) => r[0] !== '')
    .map((r) => {
      const o = {};
      FIELDS.forEach(([k], i) => {
        const v = r[i];
        o[k] = v instanceof Date ? v.toISOString() : v;
      });
      return o;
    });
  return json_({
    ok: true,
    rows: rows,
    sheetUrl: SpreadsheetApp.getActiveSpreadsheet().getUrl(),
    serverTime: new Date().toISOString()
  });
}

function sheet_() {
  const ss = SpreadsheetApp.getActiveSpreadsheet();
  let sh = ss.getSheetByName(SHEET_NAME);
  if (!sh) sh = ss.insertSheet(SHEET_NAME, 0);
  if (sh.getLastRow() === 0) {
    sh.appendRow(FIELDS.map(([, label]) => label));
    sh.setFrozenRows(1);
    sh.getRange(1, 1, 1, FIELDS.length).setFontWeight('bold').setBackground('#d9f2fa');
    sh.getRange('B:B').setNumberFormat('dd/MM/yyyy HH:mm:ss');
    sh.setColumnWidths(1, FIELDS.length, 150);
  } else if (sh.getLastColumn() < FIELDS.length) {
    // แผ่นงานเก่าที่สร้างก่อนเพิ่มคอลัมน์ใหม่ (เช่น ข้อเสนอแนะ): เติมหัวตารางที่ขาด
    const from = sh.getLastColumn() + 1;
    const labels = FIELDS.slice(from - 1).map(([, label]) => label);
    sh.getRange(1, from, 1, labels.length).setValues([labels]).setFontWeight('bold').setBackground('#d9f2fa');
    sh.setColumnWidths(from, labels.length, 150);
  }
  return sh;
}

// ตัดช่องว่าง จำกัดความยาว และกันสูตรที่ขึ้นต้นด้วย = + - @
function clean_(v, max) {
  let s = String(v == null ? '' : v).trim().slice(0, max || 120);
  if (/^[=+\-@]/.test(s)) s = "'" + s;
  return s;
}

function json_(obj) {
  return ContentService.createTextOutput(JSON.stringify(obj)).setMimeType(ContentService.MimeType.JSON);
}

// กด Run ฟังก์ชันนี้ในหน้า Apps Script หนึ่งครั้ง เพื่ออนุญาตสิทธิ์และสร้างแผ่นงาน "คำตอบ"
function setup() {
  sheet_();
  Logger.log('พร้อมใช้งาน: ' + SpreadsheetApp.getActiveSpreadsheet().getUrl());
}
