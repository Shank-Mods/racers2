"""The UDP stand-in for DirectPlay 8 (src/platform/host/hostnetworkudp.cpp,
docs/network-mode.md): tests/network/udpnet_test.cpp runs a host and two
joining peers in one process over 127.0.0.1 (find, join, player lists,
reliable and plain sends with and without loopback, order, a locked
session, leaving, the end of the session, starting again).

    python -m unittest tests.test_network_udp

Needs Visual Studio 2022 (Build Tools) with the x86 compiler and the
Windows 10/11 SDK (as tools/fork/build_modern.py). Skips itself without.
The sockets are bound to 127.0.0.1 only (no firewall question).
"""
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(Path(__file__).resolve().parent))

from test_input_sdl import toolchain  # noqa: E402  (Visual Studio 2022 x86)

HOST = ROOT / "LEGO Racers 2" / "src" / "platform" / "host"
SOURCES = [ROOT / "tests" / "network" / "udpnet_test.cpp", HOST / "hostnetworkudp.cpp", HOST / "hostwin32.cpp"]
DEFINES = ["NDEBUG", "WIN32", "_WINDOWS", "LR2_PORTABLE", "LR2_HOST_NETWORK_DPLAY=0", "_CRT_SECURE_NO_WARNINGS",
           "_WINSOCK_DEPRECATED_NO_WARNINGS"]


@unittest.skipUnless(sys.platform == "win32", "Windows only (the modern MSVC toolchain)")
class UdpNetworkTest(unittest.TestCase):
    def test_sessions(self):
        tools = toolchain()
        if tools is None:
            self.skipTest("needs Visual Studio 2022 Build Tools")
        bin_dir, env = tools
        work = Path(tempfile.mkdtemp(prefix="lr2-net-test-"))
        try:
            exe = work / "udpnet_test.exe"
            includes = [ROOT / "LEGO Racers 2" / "include", ROOT / "util"]
            command = [str(bin_dir / "cl.exe"), "/nologo", "/W1", "/MT", "/O2", "/EHsc", "/utf-8",
                       "/Zc:strictStrings-", "/permissive", "/wd4996", "/Fe" + str(exe), "/Fo" + str(work) + os.sep]
            command += ["/D" + d for d in DEFINES] + ["/I" + str(i) for i in includes] + [str(s) for s in SOURCES]
            command += ["/link", "ws2_32.lib", "winmm.lib", "shfolder.lib", "advapi32.lib", "user32.lib",
                        "shell32.lib", "ole32.lib", "/subsystem:console"]
            result = subprocess.run(command, cwd=work, env=env, capture_output=True, text=True, errors="replace")
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            run = subprocess.run([str(exe)], cwd=work, capture_output=True, text=True, errors="replace", timeout=120)
            failures = [line for line in run.stdout.splitlines() if line.startswith("FAIL")]
            self.assertEqual(failures, [], run.stdout)
            self.assertEqual(run.returncode, 0, run.stdout)
            self.assertIn("failures 0", run.stdout)
        finally:
            shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    unittest.main()
