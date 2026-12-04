"""The OpenGL render backend without a GL context: the C++ unit checks of
its pure logic (src/platform/host/hostrenderglprogram.cpp,
tests/render/glprogram_test.cpp), the backend (hostrendergl.cpp) driven
through the render interface against recording SDL2 / OpenGL stand-ins
(tests/render/glbackend_test.cpp), and a replay of the traced draw states (tests/render/render-trace-draws.txt,
docs/renderer-port.md 1) through the program generator.

    python -m unittest tests.test_render_gl
    python tests/test_render_gl.py --programs <folder>   (writes every replayed
        program as .vert/.frag and glsl-check.html, which compiles and links
        them all with WebGL (GLSL ES 1.00) in any browser)

LR2_RENDER_TRACES (a ;-separated list of trace files) replays full traces
instead of the extract.
"""
import itertools
import json
import os
import re
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import render_harness  # noqa: E402

TESTS = os.path.join(render_harness.ROOT, "tests", "render")
SOURCES = [os.path.join(TESTS, "glprogram_test.cpp"),
           os.path.join(render_harness.ROOT, "LEGO Racers 2", "src", "platform", "host", "hostrenderglprogram.cpp")]
DEFINES = ["LR2_HOST_RENDER_OWN_TYPES=1", "LR2_HOST_RENDER_D3D8=0"]
# The backend itself against recording SDL2 / OpenGL stand-ins.
BACKEND_SOURCES = [os.path.join(TESTS, "glbackend_test.cpp"),
                   os.path.join(render_harness.ROOT, "LEGO Racers 2", "src", "platform", "host", "hostrendergl.cpp"),
                   SOURCES[1]]
BACKEND_DEFINES = ["LR2_HOST_RENDER_OWN_TYPES=1", "LR2_HOST_SDL=1"]
SDL_STUB = os.path.join(render_harness.ROOT, "port", "sdl2-stub")
EXTRACT = os.path.join(TESTS, "render-trace-draws.txt")

# Direct3D 8 numbers used below.
RS = {"ZENABLE": 7, "ZWRITEENABLE": 14, "ALPHATESTENABLE": 15, "SRCBLEND": 19, "DESTBLEND": 20, "CULLMODE": 22,
      "ZFUNC": 23, "ALPHAREF": 24, "ALPHAFUNC": 25, "ALPHABLENDENABLE": 27, "FOGENABLE": 28, "SPECULARENABLE": 29,
      "FOGTABLEMODE": 35, "STENCILENABLE": 52, "LIGHTING": 137, "FOGVERTEXMODE": 140, "COLORVERTEX": 141,
      "DIFFUSEMATERIALSOURCE": 145, "AMBIENTMATERIALSOURCE": 147, "EMISSIVEMATERIALSOURCE": 148}
TSS = {"COLOROP": 1, "COLORARG1": 2, "COLORARG2": 3, "ALPHAOP": 4, "ALPHAARG1": 5, "ALPHAARG2": 6,
       "TEXCOORDINDEX": 11, "TEXTURETRANSFORMFLAGS": 24}
TCI_REFLECTION = 0x30000
DISABLE = 1


def merged(a, b):
    result = dict(a)
    result.update(b)
    return result


def read_traces(paths):
    """Rows of the [draw stages] and [draw states] sections of the traces."""
    stages, states = set(), set()
    for path in paths:
        section = None
        with open(path) as f:
            for line in f:
                if line.startswith("["):
                    section = ("stages" if line.startswith("[draw stages") else
                               "states" if line.startswith("[draw states") else None)
                    continue
                m = re.match(r"^(0x[0-9a-f]+) (0x[0-9a-f]+) (0x[0-9a-f]+) (0x[0-9a-f]+) : \d+", line)
                if m and section:
                    row = tuple(int(v, 16) for v in m.groups())
                    (stages if section == "stages" else states).add(row)
    return sorted(stages), sorted(states)


