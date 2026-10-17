#!/usr/bin/env python3
"""公開ヘッダだけから、1ファイルで導入できる ahc_grid.hpp を生成する。"""

import argparse
from pathlib import Path
import re


ROOT = Path(__file__).resolve().parent
OUTPUT = ROOT / "single_include" / "ahc_grid.hpp"
# 依存元を先に置く。研究資料や任意のディレクトリは探索しない。
HEADERS = (
    "grid.hpp", "grid_ops.hpp", "grid_search.hpp",
    "shortest_path.hpp", "search_noise.hpp", "grid_path.hpp",
)
LOCAL_INCLUDE = re.compile(r'^\s*#\s*include\s*"([^"\n]+)"\s*$', re.MULTILINE)


def render():
    parts = [
        "// グリッドライブラリの単一ファイル版。C++17・標準ライブラリのみ。\n"
        "// このファイルだけをコピー、または解答コードの先頭へ貼り付けて使える。\n"
        "// 生成元: template/src/ の6ヘッダ。更新: python3 template/amalgamate.py\n"
        "// 直接編集せず生成元を変更する。実装コメント・各ヘッダのガードを保持する。\n"
        "#ifndef AHC_GRID_SINGLE_INCLUDE_HPP\n"
        "#define AHC_GRID_SINGLE_INCLUDE_HPP\n"
    ]
    emitted = set()
    for name in HEADERS:
        source = (ROOT / "src" / name).read_text(encoding="utf-8")
        for dependency in LOCAL_INCLUDE.findall(source):
            if dependency not in emitted:
                raise ValueError(f"{name}: 依存ヘッダが未登録または順序不正: {dependency}")
        source = LOCAL_INCLUDE.sub("", source).strip()
        parts.append(f"\n// ===== {name} =====\n{source}\n")
        emitted.add(name)
    parts.append("\n#endif  // AHC_GRID_SINGLE_INCLUDE_HPP\n")
    return "".join(parts)


def check_current():
    expected = render()
    if not OUTPUT.is_file() or OUTPUT.read_text(encoding="utf-8") != expected:
        raise SystemExit("単一ヘッダが未生成または古い状態です。python3 template/amalgamate.py を実行してください。")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="生成元との一致だけを確認する")
    args = parser.parse_args()
    if args.check:
        check_current()
        print("ahc_grid.hpp は生成元と一致しています。")
    else:
        content = render()
        OUTPUT.parent.mkdir(parents=True, exist_ok=True)
        OUTPUT.write_text(content, encoding="utf-8")
        print("生成しました: " + str(OUTPUT.relative_to(ROOT.parent)))


if __name__ == "__main__":
    main()
