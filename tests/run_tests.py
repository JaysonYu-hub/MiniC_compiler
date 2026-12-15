"""黑盒回归：执行真实编译器，并检查结果、错误阶段、源码位置和阶段产物。"""
import pathlib
import random
import re
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

compiler = str(pathlib.Path(sys.argv[1]).resolve())
count = 0


def invoke(source, *args):
    with tempfile.TemporaryDirectory() as folder:
        path = pathlib.Path(folder) / "case.mc"
        path.write_text(source, encoding="utf-8")
        return subprocess.run([compiler, *args, str(path)], text=True,
                              capture_output=True, timeout=10)


def good(name, source, expected, *args):
    global count
    p = invoke(source, *(args or ("--run",)))
    assert p.returncode == 0, (name, p.stdout, p.stderr)
    for text in expected:
        assert text in p.stdout, (name, text, p.stdout)
    count += 1


def bad(name, source, stage, message, *args):
    global count
    p = invoke(source, *(args or ("--run",)))
    assert p.returncode != 0, (name, "unexpected success", p.stdout)
    assert f"{stage} error:" in p.stderr and message in p.stderr, (name, p.stderr)
    if stage != "driver":
        assert re.search(r"case\.mc:\d+:\d+:", p.stderr), (name, p.stderr)
    count += 1


good("arithmetic", "int x=2+3*4; int y=(2+3)*4;", ["x [scope 0] = 14", "y [scope 0] = 20"])
good("unary", "int x= -(-3)+ +2; bool b=!!true;", ["x [scope 0] = 5", "b [scope 0] = true"])
good("negative division", "int x=-7/3;", ["x [scope 0] = -2"])
good("relations", "bool a=1<2; bool b=2<=2; bool c=3>2; bool d=3>=3; bool e=1!=2; bool f=true==false;",
     ["a [scope 0] = true", "b [scope 0] = true", "c [scope 0] = true", "d [scope 0] = true", "e [scope 0] = true", "f [scope 0] = false"])
good("if", "int x; if(true) x=4; else x=9; int y=x;", ["y [scope 0] = 4"])
good("else", "int x=0; if(false) x=4; else x=9;", ["x [scope 0] = 9"])
good("dangling else", "int x=0; if(true) if(false) x=1; else x=2;", ["x [scope 0] = 2"])
good("while unmatched if", "int x=0;while(x<3) if(x<3)x=x+1;", ["x [scope 0] = 3"])
good("else through while", "int x=0;if(true) while(x<1) if(false)x=8;else x=1;", ["x [scope 0] = 1"])
good("outer else after matched while", "int x=0;if(false) while(false) if(true)x=1;else x=2;else x=3;", ["x [scope 0] = 3"])
good("dangling else with return", "int main(){if(true) if(false)return 1;else return 2;return 3;}", ["return = 2"])
good("loop", "int i=0,s=0; while(i<10){s=s+i;i=i+1;}", ["i [scope 0] = 10", "s [scope 0] = 45"])
good("nested loops", "int i=0,s=0; while(i<3){int j=0;while(j<4){s=s+1;j=j+1;}i=i+1;}", ["s [scope 0] = 12"])
good("scope", "int x=1; {int x=2; x=x+1;} x=x+4;", ["v0 x [scope 0] = 5", "v1 x [scope 1] = 3"])
good("short circuit and", "bool b=false && (1/0>0);", ["b [scope 0] = false"])
good("short circuit or", "bool b=true || (1/0>0);", ["b [scope 0] = true"])
good("nested short circuit", "bool b=(false || true) && !(false && (1/0>0));", ["b [scope 0] = true"])
good("rhs evaluated", "bool b=false || (3>2); bool c=true && false;", ["b [scope 0] = true", "c [scope 0] = false"])
good("main", "int main(){int x=5;return x+1;x=9;}", ["x [scope 0] = 5", "return = 6"])
good("branch return", "int main(){if(true)return 7;else return 8;}", ["return = 7"])
good("comments", "/* a\n **/ int x=3; // b\n", ["x [scope 0] = 3"])
good("empty", "", ["return = 0"])
good("zero iteration", "int x=1;while(false){x=2;}", ["x [scope 0] = 1"])
good("unread variable", "int x;", ["x [scope 0] = <uninitialized>"])
good("integer boundaries", "int x=-2147483647-1; int y=2147483647;", ["= -2147483648", "= 2147483647"])
good("tokens", "bool x=true;", ["1:1 BOOL", "1:6 IDENT", "1:8 TRUE"], "--tokens")
good("tokens stop before syntax", "int ;", ["INT", "SEMI"], "--tokens")
good("ast stop before semantic", "x=1;", ["Assign x", "Literal 1"], "--ast")
good("symbol table", "bool x=true;", ["v0 x bool 0 1:6", "semantic check: passed"], "--check")
good("tac", "int x=1;if(x<2)x=3;", ["v0 = 1", "Cjmp", "Label", "Jmp"], "--tac")
good("target", "int x=1+2;", ["PUSH 1", "PUSH 2", "ADD", "STORE", "HALT"], "--target")