def stage_variants(row):
    """Stage states for one traced stage row. The trace keeps only the low
    byte of TEXCOORDINDEX: a cube texture or a 3-component transform means
    the reflection vector (the game's environment maps); a 2-component
    transform is replayed both as passed-through and as reflection
    coordinates (sphere maps)."""
    stage, color, alpha, texture = row
    index, flags, kind = texture & 0xff, (texture >> 8) & 0xff, (texture >> 16) & 0xff
    base = {TSS["COLOROP"]: color & 0xff, TSS["COLORARG1"]: (color >> 8) & 0xff,
            TSS["COLORARG2"]: (color >> 16) & 0xff, TSS["ALPHAOP"]: alpha & 0xff,
            TSS["ALPHAARG1"]: (alpha >> 8) & 0xff, TSS["ALPHAARG2"]: (alpha >> 16) & 0xff,
            TSS["TEXTURETRANSFORMFLAGS"]: flags}
    if kind == 2 or flags == 3:
        indices = [TCI_REFLECTION | index]
    elif flags == 2:
        indices = [index, TCI_REFLECTION | index]
    else:
        indices = [index]
    return [(merged(base, {TSS["TEXCOORDINDEX"]: i}), kind) for i in indices]


def chains(stage_rows):
    """Every stage sequence the traced rows can form (stage 0, then 1, ...
    until a DISABLE colour operation)."""
    by_stage = {}
    for row in stage_rows:
        by_stage.setdefault(row[0], []).extend(stage_variants(row))
    result = []

    def extend(prefix, stage):
        options = by_stage.get(stage, [])
        if not options:
            result.append(prefix)
            return
        for states, kind in options:
            item = prefix + [(states, kind)]
            if states[TSS["COLOROP"]] == DISABLE:
                result.append(item)
            else:
                extend(item, stage + 1)

    extend([], 0)
    return result


def state_settings(row):
    fvf, flags, blend, fog = row
    names = ["LIGHTING", "FOGENABLE", "ALPHATESTENABLE", "ALPHABLENDENABLE", "SPECULARENABLE", "COLORVERTEX",
             "STENCILENABLE", "ZENABLE", "ZWRITEENABLE"]
    rs = {RS[n]: (flags >> i) & 1 for i, n in enumerate(names)}
    rs.update({RS["SRCBLEND"]: blend & 0xff, RS["DESTBLEND"]: (blend >> 8) & 0xff, RS["CULLMODE"]: (blend >> 16) & 0xff,
               RS["ALPHAFUNC"]: (blend >> 24) & 0xff, RS["ALPHAREF"]: 0x7f, RS["FOGTABLEMODE"]: fog & 0xff,
               RS["FOGVERTEXMODE"]: (fog >> 8) & 0xff, RS["ZFUNC"]: (fog >> 16) & 0xff})
    return fvf, rs


# Light sets (slot types) replayed for lit draws: the traced directional
# light alone, and with a point and a spot light.
LIGHT_SETS = [(3,), (3, 1, 2)]
# Material sources: Direct3D's defaults, and every source from the vertex
# colour (the game's vertex-coloured models).
SOURCE_SETS = [{}, {RS["DIFFUSEMATERIALSOURCE"]: 1, RS["AMBIENTMATERIALSOURCE"]: 1, RS["EMISSIVEMATERIALSOURCE"]: 1}]


def build_cases(stage_rows, state_rows):
    lines = []
    for n, (chain, state) in enumerate(itertools.product(chains(stage_rows), state_rows)):
        fvf, rs = state_settings(state)
        lit = rs[RS["LIGHTING"]] != 0
        for lights, sources in itertools.product(LIGHT_SETS if lit else [()], SOURCE_SETS if lit else [{}]):
            tokens = ["name=c%d" % len(lines), "fvf=%x" % fvf]
            tokens += ["rs=%x:%x" % (k, v) for k, v in sorted(merged(rs, sources).items())]
            for stage, (states, kind) in enumerate(chain):
                tokens += ["ts=%x:%x:%x" % (stage, k, v) for k, v in sorted(states.items())]
                tokens.append("tex=%x:%x" % (stage, kind))
            tokens += ["light=%x:%x" % (slot, t) for slot, t in enumerate(lights)]
            lines.append(" ".join(tokens))
    return lines


