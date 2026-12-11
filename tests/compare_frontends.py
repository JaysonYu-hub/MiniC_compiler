"""只读比较两份编译器的正常程序输出；基线二进制不进入仓库。"""
import pathlib
import random
import subprocess
import sys
import tempfile

before = str(pathlib.Path(sys.argv[1]).resolve())
after = str(pathlib.Path(sys.argv[2]).resolve())
root = pathlib.Path(__file__).parent
sources = [p.read_text(encoding="utf-8") for p in sorted((root / "examples").glob("*.mc"))]
sources += [
    "", "{}", ";", "int x;", "bool x=!false;",
    "int x=0;while(x<4)if(x<4)x=x+1;",
    "int x=0;if(true)while(x<1)if(false)x=8;else x=1;",
    "int x=0;if(false)while(false)if(true)x=1;else x=2;else x=3;",
    "int main(){if(true)if(false)return 1;else return 2;return 3;}",
    "int a=1,b=a+2;{int a=9;a=a-1;}a=b+3;",
    "bool a=true||(1/0>0);bool b=false&&(1/0>0);",
    "int main(){return -7/3;}",
]
rng = random.Random(20261211)
for _ in range(30):
    a, b, c = [rng.randint(-20, 20) for _ in range(3)]
    sources.append(f"int x=({a})+({b})*({c});bool ok=x<=100;")

count = 0
with tempfile.TemporaryDirectory() as directory:
    path = pathlib.Path(directory) / "compare.mc"
    for source in sources:
        path.write_text(source, encoding="utf-8")
        for mode in ("--tokens", "--ast", "--check", "--tac", "--target", "--run", "--all"):
            left = subprocess.run([before, mode, str(path)], capture_output=True, timeout=10)
            right = subprocess.run([after, mode, str(path)], capture_output=True, timeout=10)
            assert left.returncode == right.returncode == 0, (source, mode, left.stderr, right.stderr)
            assert left.stdout == right.stdout, (source, mode, left.stdout, right.stdout)
            count += 1
print(f"PASS: {count} before/after output comparisons")
