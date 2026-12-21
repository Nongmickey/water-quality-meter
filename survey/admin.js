/* หลังบ้าน: ดึงคำตอบจาก Google Sheets (ผ่าน Apps Script) แล้วสรุปผล */
(() => {
  "use strict";
  const S = window.SURVEY;
  const API = ((window.SURVEY_CONFIG || {}).API_URL || "").trim();
  const $ = (s) => document.querySelector(s);
  const esc = (v) => String(v == null ? "" : v).replace(/[&<>"']/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[c]));
  const fmt = new Intl.NumberFormat("th-TH");
  const KEY_STORE = "ws_admin_key";

  let rows = [];
  let knownIds = null;
  let shown = 30;
  let timer = 0;

  /* ---------------- โหลดข้อมูล ---------------- */
  async function fetchRows(key) {
    const res = await fetch(API, {
      method: "POST",
      headers: { "Content-Type": "text/plain;charset=utf-8" },
      body: JSON.stringify({ action: "list", key })
    });
    const j = await res.json();
    if (!j.ok) { const e = new Error(j.error || "error"); e.code = j.error; throw e; }
    return j;
  }

  function localRows() {
    try { return JSON.parse(localStorage.getItem("ws_local") || "[]"); } catch (e) { return []; }
  }

  async function refresh(manual) {
    const btn = $("#refreshBtn");
    btn.classList.add("spin");
    try {
      let data;
      if (API) {
        data = await fetchRows(sessionStorage.getItem(KEY_STORE) || "");
        if (data.sheetUrl) { const a = $("#sheetBtn"); a.href = data.sheetUrl; a.hidden = false; }
      } else {
        data = { rows: localRows() };
      }
      setRows(data.rows || []);
      $("#updated").textContent = "อัปเดตล่าสุด " + new Date().toLocaleTimeString("th-TH", { hour: "2-digit", minute: "2-digit", second: "2-digit" }) + " น.";
    } catch (e) {
      if (e.code === "unauthorized") { logout("รหัสผ่านไม่ถูกต้อง"); return; }
      $("#updated").textContent = "โหลดข้อมูลไม่สำเร็จ ลองกดรีเฟรชอีกครั้ง";
      if (manual) toast("โหลดข้อมูลไม่สำเร็จ", true);
    } finally {
      btn.classList.remove("spin");
    }
  }

  function normalize(r) {
    const done = r.completed === true || String(r.completed).toUpperCase() === "TRUE";
    const t = new Date(r.submittedAt);
    return { ...r, completed: done, t: isNaN(t) ? null : t, durationSec: Number(r.durationSec) || 0 };
  }

  function setRows(list) {
    const norm = list.map(normalize).sort((a, b) => (b.t || 0) - (a.t || 0));
    const fresh = knownIds ? norm.filter((r) => !knownIds.has(String(r.id))) : [];
    knownIds = new Set(norm.map((r) => String(r.id)));
    rows = norm;
    render(new Set(fresh.map((r) => String(r.id))));
    if (fresh.length) {
      toast("มีคำตอบใหม่ +" + fresh.length);
      const c = $("#kTotalCard"); c.classList.remove("bump"); void c.offsetWidth; c.classList.add("bump");
    }
  }

  /* ---------------- สรุปผล ---------------- */
  const pct = (n, d) => (d ? Math.round((n / d) * 100) : 0);
  const countBy = (list, key, options) => {
    const m = new Map(options.map((o) => [o, 0]));
    list.forEach((r) => { const v = r[key]; if (v) m.set(v, (m.get(v) || 0) + 1); });
    return m;
  };
  const sameDay = (a, b) => a && b && a.toDateString() === b.toDateString();

  function render(freshIds) {
    const total = rows.length;
    const today = rows.filter((r) => sameDay(r.t, new Date())).length;
    const done = rows.filter((r) => r.completed);
    const never = rows.filter((r) => r.used === "ไม่เคย").length;
    const durs = done.map((r) => r.durationSec).filter((x) => x > 0).sort((a, b) => a - b);
    const med = durs.length ? durs[Math.floor(durs.length / 2)] : 0;

    $("#kTotal").innerHTML = fmt.format(total) + "<small>คน</small>";
    $("#kTotalFoot").textContent = total ? "คำตอบล่าสุด " + (rows[0].t ? rows[0].t.toLocaleString("th-TH", { dateStyle: "medium", timeStyle: "short" }) : "-") : "ยังไม่มีคำตอบ";
    $("#kToday").innerHTML = fmt.format(today) + "<small>คน</small>";
    $("#kTodayFoot").textContent = new Date().toLocaleDateString("th-TH", { dateStyle: "long" });
    $("#kDone").innerHTML = fmt.format(done.length) + "<small>คน</small>";
    $("#kDoneFoot").textContent = pct(done.length, total) + "% ของผู้ตอบทั้งหมด";
    $("#kNo").innerHTML = fmt.format(never) + "<small>คน</small>";
    $("#kNoFoot").textContent = pct(never, total) + "% ของผู้ตอบทั้งหมด";
    $("#kTime").innerHTML = med ? (med >= 60 ? Math.floor(med / 60) + "<small>นาที</small> " + (med % 60) + "<small>วินาที</small>" : med + "<small>วินาที</small>") : "–";

    // ก่อน-หลัง: นับ 2 ตัวเลือกแรก (ด้านบวก) ของแต่ละข้อ จากผู้ที่ตอบครบ
    const top2 = (key) => {
      const opts = S.questions[key].options.slice(0, 2);
      return done.filter((r) => opts.includes(r[key])).length;
    };
    const stat = (id, key, text) => {
      const n = top2(key), p = pct(n, done.length);
      const opts = S.questions[key].options.slice(0, 2).join("” + “");
      $(id).innerHTML = `<div class="t">${text}</div><div class="n">${p}<small>%</small></div>
        <div class="track"><i style="width:${p}%"></i></div>
        <div class="d">${fmt.format(n)} จาก ${fmt.format(done.length)} คน · ตอบ “${esc(opts)}”</div>`;
    };
    stat("#sClean", "clean", "คิดว่าน้ำในโรงเรียนสะอาด");
    stat("#sDrink", "drink", "คิดว่าน้ำกรองดื่มได้");
    stat("#sSafer", "safer", "รู้สึกว่าน้ำปลอดภัยขึ้น");
    stat("#sTrust", "trust", "เชื่อใจการใช้น้ำมากขึ้น");

    // กราฟรายข้อ
    $("#qCharts").innerHTML = Object.entries(S.questions).map(([key, q]) => {
      const base = key === "used" ? rows : done;
      return `<div class="card"><h2>ข้อ ${q.no}. ${esc(q.title)}</h2><p class="sub">ผู้ตอบข้อนี้ ${fmt.format(base.filter((r) => r[key]).length)} คน</p>
        <div class="bars">${bars(countBy(base, key, q.options))}</div></div>`;
    }).join("") + `<div class="card"><h2>จำนวนผู้ตอบตามชั้น</h2><p class="sub">นับทุกคำตอบ</p>
        <div class="bars">${bars(countBy(rows, "grade", S.grades))}</div></div>`;

    // รายวัน 14 วัน
    const days = [];
    for (let i = 13; i >= 0; i--) { const d = new Date(); d.setHours(0, 0, 0, 0); d.setDate(d.getDate() - i); days.push(d); }
    const perDay = days.map((d) => rows.filter((r) => sameDay(r.t, d)).length);
    const maxD = Math.max(1, ...perDay);
    $("#byDay").innerHTML = perDay.map((n, i) => {
      const label = days[i].toLocaleDateString("th-TH", { weekday: "short", day: "numeric", month: "short" });
      return `<div class="col" data-tip="${esc(label)}: ${n} คน">${n ? `<span>${n}</span>` : ""}<i style="height:${(n / maxD) * 100}%"></i></div>`;
    }).join("");
    $("#byDayLabels").innerHTML = days.map((d) => `<span>${d.getDate()}/${d.getMonth() + 1}</span>`).join("");

    renderSuggest(done);
    renderTable(freshIds || new Set());
  }

  /* ---------------- ข้อเสนอแนะ ---------------- */
  let sugAll = false;
  const IDEAS = S.suggestIdeas || [];
  const splitSuggest = (txt) => {
    const parts = String(txt || "").split(" / ").map((x) => x.trim()).filter(Boolean);
    return { ideas: parts.filter((p) => IDEAS.includes(p)), text: parts.filter((p) => !IDEAS.includes(p)).join(" / ") };
  };
  function renderSuggest(done) {
    const withSug = rows.filter((r) => String(r.suggest || "").trim());
    $("#sugSub").textContent = done.length
      ? `ให้ข้อเสนอแนะ ${fmt.format(withSug.length)} คน จากผู้ตอบครบ ${fmt.format(done.length)} คน (${pct(withSug.length, done.length)}%)`
      : "ยังไม่มีคำตอบ";
    const m = new Map(IDEAS.map((i) => [i, 0]));
    withSug.forEach((r) => splitSuggest(r.suggest).ideas.forEach((i) => m.set(i, m.get(i) + 1)));
    $("#sugIdeas").innerHTML = bars(m);
    const texts = withSug.map((r) => ({ r, text: splitSuggest(r.suggest).text })).filter((x) => x.text);
    $("#sugCount").textContent = texts.length ? `(${fmt.format(texts.length)})` : "";
    const view = sugAll ? texts : texts.slice(0, 6);
    $("#sugList").innerHTML = view.length ? view.map(({ r, text }) => `<li><q>${esc(text)}</q>
      <div class="who">${esc(r.name)} ${esc(r.surname)} · ${esc(r.grade)}${r.room ? "/" + esc(r.room) : ""}${r.t ? " · " + r.t.toLocaleString("th-TH", { day: "numeric", month: "short", hour: "2-digit", minute: "2-digit" }) : ""}</div></li>`).join("")
      : '<li class="empty" style="background:none;padding:0">ยังไม่มีข้อความ</li>';
    $("#sugMore").hidden = texts.length <= 6;
    $("#sugMore").textContent = sugAll ? "ย่อ" : `ดูทั้งหมด (${fmt.format(texts.length)})`;
  }

  function bars(map) {
    const total = Array.from(map.values()).reduce((a, b) => a + b, 0);
    if (!total) return '<p class="empty">ยังไม่มีข้อมูล</p>';
    const max = Math.max(...map.values());
    return Array.from(map.entries()).map(([label, n]) => {
      const p = pct(n, total);
      return `<div class="bar" data-tip="${esc(label)}: ${fmt.format(n)} คน (${p}%)">
        <span class="bl">${esc(label)}</span>
        <span class="bt"><i class="${n ? "" : "zero"}" style="width:${max ? (n / max) * 100 : 0}%"></i></span>
        <span class="bv">${fmt.format(n)}<small>${p}%</small></span></div>`;
    }).join("");
  }

  function renderTable(freshIds) {
    const q = $("#search").value.trim().toLowerCase();
    const list = q ? rows.filter((r) => [r.name, r.surname, r.grade, r.room, r.suggest].join(" ").toLowerCase().includes(q)) : rows;
    $("#tblSub").textContent = q ? `พบ ${fmt.format(list.length)} รายการ` : "ใหม่สุดอยู่บน";
    const view = list.slice(0, shown);
    $("#tbody").innerHTML = view.length ? view.map((r, i) => `
      <tr class="${freshIds.has(String(r.id)) ? "new" : ""}">
        <td class="num">${list.length - i}</td>
        <td class="num">${r.t ? r.t.toLocaleString("th-TH", { day: "numeric", month: "short", hour: "2-digit", minute: "2-digit" }) : "-"}</td>
        <td>${esc(r.name)} ${esc(r.surname)}</td>
        <td>${esc(r.grade)}${r.room ? "/" + esc(r.room) : ""}</td>
        <td>${esc(r.used || "-")}</td><td>${esc(r.clean || "-")}</td><td>${esc(r.drink || "-")}</td>
        <td>${esc(r.safer || "-")}</td><td>${esc(r.trust || "-")}</td>
        <td class="sug">${esc(r.suggest || "-")}</td>
        <td>${r.completed ? '<span class="tag ok">ตอบครบ</span>' : '<span class="tag end">จบที่ข้อ 1</span>'}</td>
        <td class="num">${r.durationSec ? r.durationSec + " วิ" : "-"}</td>
      </tr>`).join("") : '<tr><td colspan="12" class="empty">ยังไม่มีคำตอบ</td></tr>';
    $("#moreBtn").hidden = list.length <= shown;
  }

  /* ---------------- CSV ---------------- */
  function downloadCsv() {
    const cols = [["submittedAt", "เวลาส่ง"], ["name", "ชื่อ"], ["surname", "นามสกุล"], ["grade", "ชั้น"], ["room", "ห้อง"]]
      .concat(Object.entries(S.questions).map(([k, q]) => [k, q.no + ". " + q.short]))
      .concat([["suggest", "ข้อเสนอแนะ"], ["completed", "ตอบครบ"], ["durationSec", "ใช้เวลา (วินาที)"], ["device", "อุปกรณ์"]]);
    const cell = (v) => { const s = String(v == null ? "" : v); return /[",\n]/.test(s) ? '"' + s.replace(/"/g, '""') + '"' : s; };
    const lines = [cols.map((c) => cell(c[1])).join(",")].concat(rows.map((r) => cols.map(([k]) => {
      if (k === "submittedAt") return cell(r.t ? r.t.toLocaleString("th-TH") : "");
      if (k === "completed") return r.completed ? "ใช่" : "ไม่";
      return cell(r[k]);
    }).join(",")));
    const blob = new Blob(["\ufeff" + lines.join("\n")], { type: "text/csv;charset=utf-8" });
    const a = document.createElement("a");
    a.href = URL.createObjectURL(blob);
    a.download = "แบบสอบถามการใช้น้ำ-" + new Date().toISOString().slice(0, 10) + ".csv";
    a.click();
    setTimeout(() => URL.revokeObjectURL(a.href), 2000);
  }

  /* ---------------- UI ---------------- */
  function toast(text, bad) {
    const t = $("#toast");
    t.textContent = text; t.style.background = bad ? "var(--bad)" : "";
    t.classList.add("on");
    clearTimeout(t._h); t._h = setTimeout(() => t.classList.remove("on"), 2600);
  }

  const tip = $("#tip");
  document.addEventListener("mousemove", (e) => {
    const el = e.target.closest("[data-tip]");
    if (!el) { tip.classList.remove("on"); return; }
    tip.textContent = el.dataset.tip;
    tip.classList.add("on");
    const x = Math.min(window.innerWidth - tip.offsetWidth - 10, e.clientX + 14);
    tip.style.left = x + "px"; tip.style.top = (e.clientY + 16) + "px";
  });

  function startAuto() {
    clearInterval(timer);
    if ($("#autoRefresh").checked) timer = setInterval(() => { if (!document.hidden) refresh(); }, 30000);
  }

  function showDash() {
    $("#loginCard").hidden = true;
    $("#dash").hidden = false;
    $("#actions").hidden = false;
    $("#meta").hidden = false;
    $("#logoutBtn").hidden = !API;
    refresh();
    startAuto();
  }

  function logout(msg) {
    sessionStorage.removeItem(KEY_STORE);
    clearInterval(timer);
    knownIds = null;
    $("#dash").hidden = true; $("#actions").hidden = true; $("#meta").hidden = true;
    $("#loginCard").hidden = false;
    $("#loginErr").textContent = msg || "";
    $("#keyInput").value = "";
    $("#keyInput").focus();
  }

  $("#loginCard").addEventListener("submit", async (e) => {
    e.preventDefault();
    const key = $("#keyInput").value.trim();
    if (!key) return;
    const b = $("#loginBtn"); b.disabled = true; b.textContent = "กำลังตรวจสอบ…";
    $("#loginErr").textContent = "";
    try {
      await fetchRows(key);
      sessionStorage.setItem(KEY_STORE, key);
      showDash();
    } catch (err) {
      $("#loginErr").textContent = err.code === "unauthorized" ? "รหัสผ่านไม่ถูกต้อง" : "เชื่อมต่อหลังบ้านไม่ได้ ตรวจสอบ URL ใน config.js";
    } finally {
      b.disabled = false; b.textContent = "เข้าสู่ระบบ";
    }
  });
  $("#refreshBtn").addEventListener("click", () => refresh(true));
  $("#csvBtn").addEventListener("click", downloadCsv);
  $("#sugMore").addEventListener("click", () => { sugAll = !sugAll; renderSuggest(rows.filter((r) => r.completed)); });
  $("#logoutBtn").addEventListener("click", () => logout());
  $("#autoRefresh").addEventListener("change", startAuto);
  $("#search").addEventListener("input", () => { shown = 30; renderTable(new Set()); });
  $("#moreBtn").addEventListener("click", () => { shown += 50; renderTable(new Set()); });
  document.addEventListener("visibilitychange", () => { if (!document.hidden && !$("#dash").hidden) refresh(); });

  /* ---------------- เริ่ม ---------------- */
  if (!API) {
    $("#demoBanner").hidden = false;
    showDash();
    window.addEventListener("storage", (e) => { if (e.key === "ws_local") refresh(); });
  } else if (sessionStorage.getItem(KEY_STORE)) {
    showDash();
  } else {
    logout();
  }
})();