def operation_cases():
    """Beyond the trace: every texture operation (as stage 1 colour and
    alpha, with the complement / alpha-replicate modifiers, ARG0 and the
    TEMP result), every fog mode and alpha test, a render target, a
    big-endian host and the generated coordinate kinds, so that the whole
    set the stage plans can produce is compiled too."""
    lines = []
    for op in range(2, 27):
        tokens = ["name=op%d" % op, "fvf=252", "rs=89:1", "rs=1d:1", "light=0:3", "light=1:1",
                  "ts=0:1:4", "ts=0:2:2", "ts=0:3:0", "ts=0:4:4", "ts=0:5:2", "ts=0:6:0", "tex=0:1", "tex=1:1",
                  "ts=1:1:%x" % op, "ts=1:2:12", "ts=1:3:21", "ts=1:4:%x" % op, "ts=1:5:2", "ts=1:6:3",
                  "ts=1:1a:4", "ts=1:1b:0", "ts=1:b:1"]
        if op == 26:
            tokens += ["ts=1:1c:5", "ts=2:1:4", "ts=2:2:5", "ts=2:3:1", "ts=2:4:3", "ts=2:5:2", "ts=2:6:5"]
        lines.append(" ".join(tokens))
    for fog in (1, 2, 3):
        for func in range(1, 9):
            lines.append("name=fog%d-alpha%d fvf=112 rs=1c:1 rs=23:%x rs=f:1 rs=19:%x tex=0:1 light=0:3" % (fog, func, fog, func))
    lines.append("name=vertexfog fvf=142 rs=89:0 rs=1c:1 rs=8c:3 tex=0:1")
    lines.append("name=target fvf=1c4 rt=1 tex=0:1")
    lines.append("name=bigendian fvf=152 be=1 rs=8d:1 rs=91:1 light=0:3 tex=0:1")
    for tci in (0x10000, 0x20000, 0x30000):
        for flags in (0, 2, 3, 0x103, 0x104):
            lines.append("name=tci%x-%x fvf=112 light=0:3 tex=0:%d ts=0:b:%x ts=0:18:%x"
                         % (tci, flags, 2 if flags & 0xff == 3 else 1, tci, flags))
    lines.append("name=set3 fvf=10102 rs=89:0 tex=0:2 ts=0:18:0")
    lines.append("name=nonlocal fvf=112 rs=8e:0 rs=1d:1 light=0:2 tex=0:2 ts=0:b:30000 ts=0:18:3")
    return lines


def trace_paths():
    env = os.environ.get("LR2_RENDER_TRACES")
    return [p for p in env.split(";") if p] if env else [EXTRACT]


def run_cases(folder, programs=None):
    stage_rows, state_rows = read_traces(trace_paths())
    cases = build_cases(stage_rows, state_rows) + operation_cases()
    path = os.path.join(folder, "cases.txt")
    with open(path, "w") as f:
        f.write("\n".join(cases) + "\n")
    code, out = render_harness.build_and_run(SOURCES, DEFINES, args=["cases", path] + ([programs] if programs else []),
                                             workdir=folder)
    return stage_rows, state_rows, cases, code, out


