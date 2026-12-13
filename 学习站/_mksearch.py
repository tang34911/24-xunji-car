# -*- coding: utf-8 -*-
"""生成站内搜索索引 assets/search-index.js
用法: python _mksearch.py

把每页正文按"小节"切开, 每个小节再切成约 200 字的块。
每条记录 = {p: 页面, a: 锚点(可能是空), t: 小节标题, x: 正文块}
代码块的 data-title 也会并进正文, 这样能搜 "SI2C_Write" 这类函数名。
"""
import os, re, json, html

ROOT = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(ROOT, "assets", "search-index.js")
CHUNK = 110

TAG = re.compile(r"<[^>]+>")
DROP = re.compile(r"<(script|style)\b.*?</\1>", re.S | re.I)


def clean(s):
    s = DROP.sub(" ", s)
    s = TAG.sub(" ", s)
    s = html.unescape(s)
    return re.sub(r"\s+", " ", s).strip()


def split_chunks(text):
    out, buf = [], ""
    for sent in re.split(r"(?<=[。！？；])", text):
        if len(buf) + len(sent) > CHUNK and buf:
            out.append(buf.strip())
            buf = ""
        buf += sent
    if buf.strip():
        out.append(buf.strip())
    return out


def build(path, stem):
    src = open(path, encoding="utf-8").read()
    m = re.search(r"<main[^>]*>(.*)</main>", src, re.S)
    body = m.group(1) if m else src
    body = DROP.sub(" ", body)
    # 代码块标题并入正文
    body = re.sub(r'<div class="code"[^>]*data-title="([^"]*)"',
                  lambda mm: '<i data-t=" ' + clean(mm.group(1)) + ' "></i>', body)

    # 按 h2/h3/h4 切小节
    marks = [h.start() for h in re.finditer(r"<h[234][^>]*>", body)]
    out = []
    for i, pos in enumerate(marks):
        end = marks[i + 1] if i + 1 < len(marks) else len(body)
        seg = body[pos:end]
        hm = re.match(r'<h[234]([^>]*)>(.*?)</h[234]>', seg, re.S)
        if not hm:
            continue
        attrs, title_html = hm.group(1), hm.group(2)
        title = clean(title_html)
        idm = re.search(r'id="([^"]+)"', attrs)
        anchor = idm.group(1) if idm else ""
        if not anchor:                             # 没有锚点的标题不进索引(点了也跳不过去)
            continue
        if len(title) > 60:
            title = title[:60]
        text = clean(seg[hm.end():])[:CHUNK]
        out.append({"p": stem, "a": anchor, "t": title, "x": text})
    if not out:                                    # 没有标题的页面: 整页一块
        t = clean(body)
        for ch in split_chunks(t)[:8]:
            out.append({"p": stem, "a": "", "t": "", "x": ch})
    return out


def main():
    files = sorted(f for f in os.listdir(ROOT) if f.endswith(".html"))
    items = []
    for f in files:
        items += build(os.path.join(ROOT, f), f[:-5])
    items = [it for it in items if it["t"] or it["x"]]
    js = "window.SEARCH_INDEX=" + json.dumps(items, ensure_ascii=False, separators=(",", ":")) + ";\n"
    open(OUT, "w", encoding="utf-8", newline="\n").write(js)
    print(f"索引 {len(items)} 条, {len(js)/1024:.0f} KB -> assets/search-index.js")


if __name__ == "__main__":
    main()