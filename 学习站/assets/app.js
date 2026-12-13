/* ============================================================
   循迹小车 · 代码拆解学习站  公共脚本
   - 自动生成侧边栏 / 目录 / 上一页下一页
   - C 代码高亮（离线，正则+扫描器）
   - 进度记录（localStorage）
   - 通用绘图与滑块工具，供各页内联脚本使用
   ============================================================ */
(function () {
  "use strict";

  /* ---------------- 页面清单（顺序 = 推荐学习顺序） ---------------- */
  var PAGES = [
    { g: "开始", id: "index", title: "总览 · 学习地图", num: "00" },
    { g: "第一步：看懂全局", id: "arch", title: "架构与分层", num: "01" },
    { g: "第一步：看懂全局", id: "boot", title: "上电流程与主循环", num: "02" },
    { g: "第一步：看懂全局", id: "hardware", title: "硬件接线与电源", num: "03" },
    { g: "第一步：看懂全局", id: "chip", title: "芯片手册导读", num: "04" },
    { g: "第二步：模块逐个攻破", id: "m-motor", title: "1 · 电机驱动与 PWM", num: "" },
    { g: "第二步：模块逐个攻破", id: "m-encoder", title: "2 · 编码器测速", num: "" },
    { g: "第二步：模块逐个攻破", id: "m-gray", title: "3 · 灰度循迹探头", num: "" },
    { g: "第二步：模块逐个攻破", id: "m-i2c-oled", title: "4 · 软件 I2C 与 OLED", num: "" },
    { g: "第二步：模块逐个攻破", id: "m-imu", title: "5 · MPU6050 陀螺仪", num: "" },
    { g: "第二步：模块逐个攻破", id: "m-uart-params", title: "6 · 蓝牙命令与参数", num: "" },
    { g: "第二步：模块逐个攻破", id: "m-pid", title: "7 · PID 控制器", num: "" },
    { g: "第二步：模块逐个攻破", id: "m-track", title: "8 · 赛道几何与位姿", num: "" },
    { g: "第二步：模块逐个攻破", id: "m-control", title: "9 · 控制主循环", num: "" },
    { g: "第二步：模块逐个攻破", id: "m-ui", title: "10 · 界面 / LED / 按键", num: "" },
    { g: "第三步：从会看到会写", id: "theory", title: "控制与几何速查", num: "15" },
    { g: "第三步：从会看到会写", id: "handwrite", title: "怎么手写出这么多代码", num: "16" },
    { g: "第三步：从会看到会写", id: "debug", title: "调参与故障诊断", num: "17" },
    { g: "第三步：从会看到会写", id: "glossary", title: "术语表与手册索引", num: "18" }
  ];

  var LSKEY = "dsh-car-learn-progress-v1";
  function loadProg() { try { return JSON.parse(localStorage.getItem(LSKEY) || "{}"); } catch (e) { return {}; } }
  function saveProg(p) { try { localStorage.setItem(LSKEY, JSON.stringify(p)); } catch (e) {} }
  function isDone(id) { return !!loadProg()[id]; }
  function setDone(id, v) { var p = loadProg(); if (v) p[id] = 1; else delete p[id]; saveProg(p); }

  var $ = function (s, r) { return (r || document).querySelector(s); };
  var $$ = function (s, r) { return Array.prototype.slice.call((r || document).querySelectorAll(s)); };

  /* ---------------- 全站搜索 ---------------- */
  var TITLE_OF = {};
  PAGES.forEach(function (it) { TITLE_OF[it.id] = it.title; });

  function loadIndex(cb) {
    if (window.SEARCH_INDEX) { cb(); return; }
    if (document.getElementById("qidx")) return;
    var s = document.createElement("script");
    s.id = "qidx";
    s.src = "assets/search-index.js";
    s.onload = cb;
    s.onerror = function () { cb(); };
    document.body.appendChild(s);
  }

  function mark(s, toks) {
    var out = esc(s);
    toks.forEach(function (k) {
      if (!k) return;
      var ek = esc(k).replace(/[.*+?^${}()|[\]\\]/g, "\\$&");
      out = out.replace(new RegExp(ek, "gi"), function (m) { return "<mark>" + m + "</mark>"; });
    });
    return out;
  }

  function runSearch(q) {
    var box = document.getElementById("qres");
    if (!box) return;
    q = (q || "").replace(/^\s+|\s+$/g, "").toLowerCase();
    if (q.length < 1) { box.className = "qres"; box.innerHTML = ""; return; }
    var toks = q.split(/\s+/).filter(Boolean);
    var idx = window.SEARCH_INDEX || [];
    var hits = [];
    for (var i = 0; i < idx.length; i++) {
      var e = idx[i], t = (e.t || "").toLowerCase(), x = (e.x || "").toLowerCase(), s = 0, ok = true;
      for (var k = 0; k < toks.length; k++) {
        var hitT = t.indexOf(toks[k]) >= 0, hitX = x.indexOf(toks[k]) >= 0;
        if (!hitT && !hitX) { ok = false; break; }
        s += hitT ? 8 : 2;
      }
      if (!ok) continue;
      if (t.indexOf(q) === 0) s += 6;
      hits.push({ e: e, s: s });
    }
    hits.sort(function (a, b) { return b.s - a.s; });
    hits = hits.slice(0, 14);
    if (!hits.length) {
      box.className = "qres on";
      box.innerHTML = '<div class="qempty">没搜到「' + esc(q) + '」。试试：CPR / 死区 / 出弧 / Flash / PID</div>';
      return;
    }
    box.className = "qres on";
    box.innerHTML = hits.map(function (h) {
      var e = h.e, page = TITLE_OF[e.p] || e.p;
      var snippet = (e.x || "").slice(0, 46);
      return '<a href="' + e.p + '.html' + (e.a ? "#" + e.a : "") + '">' +
        '<b>' + mark(e.t || page, toks) + '</b>' +
        '<span>' + esc(page) + (snippet ? ' · ' + mark(snippet, toks) + '…' : '') + '</span></a>';
    }).join("");
  }

  function bindSearch() {
    var q = document.getElementById("q");
    if (!q) return;
    q.addEventListener("input", function () { runSearch(q.value); });
    q.addEventListener("focus", function () { loadIndex(function () { if (q.value) runSearch(q.value); }); });
    q.addEventListener("keydown", function (ev) {
      var box = document.getElementById("qres");
      var links = box ? $$("a", box) : [];
      if (ev.key === "Escape") { q.value = ""; runSearch(""); q.blur(); return; }
      if (ev.key === "ArrowDown" && links.length) { links[0].focus(); ev.preventDefault(); return; }
      if (ev.key === "Enter" && links.length) { links[0].click(); ev.preventDefault(); }
    });
    document.addEventListener("keydown", function (ev) {
      if (ev.key === "/" && document.activeElement !== q) {
        var tag = (document.activeElement.tagName || "").toLowerCase();
        if (tag === "input" || tag === "textarea") return;
        ev.preventDefault(); q.focus(); q.select();
      }
    });
    document.addEventListener("click", function (ev) {
      var box = document.getElementById("qres");
      if (!box) return;
      if (ev.target === q || box.contains(ev.target) || (q.parentNode && q.parentNode.contains(ev.target))) return;
      box.className = "qres"; box.innerHTML = "";
    });
  }

  /* ---------------- 侧边栏 ---------------- */
  function buildSidebar() {
    var host = document.getElementById("sidebar");
    if (!host) return;
    var cur = document.body.getAttribute("data-page") || "index";
    var p = loadProg();
    var html = '<div class="brand"><div class="logo">嘻</div><div><b>循迹小车 · 拆解</b>' +
      '<span>CH32V203 · RISC-V · 嘻嘻哈队</span></div></div>' +
      '<div class="qwrap"><input id="q" type="search" placeholder="搜索全站（按 / 聚焦）" autocomplete="off" spellcheck="false">' +
      '<div id="qres" class="qres"></div></div>';
    var lastG = null;
    PAGES.forEach(function (it) {
      if (it.g !== lastG) { html += '<div class="navgroup">' + it.g + "</div>"; lastG = it.g; }
      var cls = "navlink" + (it.id === cur ? " active" : "") + (p[it.id] ? " done" : "");
      html += '<a class="' + cls + '" href="' + it.id + '.html">' +
        '<span class="num">' + it.num + '</span><span class="dot"></span>' +
        "<span>" + it.title + "</span></a>";
    });
    host.innerHTML = html;
  }

  /* ---------------- 右侧目录 ---------------- */
  function buildTOC() {
    var toc = document.getElementById("toc");
    var main = document.getElementById("main");
    if (!toc || !main) return;
    var heads = $$("h2, h3", main).filter(function (h) {
      return !h.closest(".code") && !h.closest("details") && !h.closest(".tile") &&
             !h.closest(".shot") && !h.classList.contains("notoc");
    });
    if (heads.length < 2) { toc.style.display = "none"; return; }
    var h = '<div class="t">本页目录</div>';
    heads.forEach(function (el, i) {
      if (!el.id) el.id = "s" + i;
      h += '<a href="#' + el.id + '" class="' + (el.tagName === "H3" ? "h3" : "") + '">' +
        el.textContent.replace(/^\s+|\s+$/g, "") + "</a>";
    });
    toc.innerHTML = h;
    var links = $$("a", toc);
    var io = new IntersectionObserver(function (es) {
      es.forEach(function (e) {
        if (!e.isIntersecting) return;
        links.forEach(function (a) { a.classList.toggle("on", a.getAttribute("href") === "#" + e.target.id); });
      });
    }, { rootMargin: "-70px 0px -70% 0px" });
    heads.forEach(function (el) { io.observe(el); });
  }

  /* ---------------- 代码块渲染 + C 高亮 ---------------- */
  var KEYWORDS = ("if else while for switch case default break continue return do goto sizeof " +
    "static const volatile extern typedef struct enum union inline register restrict").split(" ");
  var TYPES = ("void char int float double long short unsigned signed bool size_t " +
    "uint8_t uint16_t uint32_t uint64_t int8_t int16_t int32_t int64_t " +
    "GPIO_TypeDef TIM_TypeDef TIM_TimeBaseInitTypeDef TIM_OCInitTypeDef TIM_ICInitTypeDef " +
    "GPIO_InitTypeDef ADC_InitTypeDef USART_InitTypeDef NVIC_InitTypeDef RCC_ClocksTypeDef FLASH_Status").split(" ");
  var KW = {}, TY = {};
  KEYWORDS.forEach(function (k) { KW[k] = 1; });
  TYPES.forEach(function (k) { TY[k] = 1; });

  function esc(s) {
    return s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;");
  }
  function sp(cls, txt) { return cls ? '<span class="' + cls + '">' + esc(txt) + "</span>" : esc(txt); }

  function highlightC(src) {
    var out = "", i = 0, n = src.length;
    var idStart = /[A-Za-z_]/, idc = /[A-Za-z0-9_]/;
    while (i < n) {
      var c = src[i];
      if (c === "/" && src[i + 1] === "/") {
        var j = src.indexOf("\n", i); if (j < 0) j = n;
        out += sp("tk-c", src.slice(i, j)); i = j; continue;
      }
      if (c === "/" && src[i + 1] === "*") {
        var k = src.indexOf("*/", i + 2); k = (k < 0 ? n : k + 2);
        out += sp("tk-c", src.slice(i, k)); i = k; continue;
      }
      if (c === '"' || c === "'") {
        var m = i + 1;
        while (m < n) {
          if (src[m] === "\\") { m += 2; continue; }
          if (src[m] === c) { m++; break; }
          m++;
        }
        out += sp("tk-s", src.slice(i, m)); i = m; continue;
      }
      if (c === "#" && (i === 0 || src[i - 1] === "\n")) {
        var e = src.indexOf("\n", i); if (e < 0) e = n;
        out += sp("tk-p", src.slice(i, e)); i = e; continue;
      }
      if (c >= "0" && c <= "9") {
        var q = i;
        while (q < n && /[0-9A-Fa-fxX.ULul]/.test(src[q])) q++;
        out += sp("tk-n", src.slice(i, q)); i = q; continue;
      }
      if (idStart.test(c)) {
        var r = i;
        while (r < n && idc.test(src[r])) r++;
        var w = src.slice(i, r), cls = "";
        if (KW[w]) cls = "tk-k";
        else if (TY[w]) cls = "tk-t";
        else {
          var t = r; while (t < n && src[t] === " ") t++;
          if (src[t] === "(") cls = "tk-f";
          else if (/^[A-Z][A-Z0-9_]+$/.test(w)) cls = "tk-m";
        }
        out += sp(cls, w); i = r; continue;
      }
      out += esc(c); i++;
    }
    return out;
  }

  function renderCodes() {
    $$("[data-src]").forEach(function (box) {
      var id = box.getAttribute("data-src");
      var srcEl = document.getElementById(id);
      if (!srcEl) { box.innerHTML = '<pre><code>【缺少代码源 ' + id + "】</code></pre>"; return; }
      var raw = srcEl.textContent.replace(/^\n+/, "").replace(/\s+$/, "");
      var title = box.getAttribute("data-title") || "";
      var lang = (box.getAttribute("data-lang") || "c").toLowerCase();
      var head = "";
      if (title) {
        var parts = title.split("·");
        head = '<div class="ct"><span class="f">' + esc(parts[0].trim()) + "</span>" +
          (parts[1] ? '<span>·</span><span class="muted">' + esc(parts.slice(1).join("·").trim()) + "</span>" : "") +
          '<span class="l">' + (lang === "c" ? "C" : lang.toUpperCase()) + "</span></div>";
      }
      var body = lang === "c" ? highlightC(raw) : esc(raw);
      var wrap = document.createElement("div");
      wrap.className = "code";
      wrap.innerHTML = head + '<pre><code class="lang-' + lang + '">' + body + "</code></pre>";
      var btn = document.createElement("button");
      btn.className = "btn copybtn";
      btn.textContent = "复制";
      btn.onclick = function () {
        if (navigator.clipboard) navigator.clipboard.writeText(raw);
        btn.textContent = "已复制"; setTimeout(function () { btn.textContent = "复制"; }, 1200);
      };
      var ct = wrap.querySelector(".ct");
      if (ct) { ct.appendChild(btn); }
      else {
        wrap.style.position = "relative";
        btn.style.cssText = "position:absolute;right:8px;top:6px;font-size:11px;padding:1px 8px;opacity:.45";
        wrap.appendChild(btn);
      }
      box.innerHTML = "";
      box.appendChild(wrap);
    });
  }

  /* ---------------- 上一页 / 下一页 + 标记完成 ---------------- */
  function buildPager() {
    var cur = document.body.getAttribute("data-page") || "index";
    var idx = PAGES.findIndex(function (p) { return p.id === cur; });
    var main = document.getElementById("main");
    if (idx < 0 || !main) return;

    var line = document.createElement("div");
    line.className = "btnrow";
    line.style.marginTop = "36px";
    var b = document.createElement("button");
    b.className = "btn";
    function paint() {
      var d = isDone(cur);
      b.textContent = d ? "✓ 已标记完成（点击取消）" : "标记本节完成";
      b.style.borderColor = d ? "var(--ok)" : "";
      b.style.color = d ? "var(--ok)" : "";
    }
    b.onclick = function () { setDone(cur, !isDone(cur)); paint(); buildSidebar(); };
    paint();
    line.appendChild(b);
    main.appendChild(line);

    var nav = document.createElement("div");
    nav.className = "pager";
    var prev = PAGES[idx - 1], next = PAGES[idx + 1];
    if (prev) nav.innerHTML += '<a href="' + prev.id + '.html"><div class="d">← 上一节</div><div class="n2">' +
      prev.title + "</div></a>";
    if (next) nav.innerHTML += '<a class="next" href="' + next.id + '.html"><div class="d">下一节 →</div><div class="n2">' +
      next.title + "</div></a>";
    main.appendChild(nav);
  }

  /* ---------------- 首页卡片完成状态 ---------------- */
  function paintTiles() {
    $$("a.tile[data-page]").forEach(function (a) {
      a.classList.toggle("done", isDone(a.getAttribute("data-page")));
    });
  }

  /* ---------------- 移动端 ---------------- */
  function mobile() {
    var btn = document.getElementById("mobileBtn");
    var sb = document.getElementById("sidebar");
    if (!btn || !sb) return;
    btn.onclick = function () { sb.classList.toggle("open"); };
    sb.addEventListener("click", function (e) {
      if (e.target.tagName === "A") sb.classList.remove("open");
    });
  }

  /* ============================================================
     绘图工具：Plot(canvasOrId, spec)
     spec = {xmin,xmax,ymin,ymax,xlabel,ylabel,series:[{pts:[[x,y]..],color,width,dash,fill}],
             hlines:[{y,color,dash,label}], vlines:[{x,color,dash}], pad:[l,t,r,b]}
     ============================================================ */
  function Plot(target, spec) {
    var cv = typeof target === "string" ? document.getElementById(target) : target;
    if (!cv) return { draw: function () {} };
    var ctx = cv.getContext("2d");
    function draw(s2) {
      var s = s2 || spec;
      var dpr = window.devicePixelRatio || 1;
      var W = cv.clientWidth || cv.width, H = cv.getAttribute("data-h") ? +cv.getAttribute("data-h") : 240;
      cv.width = W * dpr; cv.height = H * dpr;
      cv.style.height = H + "px";
      ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
      ctx.clearRect(0, 0, W, H);
      var pad = s.pad || [46, 16, 34, 20];
      var x0 = pad[0], y0 = pad[1], x1 = W - pad[2], y1 = H - pad[3];
      var xs = s.series.filter(function (a) { return a.pts && a.pts.length; });
      var xmin = s.xmin, xmax = s.xmax, ymin = s.ymin, ymax = s.ymax;
      if (xmin == null || xmax == null) {
        var ax = [], ay = [];
        xs.forEach(function (a) { a.pts.forEach(function (p) { ax.push(p[0]); ay.push(p[1]); }); });
        if (!ax.length) ax = [0, 1];
        xmin = xmin == null ? Math.min.apply(null, ax) : xmin;
        xmax = xmax == null ? Math.max.apply(null, ax) : xmax;
        ymin = ymin == null ? Math.min.apply(null, ay) : ymin;
        ymax = ymax == null ? Math.max.apply(null, ay) : ymax;
      }
      if (xmax - xmin < 1e-9) xmax = xmin + 1;
      if (ymax - ymin < 1e-9) ymax = ymin + 1;
      var px = function (v) { return x0 + (v - xmin) / (xmax - xmin) * (x1 - x0); };
      var py = function (v) { return y1 - (v - ymin) / (ymax - ymin) * (y1 - y0); };

      // 网格
      ctx.strokeStyle = "#1b2534"; ctx.lineWidth = 1;
      ctx.font = "10px Consolas,monospace"; ctx.fillStyle = "#5d7189";
      for (var g = 0; g <= 4; g++) {
        var yy = y0 + (y1 - y0) * g / 4;
        ctx.beginPath(); ctx.moveTo(x0, yy); ctx.lineTo(x1, yy); ctx.stroke();
        var val = ymax - (ymax - ymin) * g / 4;
        ctx.textAlign = "right"; ctx.textBaseline = "middle";
        ctx.fillText(fmt(val), x0 - 6, yy);
      }
      for (var g2 = 0; g2 <= 4; g2++) {
        var xx = x0 + (x1 - x0) * g2 / 4;
        ctx.beginPath(); ctx.moveTo(xx, y0); ctx.lineTo(xx, y1); ctx.stroke();
        ctx.textAlign = "center"; ctx.textBaseline = "top";
        ctx.fillText(fmt(xmin + (xmax - xmin) * g2 / 4), xx, y1 + 6);
      }
      // 参考线
      (s.hlines || []).forEach(function (h) {
        ctx.save(); ctx.strokeStyle = h.color || "#334155"; ctx.setLineDash(h.dash || [4, 4]);
        ctx.beginPath(); ctx.moveTo(x0, py(h.y)); ctx.lineTo(x1, py(h.y)); ctx.stroke(); ctx.restore();
        if (h.label) { ctx.fillStyle = h.color || "#64748b"; ctx.textAlign = "left"; ctx.textBaseline = "bottom"; ctx.fillText(h.label, x0 + 4, py(h.y) - 2); }
      });
      (s.vlines || []).forEach(function (v) {
        ctx.save(); ctx.strokeStyle = v.color || "#334155"; ctx.setLineDash(v.dash || [4, 4]);
        ctx.beginPath(); ctx.moveTo(px(v.x), y0); ctx.lineTo(px(v.x), y1); ctx.stroke(); ctx.restore();
      });

      // 曲线
      xs.forEach(function (a) {
        if (a.fill) {
          ctx.beginPath();
          ctx.moveTo(px(a.pts[0][0]), py(0));
          a.pts.forEach(function (p) { ctx.lineTo(px(p[0]), py(p[1])); });
          ctx.lineTo(px(a.pts[a.pts.length - 1][0]), py(0));
          ctx.closePath();
          var grd = ctx.createLinearGradient(0, y0, 0, y1);
          grd.addColorStop(0, a.fill); grd.addColorStop(1, "rgba(0,0,0,0)");
          ctx.fillStyle = grd; ctx.fill();
        }
        ctx.beginPath();
        ctx.strokeStyle = a.color || "#38bdf8";
        ctx.lineWidth = a.width || 2;
        ctx.lineJoin = "round"; ctx.lineCap = "round";
        if (a.dash) ctx.setLineDash(a.dash);
        a.pts.forEach(function (p, i) {
          var X = px(p[0]), Y = py(p[1]);
          if (i === 0) ctx.moveTo(X, Y); else ctx.lineTo(X, Y);
        });
        ctx.stroke(); ctx.setLineDash([]);
      });
      // 轴标题
      ctx.fillStyle = "#6c7f9a"; ctx.font = "10.5px Consolas,monospace";
      if (s.xlabel) { ctx.textAlign = "right"; ctx.textBaseline = "bottom"; ctx.fillText(s.xlabel, x1, H - 2); }
      if (s.ylabel) { ctx.save(); ctx.translate(10, y0 + 2); ctx.textAlign = "left"; ctx.textBaseline = "top"; ctx.fillText(s.ylabel, 0, 0); ctx.restore(); }
    }
    draw(spec);
    var ro = window.ResizeObserver ? new ResizeObserver(function () { draw(); }) : null;
    if (ro) ro.observe(cv); else window.addEventListener("resize", function () { draw(); });
    return { draw: draw };
  }

  function fmt(v, d) {
    if (d == null) d = (Math.abs(v) >= 100 ? 0 : (Math.abs(v) >= 10 ? 1 : (Math.abs(v) >= 1 ? 1 : 2)));
    if (Math.abs(v) >= 1000) return Math.round(v).toString();
    return (+v).toFixed(d).replace(/\.0+$/, "");
  }

  /* ---------------- 滑块绑定：给 input 自动更新 .val ---------------- */
  function bindRanges(root) {
    $$("input[type=range]", root || document).forEach(function (r) {
      var out = document.querySelector('[data-for="' + r.id + '"]');
      function upd() {
        if (out) out.textContent = (+r.value).toFixed(r.getAttribute("data-dec") ? +r.getAttribute("data-dec") : 0) + (r.getAttribute("data-unit") || "");
        if (r._on) r._on(+r.value);
      }
      r.addEventListener("input", upd); r._upd = upd; upd();
    });
  }
  function on(id, fn) { var r = document.getElementById(id); if (r) { r._on = fn; if (r._upd) r._upd(); } }

  /* ---------------- 启动 ---------------- */
  function boot() {
    buildSidebar(); renderCodes(); buildTOC(); buildPager(); paintTiles(); mobile(); bindRanges(); bindSearch();
    var y = document.getElementById("learnYear");
    if (y) y.textContent = new Date().getFullYear();
  }
  if (document.readyState === "loading") document.addEventListener("DOMContentLoaded", boot);
  else boot();

  window.Site = {
    PAGES: PAGES, $: $, $$: $$, Plot: Plot, fmt: fmt, on: on, bindRanges: bindRanges,
    isDone: isDone, setDone: setDone, highlightC: highlightC, esc: esc
  };
})();