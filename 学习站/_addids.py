# -*- coding: utf-8 -*-
"""给 <main> 里所有 h2/h3 补上 id, 让站内搜索和深链接能定位到每一节。
用法: python _addids.py [--dry]
已有 id 的标题不动; 新 id 形如 sec3 (每页从 1 开始, 跳过已占用的 id)。
"""
import os, re, sys

ROOT = os.path.dirname(os.path.abspath(__file__))
DRY = "--dry" in sys.argv
HEAD = re.compile(r"<h([23])([^>]*)>", re.I)


def patch(src):
    m = re.search(r"<main[^>]*>", src, re.I)
    if not m:
        return src, 0
    head_end = m.end()
    tail_m = re.search(r"</main>", src, re.I)
    if not tail_m:
        return src, 0
    body, tail = src[head_end:tail_m.start()], src[tail_m.start():]

    used = set(re.findall(r'id="([^"]+)"', src))
    n = [0]
    cnt = [0]

    def rep(mm):
        tag, attrs = mm.group(1), mm.group(2)
        if re.search(r'\bid\s*=', attrs):
            return mm.group(0)
        while True:
            n[0] += 1
            cand = "sec%d" % n[0]
            if cand not in used:
                break
        used.add(cand)
        cnt[0] += 1
        return "<h%s%s id=\"%s\">" % (tag, attrs, cand)

    body = HEAD.sub(rep, body)
    return src[:head_end] + body + tail, cnt[0]


def main():
    total = 0
    for f in sorted(os.listdir(ROOT)):
        if not f.endswith(".html"):
            continue
        p = os.path.join(ROOT, f)
        src = open(p, encoding="utf-8").read()
        out, n = patch(src)
        if n:
            total += n
            print(f"{f:<22} +{n}")
            if not DRY:
                open(p, "w", encoding="utf-8", newline="").write(out)
    print(f"共补 {total} 个 id" + (" (dry run, 未写入)" if DRY else ""))


if __name__ == "__main__":
    main()