def write_webgl_check(folder):
    """glsl-check.html: compiles and links every program in folder with WebGL
    1 (GLSL ES 1.00, the GLES 2 dialect); the page's title ends "ok" or
    "FAILED" and its body lists each program's result."""
    programs = []
    for name in sorted(os.listdir(folder)):
        if name.endswith(".vert"):
            stem = name[:-5]
            with open(os.path.join(folder, name)) as f:
                vertex = f.read()
            with open(os.path.join(folder, stem + ".frag")) as f:
                fragment = f.read()
            programs.append({"name": stem, "vertex": vertex, "fragment": fragment})
    page = """<!doctype html><meta charset="utf-8"><title>GLSL check</title>
<pre id="out">running</pre><script>
const programs = %s;
const gl = document.createElement("canvas").getContext("webgl");
const lines = [];
let failed = 0;
function compile(type, source) {
  const shader = gl.createShader(type);
  gl.shaderSource(shader, source);
  gl.compileShader(shader);
  return [shader, gl.getShaderParameter(shader, gl.COMPILE_STATUS) ? "" : gl.getShaderInfoLog(shader)];
}
if (!gl) { lines.push("no WebGL"); failed = 1; }
else for (const p of programs) {
  const [v, ve] = compile(gl.VERTEX_SHADER, p.vertex);
  const [f, fe] = compile(gl.FRAGMENT_SHADER, p.fragment);
  let le = "";
  if (!ve && !fe) {
    const program = gl.createProgram();
    gl.attachShader(program, v); gl.attachShader(program, f); gl.linkProgram(program);
    if (!gl.getProgramParameter(program, gl.LINK_STATUS)) le = gl.getProgramInfoLog(program) || "link failed";
  }
  const error = ve || fe || le;
  if (error) failed++;
  lines.push(p.name + (error ? " FAILED " + error : " ok"));
}
document.getElementById("out").textContent = lines.join("\\n");
document.title = "GLSL check: " + (programs.length - failed) + " of " + programs.length + (failed ? " FAILED" : " ok");
</script>""" % json.dumps(programs)
    path = os.path.join(folder, "glsl-check.html")
    with open(path, "w", encoding="utf-8") as f:
        f.write(page)
    return path, len(programs)


@unittest.skipUnless(render_harness.vc6_root(), "needs VC6 (MSVC6_ROOT)")
class RenderGlTest(unittest.TestCase):
    def test_unit(self):
        code, out = render_harness.build_and_run(SOURCES, DEFINES, args=["unit"])
        failures = [line for line in out.splitlines() if line.startswith("FAIL")]
        self.assertEqual(failures, [])
        self.assertEqual(code, 0, out)
        self.assertRegex(out, r"checks \d+ failures 0")

    def test_backend_calls(self):
        code, out = render_harness.build_and_run(BACKEND_SOURCES, BACKEND_DEFINES, [SDL_STUB])
        failures = [line for line in out.splitlines() if line.startswith("FAIL")]
        self.assertEqual(failures, [])
        self.assertEqual(code, 0, out)
        self.assertRegex(out, r"checks \d+ failures 0")

    def test_traced_draws(self):
        folder = tempfile.mkdtemp(prefix="lr2-render-gl-")
        programs = os.path.join(folder, "programs")
        os.makedirs(programs)
        stage_rows, state_rows, cases, code, out = run_cases(folder, programs)
        # The ten traced stage rows (docs/renderer-port.md 1.4).
        self.assertEqual(len(stage_rows), 10)
        self.assertGreater(len(state_rows), 30)
        self.assertEqual(code, 0, out[-2000:])
        summary = re.search(r"cases (\d+) programs (\d+) errors (\d+)", out)
        self.assertIsNotNone(summary)
        self.assertEqual(int(summary.group(1)), len(cases))
        self.assertEqual(int(summary.group(3)), 0)
        # Every case got a program (both shaders written).
        for line in out.splitlines():
            if line.startswith("case "):
                _, name, key, vertex, fragment = line.split()
                self.assertGreater(int(vertex), 0, name)
                self.assertGreater(int(fragment), 0, name)
        # Balanced braces and parentheses in every program.
        for name in os.listdir(programs):
            with open(os.path.join(programs, name)) as f:
                text = f.read()
            self.assertEqual(text.count("{"), text.count("}"), name)
            self.assertEqual(text.count("("), text.count(")"), name)
            self.assertIn("void main()", text)


def main():
    if len(sys.argv) >= 3 and sys.argv[1] == "--programs":
        folder = os.path.abspath(sys.argv[2])
        os.makedirs(folder, exist_ok=True)
        stage_rows, state_rows, cases, code, out = run_cases(folder, folder)
        print("stage rows %d, draw-state rows %d, cases %d" % (len(stage_rows), len(state_rows), len(cases)))
        print(out.splitlines()[-1])
        path, count = write_webgl_check(folder)
        print("%d programs; WebGL check page: %s" % (count, path))
        return code
    unittest.main()


if __name__ == "__main__":
    sys.exit(main())
