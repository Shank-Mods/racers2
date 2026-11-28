"""Attach to the running rebuilt game and record where it crashes.

    python tools/fork/catch_crash.py [seconds]

Start the game first (tools/fork/run_game.ps1 -WaitSeconds 1), then run this
at once. It attaches as a debugger, waits up to the given number of seconds
(default 90) and, on the first access violation inside the game executable,
writes %TEMP%/lr2-crash.log in the guard log's format: a heading line, the
registers, and a "stack:" line of code addresses for resolve_stack.py. The
game is then stopped. Needs a 64-bit Python; the game runs under WOW64.
"""
import ctypes
import os
import struct
import sys
import time
from ctypes import wintypes

kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
kernel32.OpenThread.restype = wintypes.HANDLE
kernel32.OpenProcess.restype = wintypes.HANDLE

EXCEPTION_DEBUG_EVENT = 1
EXIT_PROCESS_DEBUG_EVENT = 5
DBG_CONTINUE = 0x00010002
DBG_EXCEPTION_NOT_HANDLED = 0x80010001
ACCESS_VIOLATION = 0xC0000005
CODE_START, CODE_END = 0x00401000, 0x00600000
WOW64_CONTEXT_FULL = 0x10003
WOW64_CONTEXT_SIZE = 0x2CC
REGISTERS_OFFSET = 0x9C  # Edi, Esi, Ebx, Edx, Ecx, Eax, Ebp, Eip, SegCs, EFlags, Esp


def find_game():
    import subprocess

    output = subprocess.run(
        ["tasklist", "/FI", "IMAGENAME eq LEGO Racers 2.exe", "/FO", "CSV", "/NH"],
        capture_output=True,
        text=True,
    ).stdout
    for line in output.splitlines():
        fields = [field.strip('"') for field in line.split('","')]
        if len(fields) > 1 and fields[1].isdigit():
            return int(fields[1])
    return None


def read(process, address, size):
    buffer = ctypes.create_string_buffer(size)
    done = ctypes.c_size_t()
    if not kernel32.ReadProcessMemory(process, ctypes.c_void_p(address), buffer, size, ctypes.byref(done)):
        return b""
    return buffer.raw[: done.value]


def main():
    seconds = float(sys.argv[1]) if len(sys.argv) > 1 else 90.0
    deadline = time.time() + 20
    pid = find_game()
    while pid is None and time.time() < deadline:
        time.sleep(0.2)
        pid = find_game()
    if pid is None:
        print("game not running")
        return 1
    if not kernel32.DebugActiveProcess(pid):
        print("attach failed: %d" % ctypes.get_last_error())
        return 1
    kernel32.DebugSetProcessKillOnExit(False)
    process = kernel32.OpenProcess(0x1F0FFF, False, pid)
    print("attached to %d" % pid)
    log = os.path.join(os.environ.get("TEMP", "."), "lr2-crash.log")
    event = ctypes.create_string_buffer(256)
    end = time.time() + seconds
    while time.time() < end:
        if not kernel32.WaitForDebugEvent(event, 500):
            continue
        code, event_pid, tid = struct.unpack_from("<III", event, 0)
        status = DBG_CONTINUE
        if code == EXCEPTION_DEBUG_EVENT:
            exception, _, _, address = struct.unpack_from("<IIQQ", event, 16)
            first_chance = struct.unpack_from("<I", event, 168)[0]
            info = struct.unpack_from("<QQ", event, 48)
            if exception == ACCESS_VIOLATION and CODE_START <= address < CODE_END:
                thread = kernel32.OpenThread(0x1FFFFF, False, tid)
                context = ctypes.create_string_buffer(WOW64_CONTEXT_SIZE)
                struct.pack_into("<I", context, 0, WOW64_CONTEXT_FULL)
                kernel32.Wow64GetThreadContext(thread, context)
                names = ["edi", "esi", "ebx", "edx", "ecx", "eax", "ebp", "eip", "cs", "eflags", "esp"]
                values = struct.unpack_from("<11I", context, REGISTERS_OFFSET)
                registers = dict(zip(names, values))
                stack = read(process, registers["esp"], 0x400)
                words = [struct.unpack_from("<I", stack, i)[0] for i in range(0, len(stack) - 3, 4)]
                trail = [registers["eip"]] + [w for w in words if CODE_START <= w < CODE_END]
                with open(log, "w") as f:
                    f.write(
                        "Access violation (%s 0x%08x, first chance %d) at 0x%08x\n"
                        % ("write" if info[0] else "read", info[1], first_chance, address)
                    )
                    f.write(" ".join("%s=%08x" % (n, registers[n]) for n in names if n not in ("cs", "eflags")) + "\n")
                    f.write("stack: " + " ".join("%08x" % w for w in trail[:40]) + "\n")
                print("crash recorded in %s" % log)
                kernel32.TerminateProcess(process, 1)
                kernel32.ContinueDebugEvent(event_pid, tid, DBG_CONTINUE)
                return 0
            if exception not in (0x80000003, 0x4000001F):
                status = DBG_EXCEPTION_NOT_HANDLED
        elif code == EXIT_PROCESS_DEBUG_EVENT:
            print("game exited without a crash in its code")
            return 0
        kernel32.ContinueDebugEvent(event_pid, tid, status)
    kernel32.DebugActiveProcessStop(pid)
    print("no crash within %d seconds" % seconds)
    return 0


if __name__ == "__main__":
    sys.exit(main())
