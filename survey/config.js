// ตั้งค่าการเชื่อมต่อหลังบ้าน (Google Sheets ผ่าน Google Apps Script)
//
// 1) ทำตามขั้นตอนใน survey/README.md เพื่อสร้าง Web app จาก apps-script/Code.gs
// 2) คัดลอก URL ที่ลงท้ายด้วย /exec มาวางใน API_URL ด้านล่าง แล้วบันทึก
//
// ถ้า API_URL ยังว่าง แบบสอบถามจะยังใช้ได้ แต่คำตอบจะถูกเก็บไว้ในเครื่องที่ตอบเท่านั้น (โหมดทดลอง)
window.SURVEY_CONFIG = {
  API_URL: "https://script.google.com/macros/s/AKfycbx-ZW6C94WCDNb9OF5uiOKdYiw-jGX4W71p7IXDmSm-oc6RMh6daAdeAyBlJwtoJ8aTaQ/exec"
};
