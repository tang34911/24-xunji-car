/* 学习站冒烟测试: 在 Node 里用假 DOM 跑一遍每个页面的内联脚本
 * 目的: 在没有浏览器的情况下抓运行时错误(取不到元素、canvas 上下文、事件回调)
 * 用法: node _smoke.js
 */
const fs = require("fs");
const path = require("path");
const vm = require("vm");

const ROOT = __dirname;

function el(tag, id) {
  const e = {
    tagName: (tag || "div").toUpperCase(),
    id: id || "",
    style: {},
    dataset: {},
    children: [],
    innerHTML: "",
    textContent: "",
    value: "",
    checked: false,
    clientWidth: 900,
    clientHeight: 300,
    width: 900,
    height: 300,
    offsetWidth: 900,
    offsetHeight: 300,
    scrollTop: 0,
    classList: {
      _s: new Set(),
      add(c) { this._s.add(c); },
      remove(c) { this._s.delete(c); },
      toggle(c, v) { if (v === undefined) v = !this._s.has(c); v ? this._s.add(c) : this._s.delete(c); },
      contains(c) { return this._s.has(c); }
    },
    appendChild(c) { this.children.push(c); return c; },
    removeChild(c) { return c; },
    insertBefore(c) { this.children.push(c); return c; },
    setAttribute(k, v) { if (k === "data-h") this["data-h"] = v; this[k] = v; },
    getAttribute(k) { return this[k] === undefined ? null : String(this[k]); },
    removeAttribute() {},
    addEventListener(t, f) { (this._ev = this._ev || {})[t] = f; },
    removeEventListener() {},
    focus() {}, blur() {}, click() { if (this.onclick) this.onclick({ target: this }); },
    getBoundingClientRect() { return { left: 0, top: 0, width: 900, height: 300, right: 900, bottom: 300 }; },
    querySelector() { return el("div"); },
    querySelectorAll() { return []; },
    getContext() { return ctx(); },
    getElementsByTagName() { return []; }
  };
  return e;
}

function ctx() {
  const target = {
    canvas: { width: 900, height: 300 },
    measureText() { return { width: 12 }; },
    createLinearGradient() { return { addColorStop() {} }; },
    createRadialGradient() { return { addColorStop() {} }; },
    createPattern() { return null; },
    getImageData() { return { data: new Uint8ClampedArray(4) }; },
    putImageData() {}, drawImage() {}, setLineDash() {},
    save() {}, restore() {}
  };
  return new Proxy(target, {
    get(t, k) {
      if (k in t) return t[k];
      return function () {};
    },
    set(t, k, v) { t[k] = v; return true; }
  });
}

function run(page, file) {
  const src = fs.readFileSync(file, "utf8");
  const scripts = [];
  const re = /<script([^>]*)>([\s\S]*?)<\/script>/g;
  let m;
  while ((m = re.exec(src))) {
    const attrs = m[1];
    if (/type\s*=\s*["']text\/plain["']/.test(attrs)) continue;
    if (/src\s*=/.test(attrs)) continue;
    if (m[2].trim()) scripts.push(m[2]);
  }
  if (!scripts.length) return [];

  const ids = new Map();
  const handlers = {};
  const doc = {
    body: el("body"),
    documentElement: el("html"),
    getElementById(id) {
      if (!ids.has(id)) ids.set(id, el("div", id));
      return ids.get(id);
    },
    querySelector() { return el("div"); },
    querySelectorAll() { return []; },
    createElement(t) { return el(t); },
    createTextNode() { return el("span"); },
    addEventListener(t, f) { (handlers[t] = handlers[t] || []).push(f); },
    removeEventListener() {},
    readyState: "complete",
    hidden: false
  };
  doc.body.getAttribute = k => (k === "data-page" ? page : null);
  doc.body.setAttribute = () => {};

  const store = {};
  const sandbox = {
    document: doc,
    localStorage: {
      getItem: k => (k in store ? store[k] : null),
      setItem: (k, v) => { store[k] = String(v); },
      removeItem: k => { delete store[k]; }
    },
    console: { log() {}, warn() {}, error() {} },
    setTimeout: (f) => 0, clearTimeout() {}, setInterval: () => 0, clearInterval() {},
    requestAnimationFrame: () => 0, cancelAnimationFrame() {},
    devicePixelRatio: 1,
    innerWidth: 1400, innerHeight: 900,
    addEventListener() {}, removeEventListener() {},
    ResizeObserver: class { observe() {} disconnect() {} },
    IntersectionObserver: class { constructor(cb) { this.cb = cb; } observe() {} disconnect() {} unobserve() {} },
    matchMedia: () => ({ matches: false, addEventListener() {} }),
    navigator: { clipboard: { writeText: async () => {} }, userAgent: "node" },
    location: { href: "file:///x/" + page + ".html" },
    getComputedStyle: () => ({ getPropertyValue: () => "" }),
    alert() {}, prompt() { return null; }
  };
  sandbox.window = sandbox;
  sandbox.globalThis = sandbox;

  const errs = [];
  const c = vm.createContext(sandbox);

  /* 先加载站点公共脚本, 让 Site 全局可用 */
  const appjs = fs.readFileSync(path.join(ROOT, "assets", "app.js"), "utf8");
  try {
    vm.runInContext(appjs, c, { filename: "app.js", timeout: 5000 });
  } catch (e) {
    errs.push("app.js: " + e.message);
  }

  scripts.forEach((code, i) => {
    try {
      vm.runInContext(code, c, { filename: page + ".inline" + i + ".js", timeout: 5000 });
    } catch (e) {
      errs.push("内联脚本 #" + (i + 1) + ": " + e.message);
    }
  });

  (handlers["DOMContentLoaded"] || []).forEach(f => {
    try { f({}); } catch (e) { errs.push("DOMContentLoaded: " + e.message); }
  });

  /* 触发所有按钮与滑块的回调 */
  ids.forEach((node, id) => {
    ["onclick", "oninput", "onchange"].forEach(k => {
      if (typeof node[k] === "function") {
        try { node[k]({ target: node, preventDefault() {} }); }
        catch (e) { errs.push(id + "." + k + ": " + e.message); }
      }
    });
  });
  return errs;
}

let total = 0;
const files = fs.readdirSync(ROOT).filter(f => f.endsWith(".html")).sort();
for (const f of files) {
  const page = f.replace(/\.html$/, "");
  const errs = run(page, path.join(ROOT, f));
  total += errs.length;
  console.log((errs.length ? "[FAIL] " : "[ OK ] ") + f + (errs.length ? "  " + errs.length + " 处" : ""));
  errs.slice(0, 6).forEach(e => console.log("        - " + e));
}
console.log("\n页面 " + files.length + " 个, 运行时错误 " + total + " 处");
process.exit(total ? 1 : 0);