for name, source, stage, message in [
    ("illegal", "int x=1; @", "lexer", "illegal character"),
    ("malformed integer", "int x=12abc;", "lexer", "invalid integer"),
    ("comment", "/* unfinished", "lexer", "unterminated"),
    ("semicolon", "int x=1", "parser", "syntax error"),
    ("parenthesis", "if(true {;}", "parser", "syntax error"),
    ("bad expression", "int x=1+;", "parser", "syntax error"),
    ("literal range", "int x=2147483648;", "parser", "exceeds"),
    ("other function", "int foo(){}", "parser", "only int main"),
    ("undeclared", "x=1;", "semantic", "undeclared"),
    ("duplicate", "int x=1;bool x=true;", "semantic", "duplicate"),
    ("initialization type", "int x=true;", "semantic", "initializer"),
    ("assignment type", "int x=1;x=false;", "semantic", "assignment"),
    ("condition type", "if(1){;}", "semantic", "if condition"),
    ("while type", "while(1){;}", "semantic", "while condition"),
    ("arithmetic type", "int x=true+2;", "semantic", "left operand"),
    ("logical type", "bool x=1&&true;", "semantic", "left operand"),
    ("equality type", "bool x=1==true;", "semantic", "equality operands"),
    ("unary type", "bool x=!1;", "semantic", "unary operand"),
    ("uninitialized", "int x;int y=x;", "semantic", "uninitialized"),
    ("self initialization", "int x=x;", "semantic", "uninitialized"),
    ("branch initialization", "int x;if(true)x=1;int y=x;", "semantic", "uninitialized"),
    ("loop initialization", "int x;while(false){x=1;}int y=x;", "semantic", "uninitialized"),
    ("scope leak", "{int x=1;}int y=x;", "semantic", "undeclared"),
    ("return without main", "return 0;", "semantic", "requires int main"),
    ("return type", "int main(){return false;}", "semantic", "return value"),
    ("division zero", "int x=1/0;", "runtime", "division by zero"),
    ("overflow", "int x=2147483647+1;", "runtime", "overflow"),
    ("division overflow", "int x=(-2147483647-1)/(-1);", "runtime", "overflow"),
    ("negation overflow", "int x=-(-2147483647-1);", "runtime", "overflow"),
    ("required rhs", "bool x=true && (1/0>0);", "runtime", "division by zero"),
]:
    bad(name, source, stage, message)

bad("loop guard", "while(true){}", "runtime", "instruction limit", "--run", "--max-steps", "30")
bad("bad step option", "", "driver", "positive integer", "--max-steps", "-1")
p = invoke("/*first\nsecond*/\n@", "--tokens")
assert ":3:1: lexer error:" in p.stderr, p.stderr
count += 1

# 固定随机种子的算术差分：预期值由 Python 计算，不复用编译器实现。
rng = random.Random(20261209)
for i in range(50):
    a, b, c = [rng.randint(-50, 50) for _ in range(3)]
    good(f"arithmetic differential {i}", f"int x=({a})+({b})*({c});",
         [f"x [scope 0] = {a + b * c}\n"])

for i in range(12):
    n = rng.randint(0, 30)
    good(f"loop differential {i}", f"int i=0,s=0;while(i<{n}){{s=s+i;i=i+1;}}",
         [f"s [scope 0] = {n * (n - 1) // 2}\n"])

with tempfile.TemporaryDirectory() as folder:
    root = pathlib.Path(folder)
    path = root / "case.mc"
    path.write_text("int x=1;", encoding="utf-8")
    command = [compiler, "--all", str(path), "--out-dir", str(root / "out")]
    p = subprocess.run(command, text=True, capture_output=True, timeout=10)
    assert p.returncode == 0, p.stderr
    files = sorted(p.name for p in (root / "out").iterdir())
    assert files == ["01_tokens.txt", "02_ast.txt", "03_symbols.txt", "04_tac.txt", "05_target.mvm", "06_result.txt"], files
    p = subprocess.run([compiler, "--execute", str(root / "out" / "05_target.mvm")],
                       text=True, capture_output=True, timeout=10)
    assert p.returncode == 0 and "x [scope 0] = 1" in p.stdout, p.stderr
    count += 1
    p = subprocess.run(command, text=True, capture_output=True, timeout=10)
    assert p.returncode != 0 and "output already exists" in p.stderr
    count += 2

with tempfile.TemporaryDirectory() as folder:
    root = pathlib.Path(folder)
    path = root / "bad.mc"
    path.write_text("int x=true;", encoding="utf-8")
    p = subprocess.run([compiler, "--all", str(path), "--out-dir", str(root / "out")],
                       text=True, capture_output=True, timeout=10)
    assert p.returncode != 0
    assert not (root / "out" / "04_tac.txt").exists()
    assert not (root / "out" / "05_target.mvm").exists()
    count += 1

