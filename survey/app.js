/* เรื่องเล่าของน้ำ · ตัวควบคุมแบบสอบถาม */
(() => {
  "use strict";

  const S = window.SURVEY;
  const API = ((window.SURVEY_CONFIG || {}).API_URL || "").trim();
  const $ = (s, r = document) => r.querySelector(s);
  const $$ = (s, r = document) => Array.from(r.querySelectorAll(s));
  const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

  // ข้อความที่เสียงบรรยายพูด (ใช้กับเสียงสำรองของเครื่อง ถ้าไฟล์เสียงเล่นไม่ได้)
  const SAY = {
    info: "ก่อนเริ่ม ขอรู้จักคุณสักนิด กรอกชื่อ นามสกุล และชั้นเรียนได้เลย",
    i1: "ทุกวันที่โรงเรียน เราใช้น้ำกันจนเคยชิน",
    i2: "ล้างมือ ล้างหน้า เติมน้ำใส่ขวด แล้วยกดื่ม โดยไม่ทันได้คิด",
    i3: "แบบสอบถามนี้ ทำขึ้นเพื่อเก็บข้อมูล ความพึงพอใจในการใช้น้ำในโรงเรียน",
    i4: "มีแค่ห้าคำถาม ใช้เวลาไม่ถึงสองนาที ตอบตามที่รู้สึกจริงๆ ได้เลย",
    q1: "คำถามแรก คุณเคยใช้น้ำ บริเวณต่างๆ ของโรงเรียนไหม",
    q2: "น้ำที่ดูใส อาจมีสิ่งที่ตาเรามองไม่เห็น แล้วคุณคิดว่า น้ำในโรงเรียนสะอาดแค่ไหน",
    q3: "ยิ่งเป็นน้ำกรอง ที่เราดื่มกันทุกวัน คุณคิดว่ามันสะอาดมากพอ ที่คุณจะกล้าดื่มไหม",
    r1: "แต่ความจริงเป็นอย่างไร เราไม่อยากให้ใครต้องเดา",
    r2: "เราจึงสร้างเครื่องวัดคุณภาพน้ำ แล้วเก็บตัวอย่างน้ำ จากหกจุดทั่วโรงเรียน",
    r3: "เครื่องจะวัดค่าความเป็นกรดด่าง ปริมาณสารที่ละลายในน้ำ และอุณหภูมิของน้ำ",
    r4: "จากนั้น ให้เอไอ ตรวจสอบและวิเคราะห์ผลอย่างละเอียด เทียบกับเกณฑ์มาตรฐาน",
    r5: "ผลการตรวจทั้งหกจุด ได้คะแนนเฉลี่ย แปดสิบแปด จากหนึ่งร้อยคะแนน",
    r6: "สรุปได้ว่า น้ำในโรงเรียนของเรา มีคุณภาพดีมาก และปลอดภัยสำหรับการอุปโภคบริโภค",
    q4: "เมื่อรู้ผลแล้ว ตอนนี้คุณคิดว่า น้ำที่ผ่านการวัดแล้ว มีความปลอดภัยขึ้นหรือไม่",
    q5: "คำถามสุดท้าย คุณมีความเชื่อใจ ในการใช้น้ำในโรงเรียนมากขึ้นหรือไม่",
    thanks: "ขอบคุณมาก ที่ร่วมตอบแบบสอบถาม ทุกคำตอบของคุณ ช่วยให้น้ำในโรงเรียนของเราดีขึ้น",
    bye: "ขอบคุณที่สละเวลานะ ไว้ลองใช้น้ำในโรงเรียนแล้ว กลับมาเล่าให้เราฟังอีกครั้ง"
  };
  // ความยาวไฟล์เสียง (วินาที) ใช้คุมจังหวะเรื่องเล่า
  const DUR = {
    info: 5.7, i1: 4.4, i2: 6.1, i3: 6.7, i4: 6.6, q1: 4.8, q2: 6.6, q3: 7.8,
    r1: 4.5, r2: 7.5, r3: 6.8, r4: 6.5, r5: 5.6, r6: 8.5, q4: 7.2, q5: 6.5, thanks: 7.4, bye: 7.0
  };

  /* ---------------- สถานะ ---------------- */
  const newId = () => Date.now().toString(36) + "-" + Math.random().toString(36).slice(2, 8);
  let state;
  function resetState() {
    state = { id: newId(), startedAt: Date.now(), name: "", surname: "", grade: "", room: "", answers: {}, submitted: false };
  }
  resetState();

  /* =========================================================
     เสียง: เสียงบรรยาย + เสียงบรรยากาศ (สร้างด้วย Web Audio)
     ========================================================= */
  const Sound = {
    on: localStorage.getItem("ws_sound") !== "off",
    el: new Audio(),
    ctx: null,
    bus: null,
    moods: {},
    mood: "calm",
    narrToken: 0,
    heartTimer: null,

    unlock() {
      const AC = window.AudioContext || window.webkitAudioContext;
      if (!this.ctx && AC) {
        try { this.ctx = new AC(); this.buildAmbient(); } catch (e) { this.ctx = null; }
      }
      if (this.ctx && this.ctx.state === "suspended") this.ctx.resume();
      this.el.preload = "auto";
      this.el.setAttribute("playsinline", "");
      this.applyOn();
    },

    noiseBuffer(sec) {
      const ctx = this.ctx, len = ctx.sampleRate * sec;
      const buf = ctx.createBuffer(1, len, ctx.sampleRate), d = buf.getChannelData(0);
      let last = 0;
      for (let i = 0; i < len; i++) { const w = Math.random() * 2 - 1; last = (last + 0.02 * w) / 1.02; d[i] = last * 3.2; }
      return buf;
    },

    buildAmbient() {
      const ctx = this.ctx;
      this.bus = ctx.createGain(); this.bus.gain.value = 0; this.bus.connect(ctx.destination);
      const mk = () => { const g = ctx.createGain(); g.gain.value = 0; g.connect(this.bus); return g; };

      // calm: เสียงน้ำไหลเบาๆ
      const calm = mk();
      const n = ctx.createBufferSource(); n.buffer = this.noiseBuffer(4); n.loop = true;
      const bp = ctx.createBiquadFilter(); bp.type = "bandpass"; bp.frequency.value = 700; bp.Q.value = 0.7;
      const lfo = ctx.createOscillator(); lfo.frequency.value = 0.13;
      const lfoG = ctx.createGain(); lfoG.gain.value = 260; lfo.connect(lfoG); lfoG.connect(bp.frequency);
      n.connect(bp); bp.connect(calm); n.start(); lfo.start();
      this.moods.calm = { g: calm, level: 0.22 };

      // dark: เสียงต่ำหลอนๆ
      const dark = mk();
      const lp = ctx.createBiquadFilter(); lp.type = "lowpass"; lp.frequency.value = 220; lp.Q.value = 6;
      [55, 55.6, 82.4].forEach((f, i) => {
        const o = ctx.createOscillator(); o.type = i === 2 ? "triangle" : "sawtooth"; o.frequency.value = f;
        const g = ctx.createGain(); g.gain.value = i === 2 ? 0.12 : 0.22; o.connect(g); g.connect(lp); o.start();
      });
      const lfo2 = ctx.createOscillator(); lfo2.frequency.value = 0.08;
      const lfo2G = ctx.createGain(); lfo2G.gain.value = 120; lfo2.connect(lfo2G); lfo2G.connect(lp.frequency); lfo2.start();
      lp.connect(dark);
      this.moods.dark = { g: dark, level: 0.5 };

      // bright: คอร์ดสว่างนุ่มๆ
      const bright = mk();
      [261.63, 329.63, 392, 523.25].forEach((f, i) => {
        const o = ctx.createOscillator(); o.type = "sine"; o.frequency.value = f;
        const g = ctx.createGain(); g.gain.value = 0.05;
        const t = ctx.createOscillator(); t.frequency.value = 0.18 + i * 0.07;
        const tg = ctx.createGain(); tg.gain.value = 0.035; t.connect(tg); tg.connect(g.gain);
        o.connect(g); g.connect(bright); o.start(); t.start();
      });
      this.moods.bright = { g: bright, level: 0.5 };
    },

    applyOn() {
      if (!this.ctx) return;
      const t = this.ctx.currentTime;
      this.bus.gain.cancelScheduledValues(t);
      this.bus.gain.setTargetAtTime(this.on ? 0.55 : 0, t, 0.3);
      this.setMood(this.mood, true);
    },

    setMood(m, force) {
      if (m === this.mood && !force) return;
      this.mood = m;
      if (this.ctx) {
        const t = this.ctx.currentTime;
        for (const k in this.moods) {
          const md = this.moods[k];
          md.g.gain.cancelScheduledValues(t);
          md.g.gain.setTargetAtTime(k === m ? md.level : 0, t, 0.8);
        }
      }
      clearInterval(this.heartTimer);
      if (m === "dark") this.heartTimer = setInterval(() => this.heartbeat(), 1400);
    },

    heartbeat() {
      if (!this.ctx || !this.on) return;
      const ctx = this.ctx, t = ctx.currentTime;
      [0, 0.22].forEach((dt, i) => {
        const o = ctx.createOscillator(), g = ctx.createGain();
        o.type = "sine"; o.frequency.setValueAtTime(62, t + dt); o.frequency.exponentialRampToValueAtTime(38, t + dt + 0.18);
        g.gain.setValueAtTime(0.0001, t + dt); g.gain.exponentialRampToValueAtTime(i ? 0.35 : 0.5, t + dt + 0.02);
        g.gain.exponentialRampToValueAtTime(0.0001, t + dt + 0.25);
        o.connect(g); g.connect(this.bus); o.start(t + dt); o.stop(t + dt + 0.3);
      });
    },

    sfx(type) {
      if (!this.ctx || !this.on) return;
      const ctx = this.ctx, t = ctx.currentTime;
      const tone = (f1, f2, at, len, vol, wave) => {
        const o = ctx.createOscillator(), g = ctx.createGain();
        o.type = wave || "sine";
        o.frequency.setValueAtTime(f1, t + at); o.frequency.exponentialRampToValueAtTime(f2, t + at + len);
        g.gain.setValueAtTime(0.0001, t + at); g.gain.exponentialRampToValueAtTime(vol, t + at + 0.015);
        g.gain.exponentialRampToValueAtTime(0.0001, t + at + len);
        o.connect(g); g.connect(ctx.destination); o.start(t + at); o.stop(t + at + len + 0.05);
      };
      if (type === "tap") tone(520, 880, 0, 0.14, 0.16);
      if (type === "pick") { tone(660, 990, 0, 0.12, 0.18); tone(990, 1320, 0.07, 0.16, 0.12); }
      if (type === "drop") tone(1200, 380, 0, 0.22, 0.2);
      if (type === "chime") [523.25, 659.25, 783.99, 1046.5].forEach((f, i) => tone(f, f * 1.001, i * 0.11, 0.9, 0.12));
      if (type === "sting") { tone(110, 70, 0, 0.9, 0.28, "sawtooth"); tone(116, 72, 0, 0.9, 0.18, "sawtooth"); }
    },

    // เล่นเสียงบรรยาย คืน Promise ที่จบเมื่อพูดจบ (หรือทันทีถ้าปิดเสียง)
    narrate(key) {
      const token = ++this.narrToken;
      this.stopNarration(true);
      if (!this.on || !key) return Promise.resolve("off");
      return new Promise((resolve) => {
        let done = false;
        const finish = (why) => { if (done) return; done = true; this.duck(false); cleanup(); resolve(why); };
        const onEnd = () => finish("ended");
        const onErr = () => { if (token === this.narrToken) this.speak(key).then(() => finish("tts")); else finish("cancel"); };
        const cleanup = () => { this.el.removeEventListener("ended", onEnd); this.el.removeEventListener("error", onErr); };
        this.el.addEventListener("ended", onEnd);
        this.el.addEventListener("error", onErr);
        this._cancel = () => finish("cancel");
        this.el.src = "assets/voice/" + key + ".mp3";
        this.duck(true);
        const p = this.el.play();
        if (p && p.catch) p.catch((e) => { if (e && e.name === "AbortError") return finish("cancel"); onErr(); });
      });
    },

    // เสียงสำรอง: ใช้เสียงอ่านภาษาไทยของเครื่อง
    speak(key) {
      return new Promise((resolve) => {
        const synth = window.speechSynthesis;
        if (!synth || !SAY[key]) return resolve();
        const v = synth.getVoices().find((x) => /^th/i.test(x.lang));
        if (!v) return resolve();
        const u = new SpeechSynthesisUtterance(SAY[key]);
        u.lang = "th-TH"; u.voice = v; u.rate = 1;
        u.onend = u.onerror = () => resolve();
        synth.cancel(); synth.speak(u);
      });
    },

    stopNarration(silent) {
      try { this.el.pause(); } catch (e) {}
      if (window.speechSynthesis) window.speechSynthesis.cancel();
      if (this._cancel) { const c = this._cancel; this._cancel = null; c(); }
      if (!silent) this.narrToken++;
    },

    duck(on) {
      if (!this.ctx) return;
      const t = this.ctx.currentTime;
      this.bus.gain.cancelScheduledValues(t);
      this.bus.gain.setTargetAtTime(this.on ? (on ? 0.28 : 0.55) : 0, t, 0.25);
    },

    toggle() {
      this.on = !this.on;
      localStorage.setItem("ws_sound", this.on ? "on" : "off");
      if (!this.on) this.stopNarration();
      this.applyOn();
      return this.on;
    }
  };

  /* =========================================================
     ภาพเคลื่อนไหวพื้นหลัง (ฟองน้ำ / ฝุ่นหลอน / ประกาย / พลุหยดน้ำ)
     ========================================================= */
  const FX = {
    cv: $("#fx"), ctx: null, w: 0, h: 0, dpr: 1, parts: [], confetti: [], mode: "calm", raf: 0,
    init() {
      this.ctx = this.cv.getContext("2d");
      const resize = () => {
        this.dpr = Math.min(2, window.devicePixelRatio || 1);
        this.w = this.cv.clientWidth; this.h = this.cv.clientHeight;
        this.cv.width = this.w * this.dpr; this.cv.height = this.h * this.dpr;
        this.ctx.setTransform(this.dpr, 0, 0, this.dpr, 0, 0);
      };
      resize(); window.addEventListener("resize", resize);
      for (let i = 0; i < 26; i++) this.parts.push(this.spawn(true));
      const loop = () => { this.draw(); this.raf = requestAnimationFrame(loop); };
      loop();
    },
    spawn(anywhere) {
      return {
        x: Math.random() * this.w, y: anywhere ? Math.random() * this.h : this.h + 20,
        r: 2 + Math.random() * 6, s: 0.25 + Math.random() * 0.7, ph: Math.random() * 6.28, a: 0.25 + Math.random() * 0.45
      };
    },
    setMode(m) { this.mode = m; },
    burst(n = 90) {
      const cols = ["#2bb5e6", "#00a86b", "#5fd0ea", "#ffd166", "#ff8fa0", "#ffffff"];
      for (let i = 0; i < n; i++) {
        this.confetti.push({
          x: this.w / 2 + (Math.random() - 0.5) * 60, y: this.h * 0.38,
          vx: (Math.random() - 0.5) * 9, vy: -6 - Math.random() * 7, g: 0.22 + Math.random() * 0.08,
          r: 4 + Math.random() * 5, c: cols[i % cols.length], rot: Math.random() * 6.28, vr: (Math.random() - 0.5) * 0.3, life: 1
        });
      }
    },
    draw() {
      const c = this.ctx; if (!c) return;
      c.clearRect(0, 0, this.w, this.h);
      const t = performance.now() / 1000;
      for (const p of this.parts) {
        if (this.mode === "calm") {
          p.y -= p.s; p.x += Math.sin(t + p.ph) * 0.3;
          if (p.y < -20) Object.assign(p, this.spawn(false));
          c.beginPath(); c.arc(p.x, p.y, p.r, 0, 6.283);
          c.strokeStyle = `rgba(255,255,255,${p.a})`; c.lineWidth = 1.4; c.stroke();
          c.beginPath(); c.arc(p.x - p.r * 0.35, p.y - p.r * 0.35, p.r * 0.25, 0, 6.283);
          c.fillStyle = `rgba(255,255,255,${p.a})`; c.fill();
        } else if (this.mode === "dark") {
          p.y -= p.s * 0.25; p.x += Math.sin(t * 0.6 + p.ph) * 0.4;
          if (p.y < -20) Object.assign(p, this.spawn(false));
          c.beginPath(); c.arc(p.x, p.y, p.r * 0.45, 0, 6.283);
          c.fillStyle = `rgba(150,200,110,${p.a * 0.45})`; c.fill();
        } else {
          const tw = (Math.sin(t * 2 + p.ph * 3) + 1) / 2;
          p.y -= p.s * 0.15; if (p.y < -20) Object.assign(p, this.spawn(false));
          const r = p.r * 0.7 * tw + 0.5;
          c.save(); c.translate(p.x, p.y); c.rotate(0.785);
          c.fillStyle = `rgba(43,155,244,${0.15 + tw * 0.35})`;
          c.fillRect(-r / 2, -r / 2, r, r); c.restore();
        }
      }
      for (let i = this.confetti.length - 1; i >= 0; i--) {
        const q = this.confetti[i];
        q.vy += q.g; q.x += q.vx; q.y += q.vy; q.vx *= 0.99; q.rot += q.vr;
        if (q.vy > 0) q.life -= 0.006;
        if (q.y > this.h + 30 || q.life <= 0) { this.confetti.splice(i, 1); continue; }
        c.save(); c.globalAlpha = Math.max(0, q.life); c.translate(q.x, q.y); c.rotate(q.rot);
        c.fillStyle = q.c; c.beginPath();
        c.moveTo(0, -q.r * 1.3); c.bezierCurveTo(q.r, -q.r * 0.2, q.r, q.r, 0, q.r); c.bezierCurveTo(-q.r, q.r, -q.r, -q.r * 0.2, 0, -q.r * 1.3);
        c.fill(); c.restore();
      }
    }
  };

  /* =========================================================
     ฉากและการเปลี่ยนฉาก
     ========================================================= */
  const scenes = {};
  $$(".scene").forEach((el) => (scenes[el.dataset.scene] = el));
  let current = "cover";
  const history = [];
  const backBtn = $("#backBtn");
  const progress = $("#progress");
  const Q_ORDER = ["q1", "q2", "q3", "q4", "q5"];

  const NEXT = {
    cover: () => "info",
    info: () => "intro",
    intro: () => "q1",
    q1: () => (state.answers.used === "เคย" ? "q2" : "bye"),
    q2: () => "q3",
    q3: () => "reveal",
    reveal: () => "q4",
    q4: () => "q5",
    q5: () => "thanks"
  };

  function setMood(m) {
    if (!m) return;
    document.body.dataset.mood = m;
    FX.setMode(m);
    Sound.setMood(m);
    const meta = $('meta[name="theme-color"]');
    if (meta) meta.content = m === "dark" ? "#070d0b" : m === "bright" ? "#00a86b" : "#0a9cc0";
  }

  function updateChrome(id) {
    const showBack = ["info", "q1", "q2", "q3", "q4", "q5"].includes(id);
    backBtn.hidden = !showBack;
    const qi = Q_ORDER.indexOf(id);
    const show = qi >= 0 || id === "thanks" || id === "bye";
    progress.classList.toggle("show", show);
    let done = 0;
    if (qi >= 0) done = qi;
    else if (id === "reveal") done = 3;
    else if (id === "thanks") done = 5;
    else if (id === "bye") done = 1;
    $$("i", progress).forEach((el, i) => {
      el.classList.toggle("done", i < done);
      el.classList.toggle("now", i === qi);
    });
  }

  function go(id, opts = {}) {
    if (!scenes[id] || id === current) return;
    const from = scenes[current];
    leaveScene(current);
    from.classList.remove("is-active");
    from.classList.add("is-leaving");
    setTimeout(() => from.classList.remove("is-leaving"), 700);
    if (!opts.back && !opts.noHistory) history.push(current);
    current = id;
    const to = scenes[id];
    to.scrollTop = 0;
    to.classList.add("is-active");
    updateChrome(id);
    enterScene(id, opts);
  }

  function next() {
    const n = NEXT[current] && NEXT[current]();
    if (n) go(n);
  }

  function back() {
    Sound.sfx("tap");
    const prev = history.pop();
    if (prev && prev !== "cover") go(prev, { back: true });
    else if (prev === "cover") go("cover", { back: true });
  }

  function enterScene(id, opts) {
    const el = scenes[id];
    if (el.classList.contains("story")) {
      Story.start(el, opts.back ? "last" : 0);
      return;
    }
    setMood(el.dataset.mood);
    if (el.dataset.q) restorePick(el);
    if (id === "q2" || id === "q3") Sound.sfx("sting");
    if (id === "thanks") { setTimeout(() => { FX.burst(110); Sound.sfx("chime"); }, 500); }
    if (id === "thanks" || id === "bye") submit(id);
    const voice = el.dataset.voice;
    // ฉากแรกหลังกด "เริ่มเลย" ต้องเล่นเสียงทันทีในจังหวะที่ผู้ใช้กด เพื่อปลดล็อกเสียงบน iPhone
    if (voice && id === "info") Sound.narrate(voice);
    else if (voice) setTimeout(() => { if (current === id) Sound.narrate(voice); }, 550);
  }

  function leaveScene(id) {
    Sound.stopNarration();
    if (scenes[id] && scenes[id].classList.contains("story")) Story.stop();
  }

  /* =========================================================
     เรื่องเล่าแบบ stories
     ========================================================= */
  const Story = {
    el: null, beats: [], i: 0, timer: 0, token: 0,
    start(el, at) {
      this.el = el;
      this.beats = $$(".beat", el);
      const bars = $(".story-bars", el);
      if (!bars.children.length) bars.innerHTML = this.beats.map(() => "<i><b></b></i>").join("");
      this.show(at === "last" ? this.beats.length - 1 : at);
    },
    stop() {
      this.token++;
      clearTimeout(this.timer);
      if (this.el) $$(".beat", this.el).forEach((b) => b.classList.remove("on"));
    },
    show(i) {
      const token = ++this.token;
      clearTimeout(this.timer);
      this.i = i;
      const beat = this.beats[i];
      this.beats.forEach((b, k) => b.classList.toggle("on", k === i));
      const mood = beat.dataset.mood || this.el.dataset.mood;
      setMood(mood);
      this.el.classList.toggle("light-ui", this.el.classList.contains("reveal") && mood === "bright");
      onBeat(beat);

      const bars = $$(".story-bars i", this.el);
      const key = beat.dataset.voice;
      const dur = (DUR[key] || 5) + 1.8;
      bars.forEach((b, k) => {
        b.classList.remove("run");
        b.classList.toggle("done", k < i);
      });
      void bars[i].offsetWidth; // เริ่มแอนิเมชันใหม่
      bars[i].style.setProperty("--dur", dur + "s");
      bars[i].classList.add("run");

      const last = i === this.beats.length - 1;
      const btn = $(".story-next", this.el);
      btn.classList.toggle("final", last);
      btn.firstChild.textContent = last ? (this.el.dataset.scene === "intro" ? "เริ่มตอบคำถาม " : "ไปคำถามต่อไป ") : "ถัดไป ";

      // เดินหน้าอัตโนมัติเมื่อทั้งเวลาและเสียงบรรยายจบ (ฉากสุดท้ายรอให้กดเอง)
      const timeUp = new Promise((r) => (this.timer = setTimeout(r, dur * 1000)));
      const spoken = sleep(250).then(() => (token === this.token ? Sound.narrate(key) : null));
      if (!last) Promise.all([timeUp, spoken]).then(() => { if (token === this.token) this.forward(); });
    },
    forward() {
      if (this.i < this.beats.length - 1) { Sound.sfx("tap"); this.show(this.i + 1); }
      else { Sound.sfx("tap"); next(); }
    },
    backward() {
      if (this.i > 0) { Sound.sfx("tap"); this.show(this.i - 1); }
      else if (history.length) back();
    }
  };

  $$(".story").forEach((st) => {
    $(".tap-zone.next", st).addEventListener("click", () => Story.forward());
    $(".tap-zone.prev", st).addEventListener("click", () => Story.backward());
    $(".story-next", st).addEventListener("click", () => Story.forward());
  });

  // ทำให้ข้อความในเรื่องเล่าค่อยๆ ปรากฏทีละวลี
  function wrapWords(root) {
    let idx = 0;
    const walk = (node) => {
      Array.from(node.childNodes).forEach((ch) => {
        if (ch.nodeType === 3) {
          const parts = ch.textContent.split(/(\s+)/);
          const frag = document.createDocumentFragment();
          parts.forEach((p) => {
            if (!p) return;
            if (/^\s+$/.test(p)) { frag.appendChild(document.createTextNode(" ")); return; }
            const s = document.createElement("span");
            s.className = "w"; s.style.setProperty("--wi", idx++); s.textContent = p;
            frag.appendChild(s);
          });
          ch.replaceWith(frag);
        } else if (ch.nodeType === 1 && ch.tagName !== "BR") walk(ch);
      });
    };
    walk(root);
  }
  $$(".caption h3").forEach(wrapWords);

  // ฉากพิเศษในเรื่องเล่า
  function onBeat(beat) {
    if (beat.classList.contains("r2")) Sound.sfx("chime");
    if (beat.classList.contains("r5")) countUp($(".avg-num", beat));
    if (beat.classList.contains("r6")) setTimeout(() => { if (beat.classList.contains("on")) { FX.burst(120); Sound.sfx("chime"); } }, 900);
  }

  function countUp(el) {
    const target = +el.dataset.count, t0 = performance.now(), len = 1600;
    const step = (now) => {
      const k = Math.min(1, (now - t0) / len), e = 1 - Math.pow(1 - k, 3);
      el.textContent = Math.round(target * e);
      if (k < 1) requestAnimationFrame(step);
    };
    el.textContent = "0";
    setTimeout(() => requestAnimationFrame(step), 400);
  }

  // มาตรวัด 3 ค่า และวงคะแนน 6 จุด สร้างจากข้อมูลจริงใน questions.js
  function buildReveal() {
    const P = S.points;
    const min = (k) => Math.min(...P.map((p) => p[k]));
    const max = (k) => Math.max(...P.map((p) => p[k]));
    const g = [
      { name: "pH", sub: "ความเป็นกรด-ด่าง", k: "ph", lo: 0, hi: 14, unit: "", note: ["กรด 0", "กลาง 7", "ด่าง 14"],
        grad: "#e5484d 0%, #f0932b 28%, #00b36b 46%, #00b36b 61%, #2bb3e6 68%, #7a3fe0 100%" },
      { name: "TDS", sub: "สารที่ละลายในน้ำ", k: "tds", lo: 0, hi: 1000, unit: " ppm", note: ["0", "เกณฑ์น้ำดื่ม ≤ 500", "1,000"],
        grad: "#2bb3e6 0%, #2bb3e6 3%, #00b36b 3%, #00b36b 30%, #6bd35a 30%, #6bd35a 50%, #f0932b 50%, #f0932b 95%, #e5484d 95%" },
      { name: "อุณหภูมิ", sub: "อุณหภูมิของน้ำ", k: "temp", lo: 0, hi: 50, unit: " °C", note: ["0", "ช่วงปกติ", "50"],
        grad: "#2bb3e6 0%, #2bb3e6 10%, #00b36b 10%, #00b36b 70%, #f0932b 70%, #f0932b 100%" }
    ];
    $("#gauges").innerHTML = g.map((x, i) => {
      const a = min(x.k), b = max(x.k);
      const from = ((a - x.lo) / (x.hi - x.lo)) * 100;
      const w = Math.max(3, ((b - a) / (x.hi - x.lo)) * 100);
      return `<div class="gauge" style="--i:${i}">
        <div class="gauge-top"><div class="gauge-name">${x.name}<small>${x.sub}</small></div>
        <div class="gauge-val">${a}–${b}<small>${x.unit}</small></div></div>
        <div class="gauge-track" style="--g:${x.grad}"><span class="gauge-range" style="--from:${from}%;--w:${w}%"></span></div>
        <p class="gauge-note"><span>${x.note[0]}</span><span>${x.note[1]}</span><span>${x.note[2]}</span></p></div>`;
    }).join("");

    $("#rings").innerHTML = P.map((p, i) => {
      const col = p.score >= 85 ? "#00a86b" : "#1d9bd1";
      return `<div class="ring" style="--i:${i}">
        <svg viewBox="0 0 60 60"><circle cx="30" cy="30" r="25" fill="none" stroke="#e3eef3" stroke-width="6"/>
        <circle class="arc" cx="30" cy="30" r="25" fill="none" stroke="${col}" stroke-width="6" stroke-linecap="round" pathLength="100" transform="rotate(-90 30 30)" style="--off:${100 - p.score}"/>
        <text x="30" y="39" text-anchor="middle">${p.score}</text></svg>
        <b>จุด ${p.n}</b><small>${p.place}</small></div>`;
    }).join("");
    const avg = Math.round(P.reduce((s, p) => s + p.score, 0) / P.length);
    $(".avg-num").dataset.count = avg;
  }

  /* =========================================================
     ฟอร์มข้อมูลผู้ตอบ
     ========================================================= */
  const form = $("#infoForm");
  const chips = $("#gradeChips");
  chips.innerHTML = S.grades.map((g) => `<button type="button" class="chip" role="radio" aria-checked="false" data-v="${g}">${g}</button>`).join("");
  chips.addEventListener("click", (e) => {
    const c = e.target.closest(".chip"); if (!c) return;
    $$(".chip", chips).forEach((x) => x.setAttribute("aria-checked", x === c ? "true" : "false"));
    state.grade = c.dataset.v;
    Sound.sfx("tap");
    validate();
  });
  const validate = () => {
    const ok = $("#fName").value.trim() && $("#fSurname").value.trim() && state.grade;
    $("#infoNext").disabled = !ok;
    return ok;
  };
  form.addEventListener("input", validate);
  form.addEventListener("submit", (e) => {
    e.preventDefault();
    if (!validate()) return;
    state.name = $("#fName").value.trim();
    state.surname = $("#fSurname").value.trim();
    state.room = $("#fRoom").value.trim();
    if (document.activeElement) document.activeElement.blur();
    Sound.sfx("pick");
    next();
  });

  /* =========================================================
     ตัวเลือกคำตอบ
     ========================================================= */
  const dropSvg = (filled) => `<svg viewBox="0 0 24 32" class="${filled ? "f" : ""}"><use href="#drop"/></svg>`;
  $$(".options").forEach((box) => {
    const key = box.dataset.q, q = S.questions[key];
    box.setAttribute("role", "group");
    box.setAttribute("aria-label", q.title);
    q.options.forEach((label, i) => {
      const b = document.createElement("button");
      b.type = "button"; b.className = "opt"; b.dataset.value = label;
      b.style.setProperty("--oi", i);
      if (key === "used") {
        const icon = i === 0
          ? '<svg viewBox="0 0 24 24" width="24" height="24"><path d="M5 12.5l4.5 4.5L19 7.5" fill="none" stroke="currentColor" stroke-width="2.8" stroke-linecap="round" stroke-linejoin="round"/></svg>'
          : '<svg viewBox="0 0 24 24" width="24" height="24"><path d="M7 7l10 10M17 7L7 17" fill="none" stroke="currentColor" stroke-width="2.8" stroke-linecap="round"/></svg>';
        b.innerHTML = `<span class="ico">${icon}</span><span class="label">${label}</span>`;
      } else {
        const level = q.options.length - i;
        b.innerHTML = `<span class="meter" aria-hidden="true">${[1, 2, 3, 4].map((n) => dropSvg(n <= level)).join("")}</span><span class="label">${label}</span>`;
      }
      b.addEventListener("click", (e) => choose(key, label, b, e));
      box.appendChild(b);
    });
  });

  let choosing = false;
  function choose(key, label, btn, e) {
    if (choosing) return;
    choosing = true;
    state.answers[key] = label;
    const box = btn.parentElement;
    $$(".opt", box).forEach((o) => { o.classList.toggle("picked", o === btn); o.classList.toggle("dim", o !== btn); });
    const r = btn.getBoundingClientRect();
    const ink = document.createElement("span");
    ink.className = "ink";
    ink.style.setProperty("--x", ((e.clientX || r.left + r.width / 2) - r.left) + "px");
    ink.style.setProperty("--y", ((e.clientY || r.top + r.height / 2) - r.top) + "px");
    btn.appendChild(ink);
    setTimeout(() => ink.remove(), 800);
    Sound.sfx("pick");
    setTimeout(() => { choosing = false; next(); }, 700);
  }

  function restorePick(scene) {
    const key = scene.dataset.q, val = state.answers[key];
    $$(".opt", scene).forEach((o) => {
      o.classList.toggle("picked", !!val && o.dataset.value === val);
      o.classList.remove("dim");
    });
  }

  /* =========================================================
     บันทึกคำตอบ
     ========================================================= */
  const QUEUE_KEY = "ws_queue";
  const LOCAL_KEY = "ws_local";
  const readList = (k) => { try { return JSON.parse(localStorage.getItem(k) || "[]"); } catch (e) { return []; } };
  const writeList = (k, v) => { try { localStorage.setItem(k, JSON.stringify(v)); } catch (e) {} };

  function buildRecord(kind) {
    const a = state.answers;
    const full = kind === "thanks";
    return {
      id: state.id,
      submittedAt: new Date().toISOString(),
      name: state.name, surname: state.surname, grade: state.grade, room: state.room,
      used: a.used || "",
      clean: full ? a.clean || "" : "",
      drink: full ? a.drink || "" : "",
      safer: full ? a.safer || "" : "",
      trust: full ? a.trust || "" : "",
      completed: full,
      durationSec: Math.round((Date.now() - state.startedAt) / 1000),
      device: /Mobi|Android|iPhone|iPad/i.test(navigator.userAgent) ? "มือถือ/แท็บเล็ต" : "คอมพิวเตอร์"
    };
  }

  async function postRecord(rec) {
    const res = await fetch(API, {
      method: "POST",
      headers: { "Content-Type": "text/plain;charset=utf-8" },
      body: JSON.stringify({ action: "submit", record: rec })
    });
    const j = await res.json();
    if (!j.ok) throw new Error(j.error || "save failed");
    return j;
  }

  async function flushQueue() {
    if (!API) return;
    const q = readList(QUEUE_KEY);
    if (!q.length) return;
    const left = [];
    for (const rec of q) {
      try { await postRecord(rec); } catch (e) { left.push(rec); }
    }
    writeList(QUEUE_KEY, left);
  }

  async function submit(kind) {
    const statusEl = kind === "thanks" ? $("#saveStatus") : $("#saveStatus2");
    const nameEl = kind === "thanks" ? $("#tyName") : $(".tyName2");
    nameEl.textContent = state.name ? " " + state.name : "";
    if (kind === "thanks") {
      $("#recap").innerHTML = ["clean", "drink", "safer", "trust"].map((k) =>
        `<li><span>${S.questions[k].short}</span><b>${state.answers[k] || "-"}</b></li>`).join("");
    }
    const setStatus = (cls, text) => {
      statusEl.className = "save-status " + cls;
      statusEl.innerHTML = '<span class="spinner"></span>' + text;
    };
    if (state.submitted) { setStatus("ok", "บันทึกคำตอบแล้ว"); return; }
    state.submitted = true;
    const rec = buildRecord(kind);
    setStatus("", "กำลังบันทึกคำตอบ…");

    if (!API) {
      // โหมดทดลอง: เก็บไว้ในเครื่องนี้
      const list = readList(LOCAL_KEY); list.push(rec); writeList(LOCAL_KEY, list);
      await sleep(700);
      setStatus("ok", "บันทึกคำตอบแล้ว");
      return;
    }
    try {
      await postRecord(rec);
      setStatus("ok", "บันทึกคำตอบแล้ว");
    } catch (e) {
      const q = readList(QUEUE_KEY); q.push(rec); writeList(QUEUE_KEY, q);
      setStatus("queued", "เก็บคำตอบไว้ในเครื่องแล้ว จะส่งให้อัตโนมัติเมื่อมีอินเทอร์เน็ต");
    }
  }

  /* =========================================================
     ปุ่มต่างๆ
     ========================================================= */
  $("#startBtn").addEventListener("click", () => {
    Sound.unlock();
    Sound.sfx("drop");
    prefetchVoices();
    next();
  });
  backBtn.addEventListener("click", back);
  const soundBtn = $("#soundBtn");
  const paintSound = () => {
    soundBtn.setAttribute("aria-pressed", String(Sound.on));
    soundBtn.setAttribute("aria-label", Sound.on ? "ปิดเสียง" : "เปิดเสียง");
  };
  paintSound();
  soundBtn.addEventListener("click", () => {
    Sound.unlock();
    const on = Sound.toggle();
    paintSound();
    if (on) {
      const el = scenes[current];
      if (el.classList.contains("story")) Story.show(Story.i);
      else if (el.dataset.voice) Sound.narrate(el.dataset.voice);
    }
  });

  $$("[data-restart]").forEach((b) => b.addEventListener("click", () => {
    Sound.sfx("tap");
    resetState();
    form.reset();
    $$(".chip", chips).forEach((x) => x.setAttribute("aria-checked", "false"));
    validate();
    $$(".opt").forEach((o) => o.classList.remove("picked", "dim"));
    history.length = 0;
    history.push("cover");
    go("info", { noHistory: true });
  }));

  document.addEventListener("keydown", (e) => {
    const el = scenes[current];
    if (!el.classList.contains("story")) return;
    if (e.key === "ArrowRight" || e.key === " ") { e.preventDefault(); Story.forward(); }
    if (e.key === "ArrowLeft") { e.preventDefault(); Story.backward(); }
  });

  document.addEventListener("visibilitychange", () => {
    if (document.hidden) {
      Sound.stopNarration();
      if (Sound.ctx) Sound.ctx.suspend();
      if (scenes[current].classList.contains("story")) { Story.token++; clearTimeout(Story.timer); }
    } else {
      if (Sound.ctx) Sound.ctx.resume();
      if (scenes[current].classList.contains("story")) Story.show(Story.i);
    }
  });

  function prefetchVoices() {
    Object.keys(DUR).forEach((k) => { fetch("assets/voice/" + k + ".mp3").catch(() => {}); });
  }

  window.addEventListener("online", flushQueue);
  if (window.speechSynthesis) window.speechSynthesis.getVoices();

  /* ---------------- เริ่ม ---------------- */
  buildReveal();
  FX.init();
  setMood("calm");
  updateChrome("cover");
  flushQueue();
})();
