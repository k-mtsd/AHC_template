#!/usr/bin/env python3
"""README.md から単独で開ける index.html を生成する。Python 3 標準ライブラリのみ。"""

import argparse
from html import escape
from pathlib import Path
import re


ROOT = Path(__file__).resolve().parent


def inline(text):
    text = escape(text)
    text = re.sub(r"`([^`]+)`", r"<code>\1</code>", text)
    text = re.sub(r"\*\*(.+?)\*\*", r"<strong>\1</strong>", text)
    return re.sub(r"\[([^\]]+)\]\((#[^ )]+)\)", r'<a href="\2">\1</a>', text)


def table(lines):
    rows = [[cell.strip() for cell in line.strip("|").split("|")] for line in lines]
    titles = rows[0]
    if any(len(row) != len(titles) for row in rows) or set(rows[1]) != {"---"}:
        raise ValueError(lines[0])
    head = "".join(f'<th scope="col">{inline(s)}</th>' for s in titles)
    body = []
    for row in rows[2:]:
        cells = "".join(f'<td data-label="{escape(t)}">{inline(s)}</td>' for t, s in zip(titles, row))
        body.append(f"<tr>{cells}</tr>")
    kinds = {"採用する条件": " methods", "はい": " questions", "初めに試す方針": " cases", "次が A": " costs"}
    return (f'<div class="sheet{kinds.get(titles[1], "")}"><table><thead><tr>' + head +
            "</tr></thead><tbody>\n" + "\n".join(body) + "\n</tbody></table></div>")


def render(markdown):
    # このガイドでは、各段落・表・リストを空行で区切る。
    title, *blocks = markdown.strip().split("\n\n")
    if not title.startswith("# "):
        raise ValueError("タイトルがありません")
    toc, body = [], []
    anchors = set()
    for block in blocks:
        lines = block.splitlines()
        if block.startswith("##"):
            marks, name = block.split(" ", 1)
            anchor = name.lower()
            if marks not in ("##", "###") or not re.fullmatch(r"\w+", name) or anchor in anchors:
                raise ValueError(block)
            anchors.add(anchor)
            if marks == "##":
                toc.append(f'<a href="#{anchor}">{name}</a>')
            body.append(f'<h{len(marks)} id="{anchor}">{name}</h{len(marks)}>')
        elif block.startswith("|"):
            body.append(table(lines))
        elif re.match(r"(-|\d+\.) ", block):
            tag = "ul" if block.startswith("-") else "ol"
            items = [inline(line.split(" ", 1)[1]) for line in lines]
            body.append(f"<{tag}><li>" + "</li>\n<li>".join(items) + f"</li></{tag}>")
        elif " ｜ " in block:
            body.append('<p class="shortcuts">' + inline(block.replace(' ｜ ', ' ')) + '</p>')
        else:
            body.append(f"<p>{inline(block)}</p>")

    html = "\n".join(body)
    if re.search(r"\]\(|\*\*|`", html):
        raise ValueError("未変換の Markdown があります")
    missing = set(re.findall(r'href="#([^"]+)"', html)) - anchors
    if missing:
        raise ValueError(f"リンク先の見出しがありません {missing}")
    layout = (ROOT / "page.html.in").read_text(encoding="utf-8")
    return (layout.replace("{{title}}", escape(title[2:]))
            .replace("{{toc}}", "\n".join(toc)).replace("{{article}}", html))


def check_decisions(text):
    """質問の参照先と、全ての分岐が本文の見出しに到達することを確認する。"""
    rows = re.findall(r"^\| (Q\d+)　[^|]+ \| ([^|]+) \| ([^|]+) \|$", text, re.M)
    reached = set()

    def walk(key):
        if key.startswith("["):
            if not re.fullmatch(r"\[.+?\]\(#\w+\)", key):
                raise ValueError(key)
            return
        if key in reached or key not in questions:
            raise ValueError(f"分岐表の番号を確認してください {key}")
        reached.add(key)
        for target in questions[key]:
            walk(target)

    questions = {q: (yes, no) for q, yes, no in rows}
    walk("Q1")
    if len(reached) != len(rows):
        raise ValueError("重複または到達できない質問があります")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="生成済みの HTML と照合する")
    args = parser.parse_args()
    source = (ROOT / "README.md").read_text(encoding="utf-8")
    check_decisions(source)
    html = render(source)
    if re.search(r'(src|href)="(?!#)', html):
        raise ValueError("単独版に外部参照があります")
    output = ROOT / "index.html"
    if args.check:
        if not output.exists() or output.read_text(encoding="utf-8") != html:
            parser.error("index.html の再生成が必要です")
    else:
        output.write_text(html, encoding="utf-8")
    print(output)


if __name__ == "__main__":
    main()
