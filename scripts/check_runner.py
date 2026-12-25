"""Sanity check for the runner's limits: run small C++ programs and print the verdict and the measured memory.

    docker compose run --rm -T app poetry run python scripts/check_runner.py
"""
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "src"))
from CodeWriter.core.runner import Runner  # noqa: E402
from CodeWriter.utils.exceptions import ExecutionError  # noqa: E402

PROGRAMS = {
    "hello": 'int main(){ puts("hi"); }',
    "alloc40": "int main(){ std::vector<char> v(40<<20, 1); printf(\"%d\\n\", v[123]); }",
    "alloc10": "int main(){ std::vector<char> v(10<<20, 1); printf(\"%d\\n\", v[123]); }",
    "alloc100": "int main(){ std::vector<char> v(100<<20, 1); printf(\"%d\\n\", v[123]); }",
    "loop": "int main(){ volatile long x=0; for(;;) x++; }",
    "segfault": "int main(){ volatile int *p = nullptr; *p = 1; }",
    "exit3": "int main(){ return 3; }",
    "recursion": "int f(int n){ volatile char b[64]; b[0]=n; return n ? f(n-1)+b[0] : 0; }"
                 " int main(){ printf(\"%d\\n\", f(1000000)); }",
}
CASES = [  # program, memory limit MB, expected verdict
    ("hello", 16, "OK"), ("alloc10", 16, "OK"), ("alloc40", 16, "Memory Limit Exceeded"),
    ("alloc100", 256, "OK"), ("alloc100", 64, "Memory Limit Exceeded"), ("loop", 256, "Time Limit Exceeded"),
    ("segfault", 256, "Runtime Error"), ("exit3", 256, "Runtime Error"), ("recursion", 256, "OK"),
]


def main():
    work = Path(tempfile.mkdtemp())
    (work / "in.txt").write_text("")
    for name, body in PROGRAMS.items():
        src = work / f"{name}.cpp"
        src.write_text("#include <bits/stdc++.h>\n" + body + "\n")
        subprocess.run(["g++", "-O2", "-o", str(work / name), str(src)], check=True)
    failures = 0
    for name, ml, expected in CASES:
        runner = Runner(1.0, 2.0, ml)
        try:
            result = runner.run(str(work / name), str(work / "in.txt"), str(work / "out.txt"), str(work / "err.txt"))
            got, detail = "OK", f"{result.memory_mb:.1f} MB, {result.time:.2f} s"
        except ExecutionError as e:
            got, detail = e.kind, str(e).splitlines()[0]
        ok = got == expected
        failures += not ok
        print(f"{'PASS' if ok else 'FAIL'}  {name:10} ML={ml:4} MB  -> {got:22} ({detail})")
    print("all passed" if not failures else f"{failures} failed")
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()
