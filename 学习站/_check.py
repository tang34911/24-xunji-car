# -*- coding: utf-8 -*-
"""学习站自检: 标签闭合 / 内联 JS 语法 / 链接 / data-src 引用
用法: python _check.py
"""
import os, re, sys, json, subprocess, tempfile
from html.parser import HTMLParser

ROOT = os.path.dirname(os.path.abspath(__file__))
NODE = os.environ.get("NODE_EXE", "node")

VOID = {"area","base","br","col","embed","hr","img","input","link","meta",
        "param","source","track","wbr"}

class Bal(HTMLParser):
    def __init__(self):
        super().__init__(convert_charrefs=True)
        self.stack = []
        self.errs = []
        self.ids = set()
        self.hrefs = []
        self.datasrc = []
        self.scripts = []
        self._in_script = False
        self._buf = []
        self._stype = None
    def handle_starttag(self, tag, attrs):
        d = dict(attrs)
        if "id" in d: self.ids.add(d["id"])
        if tag == "a" and d.get("href"): self.hrefs.append(d["href"])
        if d.get("data-src"): self.datasrc.append(d["data-src"])
        if tag == "script":
            self._in_script = True
            self._buf = []
            self._stype = d.get("type", "")
        if tag not in VOID:
            self.stack.append((tag, self.getpos()))
    def handle_endtag(self, tag):
        if tag == "script":
            if self._in_script and (self._stype or "").lower() in ("", "text/javascript", "module"):
                self.scripts.append("".join(self._buf))
            self._in_script = False
            self._buf = []
        if tag in VOID: return
        if not self.stack:
            self.errs.append(f"多余闭合 </{tag}> @{self.getpos()}")
            return
        t, pos = self.stack.pop()
        if t != tag:
            self.errs.append(f"标签不匹配: <{t}> @{pos} 被 </{tag}> @{self.getpos()} 关闭")
    def handle_data(self, data):
        if self._in_script: self._buf.append(data)

def stats(src, p):
    import re as _re
    return {
        "h2": len(_re.findall(r"<h2", src)),
        "h3": len(_re.findall(r"<h3", src)),
        "canvas": len(_re.findall(r"<canvas", src)),
        "code": len(_re.findall(r'class="code"', src)),
        "table": len(_re.findall(r"<table", src)),
    }

SRC_DIRS = [os.path.join(ROOT, "..", "24循迹小车", "User"),
            os.path.join(ROOT, "..", "24循迹小车", "User", "Hardware"),
            os.path.join(ROOT, "..", "24循迹小车", "Peripheral", "src"),
            os.path.join(ROOT, "..", "24循迹小车", "Peripheral", "inc")]

def find_src(name):
    for d in SRC_DIRS:
        f = os.path.join(d, name)
        if os.path.exists(f):
            return f
    return None

def norm(s):
    return re.sub(r"\s+", "", s)

def check_code(src):
    """校验代码片段是否是源码原文"""
    errs = []
    for m in re.finditer(r'<div class="code"[^>]*?data-src="([^"]+)"[^>]*?data-title="([^"]*)"', src):
        sid, title = m.group(1), m.group(2)
        head = title.split("·")[0].strip()
        if not re.match(r"^[A-Za-z0-9_]+\.(c|h)$", head):
            continue
        f = find_src(head)
        if not f:
            errs.append(f"代码片段引用未知文件: {head}")
            continue
        body = re.search(r'<script type="text/plain" id="%s">(.*?)</script>' % re.escape(sid), src, re.S)
        if not body:
            errs.append(f"缺少代码块 <script id=\"{sid}\">")
            continue
        raw = body.group(1)
        fsrc = norm(open(f, encoding="utf-8", errors="replace").read())
        lines = [l for l in raw.split("\n") if len(l.strip()) > 3]
        if not lines:
            continue
        hit = sum(1 for l in lines if norm(l) in fsrc)
        ratio = hit / len(lines)
        if ratio < 0.85:
            bad = [l.strip() for l in lines if norm(l) not in fsrc][:2]
            errs.append(f"{sid} 与 {head} 原文不符 ({ratio*100:.0f}%), 例: {bad}")
    return errs

