"""The host layer's own Direct3D 8 records and constants
(platform/host/hostrendertypes.h, LR2_HOST_RENDER_OWN_TYPES) against the
DirectX 8 SDK: same sizes, offsets and values (docs/renderer-port.md)."""
import os
import re
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import render_harness  # noqa: E402

HEADER = os.path.join(render_harness.ROOT, "LEGO Racers 2", "include", "platform", "host", "hostrendertypes.h")
CHECK = os.path.join(render_harness.ROOT, "tests", "render", "d3dtypes_check.cpp")


def constant_names():
    with open(HEADER, encoding="utf-8") as f:
        text = f.read()
    own = text[text.index("#else", text.index("#if !LR2_HOST_RENDER_OWN_TYPES")):]
    names = re.findall(r"^#define ((?:D3D|MAX_DEVICE)\w*) ", own, re.M)
    names += re.findall(r"^\t(D3D\w+) = ", own, re.M)
    return names


@unittest.skipUnless(render_harness.vc6_root() and render_harness.directx_include(),
                     "needs VC6 (MSVC6_ROOT) and the DirectX 8 SDK configuration (LR2_DIRECTX8_CONFIG)")
class RenderTypesTest(unittest.TestCase):
    def test_names_found(self):
        names = constant_names()
        self.assertGreater(len(names), 600)
        for name in ("D3DRS_ZENABLE", "D3DTOP_LERP", "D3DFMT_DXT5", "D3DERR_INVALIDCALL", "D3DFVF_XYZRHW",
                     "D3DPTEXTURECAPS_CUBEMAP", "D3DX_FILTER_BOX"):
            self.assertIn(name, names)

    def test_same_as_sdk(self):
        work = tempfile.mkdtemp(prefix="lr2-d3dtypes-")
        with open(os.path.join(work, "d3dtypes_names.inc"), "w") as f:
            for name in constant_names():
                f.write("\tCHECK_CONSTANT(%s)\n" % name)
        outputs = []
        for own in (0, 1):
            folder = os.path.join(work, "own%d" % own)
            os.makedirs(folder)
            includes = [work] + ([] if own else [render_harness.directx_include()])
            defines = ["LR2_HOST_RENDER_OWN_TYPES=%d" % own] + (["LR2_HOST_RENDER_D3D8=0"] if own else [])
            code, out = render_harness.build_and_run([CHECK], defines, includes, workdir=folder)
            self.assertEqual(code, 0)
            outputs.append(out.splitlines())
        sdk, own = outputs
        self.assertGreater(len(sdk), 600)
        self.assertEqual(len(sdk), len(own))
        for a, b in zip(sdk, own):
            self.assertEqual(a, b)


if __name__ == "__main__":
    unittest.main()