good("standalone VM", "slots 1\n0: PUSH 10\n1: PUSH 3\n2: SUB\n3: RET\n", ["return = 7"], "--execute")
bad("VM stack", "slots 0\n0: ADD\n1: HALT\n", "runtime", "stack underflow", "--execute")
bad("VM target", "slots 0\n0: JMP 9\n", "target", "invalid VM file", "--execute")
bad("VM bad opcode", "slots 0\n0: UNKNOWN\n", "target", "invalid VM file", "--execute")
bad("VM uninitialized", "slots 1\n0: LOAD 0\n1: HALT\n", "runtime", "uninitialized", "--execute")
bad("VM bad slot", "slots 1\n0: LOAD 2\n1: HALT\n", "target", "invalid VM file", "--execute")
bad("VM nonempty stack", "slots 0\n0: PUSH 1\n1: HALT\n", "runtime", "nonempty", "--execute")
bad("VM no halt", "slots 0\n0: PUSH 1\n", "runtime", "without HALT", "--execute")
good("CFG empty", "", ["(empty CFG)"], "--cfg")
good("CFG straight line", "int x=1;", ["entry: B0\nB0 [0, 1)", "pred: -\n  succ: -"], "--cfg")
good("CFG if-else join", "int x=0;if(true)x=1;else x=2;int y=x;",
     ["succ: B1(true) B2(false)", "pred: B1(jump) B2(fallthrough)"], "--cfg")
loop = pathlib.Path(__file__).parent / "examples" / "03_loop.mc"
good("CFG while back and exit edges", loop.read_text(encoding="utf-8"),
     ["pred: B0(fallthrough) B2(jump)", "succ: B2(true) B3(false)", "succ: B1(jump)"], "--cfg")
good("CFG does not execute", "int x=1/0;", ["1 / 0"], "--cfg")
bad("CFG requires valid semantics", "int x=true;", "semantic", "initializer", "--cfg")

with tempfile.TemporaryDirectory() as folder:
    out = pathlib.Path(folder) / "cfg"
    p = subprocess.run([compiler, "--cfg", str(loop), "--out-dir", str(out)],
                       text=True, capture_output=True, timeout=10)
    assert p.returncode == 0, p.stderr
    assert sorted(path.name for path in out.iterdir()) == [
        "01_tokens.txt", "02_ast.txt", "03_symbols.txt", "04_cfg.txt", "04_tac.txt"
    ]
    assert "succ: B2(true) B3(false)" in (out / "04_cfg.txt").read_text(encoding="utf-8")
    count += 1

def check_svg(svg, blocks, edges):
    ns = {"svg": "http://www.w3.org/2000/svg"}
    root = ET.fromstring(svg)
    assert root.tag == "{http://www.w3.org/2000/svg}svg"
    groups = root.findall(".//svg:g", ns)
    assert [g.attrib["id"] for g in groups if "id" in g.attrib] == blocks
    found = [(g.attrib["data-from"], g.attrib["data-to"], g.attrib["data-kind"])
             for g in groups if "data-from" in g.attrib]
    assert found == edges, found
    paths = root.findall(".//svg:g[@data-kind]/svg:path", ns)
    assert len(paths) == len(edges)
    assert all(path.attrib.get("marker-end") == "url(#arrow)" for path in paths)
    return "".join(root.itertext())


with tempfile.TemporaryDirectory() as folder:
    out = pathlib.Path(folder) / "svg"
    p = subprocess.run([compiler, "--cfg-svg", str(loop), "--out-dir", str(out)],
                       text=True, capture_output=True, timeout=10)
    assert p.returncode == 0, p.stderr
    assert p.stdout == (out / "04_cfg.svg").read_text(encoding="utf-8")
    assert sorted(path.name for path in out.iterdir()) == [
        "01_tokens.txt", "02_ast.txt", "03_symbols.txt", "04_cfg.svg", "04_tac.txt"
    ]
    labels = check_svg(p.stdout, [f"B{i}" for i in range(6)], [
        ("B0", "B1", "fallthrough"), ("B1", "B2", "true"), ("B1", "B3", "false"),
        ("B2", "B1", "jump"), ("B3", "B5", "true"), ("B3", "B4", "false"),
        ("B4", "B5", "fallthrough")
    ])
    assert "t0 = v0 <= 5" in labels and "Return v1" in labels
    count += 1

p = invoke("", "--cfg-svg")
assert p.returncode == 0 and "(empty CFG)" in check_svg(p.stdout, [], []), p.stderr
count += 1
bad("CFG SVG requires valid semantics", "int x=true;", "semantic", "initializer", "--cfg-svg")

print(f"PASS: {count} MiniC checks")