def check_ids(src, p):
    """页面内联脚本里引用的元素 id 必须存在"""
    errs = []
    js = "\n".join(p.scripts)
    pats = [r'getElementById\(\s*["\']([^"\']+)["\']',
            r'Site\.\$\(\s*["\']#([A-Za-z0-9_-]+)["\']',
            r'Site\.on\(\s*["\']([A-Za-z0-9_-]+)["\']',
            r'Site\.Plot\(\s*["\']([A-Za-z0-9_-]+)["\']',
            r'data-for=["\']([A-Za-z0-9_-]+)["\']']
    used = set()
    for pat in pats:
        for m in re.finditer(pat, js):
            tail = js[m.end():m.end() + 8].lstrip()
            if tail.startswith("+"):
                continue          # 拼接出来的 id，跳过
            used.add(m.group(1))
    # data-for 也在 HTML 里出现，单独扫一遍 HTML
    for m in re.finditer(r'data-for=["\']([A-Za-z0-9_-]+)["\']', src):
        used.add(m.group(1))
    for u in sorted(used):
        if u.startswith("snip-") or u.startswith("s-"):
            continue
        if u not in p.ids:
            errs.append(f"脚本引用了不存在的 id: {u}")
    return errs

def check_search():
    """搜索索引里的每一条锚点都必须真实存在"""
    idx = os.path.join(ROOT, "assets", "search-index.js")
    if not os.path.exists(idx):
        return ["缺少 assets/search-index.js（跑 python _mksearch.py）"]
    raw = open(idx, encoding="utf-8").read()
    try:
        data = json.loads(raw[raw.index("["):raw.rindex("]") + 1])
    except Exception as e:
        return [f"search-index.js 解析失败: {e}"]
    cache, bad = {}, []
    for it in data:
        p = it.get("p", "")
        if p not in cache:
            f = os.path.join(ROOT, p + ".html")
            if not os.path.exists(f):
                bad.append(f"索引里有不存在的页面: {p}")
                continue
            cache[p] = set(re.findall(r'id="([^"]+)"', open(f, encoding="utf-8").read()))
        a = it.get("a")
        if a and a not in cache.get(p, ()):
            bad.append(f"索引锚点失效: {p}.html#{a}")
    return bad[:10]


def check(path):
    src = open(path, encoding="utf-8").read()
    p = Bal(); p.feed(src); p.close()
    errs = list(p.errs)
    for t, pos in p.stack:
        errs.append(f"未闭合 <{t}> @{pos}")
    # data-page 必须与文件名一致
    import re as _re
    m = _re.search(r'data-page="([^"]+)"', src)
    stem = os.path.splitext(os.path.basename(path))[0]
    if not m:
        errs.append("缺少 body[data-page]")
    elif m.group(1) != stem:
        errs.append(f"data-page=\"{m.group(1)}\" 与文件名 {stem}.html 不一致")
    if stem != "index" and "<h1" not in src:
        errs.append("缺少 <h1>")
    # 内联 JS 语法
    for i, js in enumerate(p.scripts):
        if not js.strip(): continue
        fd, tmp = tempfile.mkstemp(suffix=".js")
        os.close(fd)
        open(tmp, "w", encoding="utf-8").write(js)
        r = subprocess.run([NODE, "--check", tmp], capture_output=True, text=True)
        if r.returncode != 0:
            errs.append(f"内联脚本 #{i+1} 语法错误:\n{r.stderr.strip()[:600]}")
        os.unlink(tmp)
    # data-src 引用
    for ds in p.datasrc:
        if ds.lstrip("#") not in p.ids:
            errs.append(f"data-src 指向不存在的 id: {ds}")
    # 站内链接
    for h in p.hrefs:
        if h.startswith(("http", "#", "mailto:")): continue
        f = h.split("#")[0]
        if f and not os.path.exists(os.path.join(ROOT, f)):
            errs.append(f"链接目标不存在: {h}")
    errs += check_code(src)
    errs += check_ids(src, p)
    return errs, p

def main():
    files = sorted(f for f in os.listdir(ROOT) if f.endswith(".html"))
    total = 0
    print(f"{'文件':<22}{'大小':>8}  {'h2':>3} {'h3':>3} {'code':>5} {'canvas':>7} {'table':>6}")
    for f in files:
        path = os.path.join(ROOT, f)
        errs, p = check(path)
        src = open(path, encoding="utf-8").read()
        st = stats(src, p)
        n = os.path.getsize(path) // 1024
        print(f"{f:<22}{str(n)+'KB':>8}  {st['h2']:>3} {st['h3']:>3} {st['code']:>5} {st['canvas']:>7} {st['table']:>6}")
        if errs:
            total += len(errs)
            print(f"        [FAIL] {len(errs)} 处")
            for e in errs[:12]:
                print("        - " + e.replace("\n", "\n          "))
    print(f"\n{'-'*56}")
    extra = check_search()
    total += len(extra)
    if extra:
        print(f"搜索索引: {len(extra)} 处问题")
        for e in extra:
            print("        - " + e)
    else:
        print("搜索索引: OK")
    print(f"文件 {len(files)} 个, 问题 {total} 处")
    return 0 if total == 0 else 1

if __name__ == "__main__":
    sys.exit(main())