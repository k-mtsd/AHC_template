#!/usr/bin/env python3
"""Python 標準ライブラリだけで、公開する C++17 の使用例・テストをビルドする。"""

import argparse
import os
from pathlib import Path
import shlex
import subprocess

from amalgamate import check_current


ROOT = Path(__file__).resolve().parent
TESTS = ("grid", "grid_ops", "grid_search", "shortest_path", "search_noise", "grid_path", "grid_unified")
EXAMPLES = ("grid", "grid_ops", "grid_search", "grid_path", "grid_state", "grid_unified")
BENCHMARKS = {
    "grid_direct": "benchmarks",
    "grid": "benchmarks/extra",
    "grid_ops": "benchmarks/extra",
    "grid_search": "benchmarks/extra",
    "shortest_path": "benchmarks/extra",
    "grid_path": "benchmarks/extra",
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("actions", nargs="*", metavar="ACTION",
                        help="test, examples, bench (local only, compile only), build (compile tests/examples)")
    parser.add_argument("--cxx", default=os.environ.get("CXX", "g++"), help="compiler executable")
    parser.add_argument("--build-dir", type=Path, default=ROOT / "build")
    parser.add_argument("--bench", action="append", choices=(*BENCHMARKS, "all"),
                        help="ローカルの測定対象を選ぶ（複数指定可）。省略時はgrid_direct、allは追加5本も含む")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--release", action="store_true", help="-O3 -DNDEBUG")
    mode.add_argument("--sanitize", action="store_true", help="AddressSanitizer + UBSan")
    args = parser.parse_args()
    actions = args.actions or ["test", "examples"]
    invalid = [action for action in actions if action not in ("test", "examples", "bench", "build")]
    if invalid:
        parser.error("unknown action: " + ", ".join(invalid))
    if args.bench and "bench" not in actions:
        parser.error("--bench requires the bench action")
    benchmarks = args.bench or ["grid_direct"]
    if "all" in benchmarks:
        benchmarks = BENCHMARKS
    if "bench" in actions:
        missing = [unit for unit in dict.fromkeys(benchmarks)
                   if not (ROOT / BENCHMARKS[unit] / (unit + "_bench.cpp")).is_file()]
        if missing:
            parser.error("ベンチマークはGit管理外のローカル専用です。対象がありません: "
                         + ", ".join(missing))
    check_current()
    output = args.build_dir.resolve()
    output.mkdir(parents=True, exist_ok=True)
    flags = ["-std=c++17", "-Wall", "-Wextra", "-Wpedantic", "-Werror"]
    if args.sanitize:
        flags += ["-O1", "-g", "-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
    elif args.release:
        flags += ["-O3", "-DNDEBUG"]
    else:
        flags += ["-O2"]

    # ビルド対象を明示的に列挙し、研究資料は探索・読み込みしない。
    targets = []
    for action in dict.fromkeys(actions):
        if action in ("test", "build"):
            targets.extend(("tests", unit + "_test", action == "test") for unit in TESTS)
        if action in ("examples", "build"):
            targets.extend(("examples", unit + "_minimal", action == "examples") for unit in EXAMPLES)
        if action == "bench":
            # 通常は専用実装との比較だけをビルドし、追加測定は明示的に選ぶ。
            targets.extend((BENCHMARKS[unit], unit + "_bench", False)
                           for unit in dict.fromkeys(benchmarks))

    compiled = set()
    executed = set()
    for folder, name, should_run in targets:
        binary = output / name
        if name not in compiled:
            command = [args.cxx, *flags, "-I", str(ROOT / "single_include"), "-I", str(ROOT / "src"),
                       str(ROOT / folder / (name + ".cpp")), "-o", str(binary)]
            print(shlex.join(command), flush=True)
            subprocess.run(command, check=True)
            compiled.add(name)
        if should_run and name not in executed:
            print(str(binary), flush=True)
            subprocess.run([str(binary)], check=True)
            executed.add(name)
    if "bench" in actions:
        print("Benchmarks compiled only; run fixed-work and time-budget measurements separately.")


if __name__ == "__main__":
    main()
