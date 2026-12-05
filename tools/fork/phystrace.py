"""Physics tracer (fork tool, not retail): attach to a running LEGO Racers 2,
retail or rebuild, as a debugger, break at given code addresses and dump the
car (ECX) with its racer and wheels at every hit, for a step-by-step
comparison of the two games (docs/wip/matching.md, "Handling").

    python tools/fork/phystrace.py --image EXE --out FILE --frame ADDR --bp ADDR [--bp ...]
        [--player-only] [--wheel-bps I,J] [--phys-bps I] [--raw-bps I --frame-lo N --frame-hi M --lazy]
        [--launch "/windowed /width 640 /height 480" --keys KEYFILE --kbd-entry A --kbd-exit A,B]
        [--inject-control RETAILTRACE] [--inject-catchup RETAILTRACE --inject-map 0:0,2:4]
        [--ai-dump [--ai-base OFF]] [--side-glob ADDR:SIZE] [--kill-at SECONDS]

--frame is the address of g_simulationScheduler.m_frame (retail 0x006ff530;
the rebuild's from its map, symbol + 0x10): the physics runs 30 fixed steps
a second, so step N of both games can be compared bit for bit. Breakpoint
kinds: a plain --bp has the car in ECX (UpdateLegoCar 0x00442730,
ApplyLegoCarForces 0x00442f20, MoveLegoCar 0x004431a0,
IntegrateFoyerModelRenderMotion 0x004bcf10); --wheel-bps the wheel in ECX
(MoveCarWheel 0x0044b3d0, CarWheel::UpdateSpin 0x0044c750); --phys-bps a
wheel's physical state (TakeCarWheelContact 0x0044bf50, the contact pointer
in the first stack argument is dumped too); --raw-bps anything else (ECX
block, first argument, the stack), recorded only in the --frame-lo..hi
range (--lazy also arms them only there: they slow the game). Retail runs
windowed (/windowed works in retail); with --launch and --keys it is started
through Explorer like quick_test and the key script is written into its
DirectInput keyboard buffer at the end of KeyboardInputDevice::ReadState
(entry 0x004ec590, exits 0x004ec5e9,0x004ec618; buffer at +0xbc), so no
focus or SendInput is needed. --inject-control writes the player's control
word (racer +0xb0) of every step of a retail trace into the rebuild, so both
cars get the same inputs per step whatever the load times.
"""
import argparse
import ctypes
import os
import struct
import subprocess
import sys
import time
from ctypes import wintypes

k = ctypes.WinDLL("kernel32", use_last_error=True)
k.OpenProcess.restype = wintypes.HANDLE
k.OpenThread.restype = wintypes.HANDLE
k.ReadProcessMemory.argtypes = [wintypes.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t,
                                ctypes.POINTER(ctypes.c_size_t)]
k.WriteProcessMemory.argtypes = [wintypes.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t,
                                 ctypes.POINTER(ctypes.c_size_t)]
k.FlushInstructionCache.argtypes = [wintypes.HANDLE, ctypes.c_void_p, ctypes.c_size_t]
k.Wow64GetThreadContext.argtypes = [wintypes.HANDLE, ctypes.c_void_p]
k.Wow64SetThreadContext.argtypes = [wintypes.HANDLE, ctypes.c_void_p]
k.QueryFullProcessImageNameW.argtypes = [wintypes.HANDLE, wintypes.DWORD, ctypes.c_wchar_p,
                                         ctypes.POINTER(wintypes.DWORD)]
k.CloseHandle.argtypes = [wintypes.HANDLE]
k.TerminateProcess.argtypes = [wintypes.HANDLE, wintypes.UINT]

CTX_SIZE = 0x2cc
CC = bytes([0xcc])
CTX_FLAGS = 0x1000f
O_EDI, O_ESI, O_EBX, O_EDX, O_ECX, O_EAX, O_EBP, O_EIP, O_EFL, O_ESP = 0x9c, 0xa0, 0xa4, 0xa8, 0xac, 0xb0, 0xb4, 0xb8, 0xc0, 0xc4


def read(h, addr, size):
    buf = ctypes.create_string_buffer(size)
    n = ctypes.c_size_t()
    if not k.ReadProcessMemory(h, ctypes.c_void_p(addr), buf, size, ctypes.byref(n)) or n.value != size:
        return None
    return buf.raw


def write(h, addr, data):
    n = ctypes.c_size_t()
    ok = k.WriteProcessMemory(h, ctypes.c_void_p(addr), data, len(data), ctypes.byref(n))
    k.FlushInstructionCache(h, ctypes.c_void_p(addr), len(data))
    return ok


def image_of(pid):
    h = k.OpenProcess(0x1000, False, pid)
    if not h:
        return ""
    buf = ctypes.create_unicode_buffer(1024)
    size = wintypes.DWORD(1024)
    ok = k.QueryFullProcessImageNameW(h, 0, buf, ctypes.byref(size))
    k.CloseHandle(h)
    return buf.value if ok else ""


def pids():
    out = subprocess.run(["tasklist", "/FI", "IMAGENAME eq LEGO Racers 2.exe", "/FO", "CSV", "/NH"],
                         capture_output=True, text=True).stdout
    res = []
    for line in out.splitlines():
        f = [x.strip('"') for x in line.split('","')]
        if len(f) > 1 and f[1].isdigit():
            res.append(int(f[1]))
    return res


HDR = 4 + 4 + 8 + 4 + 32 + 32
CAR, RAC, WHL = 0x2d0, 0x200, 0x2c8
REC = HDR + CAR + RAC + 4 * WHL


def records(path):
    data = open(path, "rb").read()
    off = 0
    while off + REC <= len(data):
        assert data[off:off + 4] == b"REC1", off
        bp, t, frame = struct.unpack_from("<IdI", data, off + 4)
        regs = struct.unpack_from("<8I", data, off + 20)
        stack = struct.unpack_from("<8I", data, off + 52)
        car = data[off + HDR:off + HDR + CAR]
        racer = data[off + HDR + CAR:off + HDR + CAR + RAC]
        wheels = [data[off + HDR + CAR + RAC + i * WHL: off + HDR + CAR + RAC + (i + 1) * WHL] for i in range(4)]
        yield dict(bp=bp, t=t, frame=frame, regs=regs, stack=stack, car=car, racer=racer, wheels=wheels)
        off += REC



def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--image", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--bp", action="append", default=[])
    ap.add_argument("--frame", required=True)
    ap.add_argument("--seconds", type=float, default=300)
    ap.add_argument("--wait", type=float, default=120)
    ap.add_argument("--player-only", action="store_true")
    ap.add_argument("--car", type=int, default=0, help="with --player-only: the racer (+0x58) to record instead of the player")
    ap.add_argument("--ai-dump", action="store_true")
    ap.add_argument("--inject-control", default=None, help="retail trace: write its player racer+0xb0 control word per frame at bp 0")
    ap.add_argument("--inject-size", type=lambda x: int(x, 0), default=4, help="bytes of the control block from racer+0xb0 (8 also copies +0xb4)")
    ap.add_argument("--inject-racer-bps", type=lambda x: [int(i) for i in x.split(",")], default=[],
                    help="indexes of --bp whose ECX is a racer: inject the player's control there too (before the racer update reads it)")
    ap.add_argument("--ai-base", type=lambda x: int(x, 16), default=0)
    ap.add_argument("--lazy", action="store_true", help="arm raw bps only within the frame range (after race frame 0)")
    ap.add_argument("--lazy-all", action="store_true", help="--lazy for every breakpoint but the first (records only in the frame range)")
    ap.add_argument("--inject-map", type=lambda x: dict(tuple(int(v) for v in kv.split(":")) for kv in x.split(",")), default=None)
    ap.add_argument("--inject-catchup", default=None, help="retail probe trace: write its racer+0x128 per (frame, bp, axis)")
    ap.add_argument("--side-glob", type=lambda x: tuple(int(v, 16) for v in x.split(":")), default=None)
    ap.add_argument("--glob-ptr", type=lambda x: int(x, 16), default=0)
    ap.add_argument("--glob-off", type=lambda x: int(x, 16), default=0)
    ap.add_argument("--glob-last", type=lambda x: int(x, 16), default=0, help="with --glob-ptr: dump the count at --glob-off, then record count-1 of this size from the start")
    ap.add_argument("--raw-arg3", action="store_true", help="raw records: dump the third stack argument instead of the ECX block's three vertices")
    ap.add_argument("--raw-fpu", action="store_true", help="raw records: dump the x87 state (FLOATING_SAVE_AREA, registers in ST order from +0x1c) instead of the vertices")
    ap.add_argument("--raw-deref", type=lambda x: int(x, 16), default=None,
                    help="raw records: dump the object whose physical state (object + 0x58) ECX + OFF points to, in place of the second argument's block")
    ap.add_argument("--raw-deref-arg1", type=lambda x: int(x, 16), default=None,
                    help="as --raw-deref, but the pointer is at (first stack argument) + OFF, e.g. a contact's body")
    ap.add_argument("--raw-deref-sub", type=lambda x: int(x, 16), default=0x58,
                    help="with --raw-deref*: bytes to step back from the pointer before dumping (default 0x58, a physical state's owner)")
    ap.add_argument("--raw-bps", type=lambda x: [int(i) for i in x.split(",")], default=[])
    ap.add_argument("--frame-lo", type=int, default=0)
    ap.add_argument("--frame-hi", type=int, default=0)
    ap.add_argument("--phys-bps", type=lambda x: [int(i) for i in x.split(",")], default=[],
                    help="indexes of --bp whose ECX is a wheel's physical state (wheel + 0x58)")
    ap.add_argument("--wheel-bps", type=lambda x: [int(i) for i in x.split(",")], default=[],
                    help="indexes of --bp whose ECX is a wheel (parent car at +0x40)")
    ap.add_argument("--launch", default=None)
    ap.add_argument("--keys")
    ap.add_argument("--kbd-entry")
    ap.add_argument("--kbd-exit", default="")
    ap.add_argument("--kbd-offset", default="0xbc")
    ap.add_argument("--tools", default=os.path.dirname(os.path.abspath(__file__)))
    ap.add_argument("--kill-at", type=float, default=0)
    ap.add_argument("--racer-dump-bps", type=lambda x: [int(i) for i in x.split(",")], default=[],
                    help="indexes of --bp whose ECX is a walking boss racer (LegoMechRacer/LegoBergRacer): dump the racer, its body (+0x1f4) and AI")
    ap.add_argument("--poke", action="append", default=[],
                    help="BP:PTR:OFF=VAL[,OFF=VAL]: at code address BP write the 32-bit values at *PTR + OFF (all hex), e.g. retail's session at PrepareSecondarySessionPlayers")
    a = ap.parse_args()
    image = os.path.normcase(os.path.abspath(a.image))
    before = set(pids())
    t0 = time.time()
    key_events = []
    if a.keys:
        sys.path.insert(0, a.tools)
        import keyscript
        key_events = keyscript.parse(open(a.keys).read())
    if a.launch is not None:
        sys.path.insert(0, a.tools)
        import quick_test
        tmp = os.path.join(os.path.dirname(os.path.abspath(a.out)), "rtemp")
        os.makedirs(tmp, exist_ok=True)
        quick_test.launch(tmp, a.launch, a.image)
    pid = None
    while pid is None and time.time() - t0 < a.wait:
        for p in pids():
            if p not in before and os.path.normcase(image_of(p)) == image:
                pid = p
        time.sleep(0.05)
    if pid is None:
        sys.exit("no new process of %s" % image)
    if not a.keys:
        time.sleep(2.0)
    print("pid %d after %.1f s" % (pid, time.time() - t0), flush=True)
    if not k.DebugActiveProcess(pid):
        sys.exit("attach failed %d" % ctypes.get_last_error())
    k.DebugSetProcessKillOnExit(False)
    h = k.OpenProcess(0x1F0FFF, False, pid)
    dump_bps = [int(x, 16) for x in a.bp]
    kbd_entry = int(a.kbd_entry, 16) if a.kbd_entry else None
    kbd_exits = [int(x, 16) for x in a.kbd_exit.split(",") if x]
    kbd_off = int(a.kbd_offset, 16)
    pokes = {}
    for spec in a.poke:
        bp_s, ptr_s, vals = spec.split(":")
        pokes[int(bp_s, 16)] = (int(ptr_s, 16), [tuple(int(v, 16) for v in kv.split("=")) for kv in vals.split(",")])
    all_bps = dump_bps + ([kbd_entry] if kbd_entry else []) + kbd_exits + list(pokes)
    frame_addr = int(a.frame, 16)
    orig = {b: read(h, b, 1) for b in all_bps}
    armed = False
    out = open(a.out, "wb")
    side = open(a.out + ".side", "wb") if a.side_glob else None
    last_side = [None]
    inject = None
    injected = [0]
    control = None
    if a.inject_control:
        _records2 = records
        control = {}
        started2 = False
        for r in _records2(a.inject_control):
            if r["bp"] != 0 or struct.unpack_from("<i", r["racer"], 0x58)[0] != 0:
                continue
            if not started2:
                started2 = r["frame"] == 0
                if not started2:
                    continue
            control.setdefault(r["frame"], r["racer"][0xb0:0xb0 + a.inject_size])
        print("control entries %d" % len(control), flush=True)
    if a.inject_catchup:
        _records = records
        inject = {}
        started = False
        for r in _records(a.inject_catchup):
            if not started:
                started = r["bp"] == 0 and r["frame"] == 0
                if not started:
                    continue
            bpi = r["bp"]
            if a.inject_map:
                if bpi not in a.inject_map:
                    continue
                bpi = a.inject_map[bpi]
            ax = struct.unpack_from("<I", r["car"], 0x238)[0] if bpi in a.wheel_bps + a.phys_bps else 0
            inject.setdefault((r["frame"], bpi, ax), r["racer"][0x128:0x12c])
        print("inject entries %d" % len(inject), flush=True)
    event = ctypes.create_string_buffer(256)
    stepping = {}
    start = time.time()
    hits = allhits = kreads = 0
    r58s = set()
    cws = set()
    perbp = {}
    regs_last = [None]
    race_started = [False]
    if a.lazy_all:
        a.lazy = True
        lazy = set(dump_bps[1:])
    else:
        lazy = set(dump_bps[i] for i in a.raw_bps) if a.lazy else set()
    lazy_on = [False]
    seen_zero = [False]
    nextp = time.time()
    kbd_state = {}  # tid -> key state address
    held = {}  # code -> True while down; pending releases kept until a read saw the press
    seen = set()
    pending_up = set()
    print("attached to %d" % pid, flush=True)

    def esiracer():
        try:
            th2 = None
            esi = regs_last[0][6]
            car = struct.unpack("<I", read(h, esi + 0x58, 4) or bytes(4))[0]
            rac = struct.unpack("<I", read(h, car + 0x1bc, 4) or bytes(4))[0] if car else 0
            return (read(h, rac, 0x200) if rac else None) or bytes(0x200)
        except Exception:
            return bytes(0x200)

    def derefblk(base, off=None):
        p = struct.unpack("<I", read(h, base + (a.raw_deref if off is None else off), 4) or bytes(4))[0]
        return (read(h, p - a.raw_deref_sub, 0x2c8) if 0x10000 + a.raw_deref_sub < p < 0x80000000 else None) or bytes(0x2c8)

    def globblk():
        p = struct.unpack("<I", read(h, a.glob_ptr, 4) or bytes(4))[0]
        if p and a.glob_last:
            count = struct.unpack("<I", read(h, p + a.glob_off, 4) or bytes(4))[0]
            rec = (read(h, p + (count - 1) * a.glob_last, a.glob_last) if 0 < count < 0x1000 else None) or bytes(a.glob_last)
            return (struct.pack("<I", count) + rec + bytes(0x2c8))[:0x2c8]
        return (read(h, p + a.glob_off, 0x2c8) if p else None) or bytes(0x2c8)
    try:
        while time.time() - start < a.seconds:
            el = time.time() - t0
            if time.time() >= nextp:
                nextp = time.time() + 10
                print("%.0f s: hits %d all %d kreads %d cw %s r58 %s held %s" % (el, hits, allhits, kreads, sorted("%x" % c for c in cws),
                      sorted(r58s, key=str), sorted(held)), flush=True)
            while key_events and el >= key_events[0][0]:
                _, kc, down = key_events.pop(0)
                if down:
                    held[kc] = True
                    seen.discard(kc)
                    pending_up.discard(kc)
                elif kc in seen:
                    held.pop(kc, None)
                else:
                    pending_up.add(kc)
                print("key %.2f %x %d" % (el, kc, down), flush=True)
            if a.kill_at and el >= a.kill_at:
                k.TerminateProcess(h, 0)
                a.kill_at = 0
            if not k.WaitForDebugEvent(event, 5):
                continue
            code, epid, tid = struct.unpack_from("<III", event, 0)
            status = 0x00010002
            if code == 1:
                exc, flags, _, addr = struct.unpack_from("<IIQQ", event, 16)
                if exc in (0x80000003, 0x4000001F) and (addr in orig or not armed):
                    if not armed and addr not in orig:
                        for b in all_bps:
                            if b not in lazy:
                                write(h, b, CC)
                        armed = True
                    else:
                        th = k.OpenThread(0x1FFFFF, False, tid)
                        ctx = ctypes.create_string_buffer(CTX_SIZE)
                        struct.pack_into("<I", ctx, 0, CTX_FLAGS)
                        k.Wow64GetThreadContext(th, ctx)
                        if addr in dump_bps:
                            cws.add(struct.unpack_from("<I", ctx, 0x1c)[0] & 0xffff)
                        regs = [struct.unpack_from("<I", ctx, o)[0] for o in
                                (O_EAX, O_ECX, O_EDX, O_EBX, O_ESP, O_EBP, O_ESI, O_EDI)]
                        regs_last[0] = regs
                        if addr in pokes:
                            ptr_a, vals = pokes[addr]
                            base = struct.unpack("<I", read(h, ptr_a, 4) or bytes(4))[0]
                            for off_v, val in vals:
                                write(h, base + off_v, struct.pack("<I", val))
                            print("poke %x: %x %s" % (addr, base, vals), flush=True)
                        elif addr == kbd_entry:
                            kbd_state[tid] = regs[1] + kbd_off
                        elif addr in kbd_exits:
                            st = kbd_state.get(tid)
                            if st and held:
                                buf = bytearray(read(h, st, 256) or bytes(256))
                                for kc in held:
                                    buf[kc] |= 0x80
                                write(h, st, bytes(buf))
                                for kc in list(held):
                                    seen.add(kc)
                                    if kc in pending_up:
                                        pending_up.discard(kc)
                                        held.pop(kc, None)
                            kreads += 1
                        else:
                            allhits += 1
                            perbp[addr] = perbp.get(addr, 0) + 1
                            stack = read(h, regs[4], 32) or b"\0" * 32
                            fr = read(h, frame_addr, 4)
                            frame = struct.unpack("<I", fr)[0] if fr else 0
                            if control is not None and dump_bps.index(addr) in a.inject_racer_bps and race_started[0]:
                                r58v = read(h, regs[1] + 0x58, 4)
                                if r58v is not None and struct.unpack("<i", r58v)[0] == 0 and frame in control:
                                    write(h, regs[1] + 0xb0, control[frame])
                                    injected[0] += 1
                            if lazy and addr == dump_bps[0]:
                                want = a.frame_lo - 1 <= frame <= a.frame_hi and seen_zero[0]
                                if frame == 0:
                                    seen_zero[0] = True
                                if want != lazy_on[0]:
                                    lazy_on[0] = want
                                    for b in lazy:
                                        write(h, b, CC if want else orig[b])
                            if dump_bps.index(addr) in a.raw_bps:
                                if a.frame_lo <= frame <= a.frame_hi:
                                    blk = read(h, regs[1], 0x2d0) or bytes(0x2d0)
                                    arg1 = struct.unpack_from("<I", read(h, regs[4], 8) or bytes(8), 4)[0]
                                    a1 = (read(h, arg1, 0x2c8) if 0x10000 < arg1 < 0x80000000 else None) or bytes(0x2c8)
                                    arg2 = struct.unpack_from("<I", read(h, regs[4], 12) or bytes(12), 8)[0]
                                    a2 = (read(h, arg2, 0x2c8) if 0x10000 < arg2 < 0x80000000 else None) or bytes(0x2c8)
                                    verts = b""
                                    arg3 = struct.unpack_from("<I", read(h, regs[4], 16) or bytes(16), 12)[0]
                                    a3 = (read(h, arg3, 0x2c8) if 0x10000 < arg3 < 0x80000000 else None) or bytes(0x2c8)
                                    for vi in range(3):
                                        vp = struct.unpack_from("<I", blk, 4 * vi)[0]
                                        verts += (read(h, vp, 12) if 0x10000 < vp < 0x80000000 else None) or bytes(12)
                                    out.write(b"REC1" + struct.pack("<IdI", dump_bps.index(addr), time.time() - start, frame)
                                              + struct.pack("<8I", *regs) + stack + blk + esiracer()
                                              + a1 + (read(h, regs[4], 0x2c8) or bytes(0x2c8))
                                              + (a3 if a.raw_arg3 else (ctx.raw[0x1c:0x1c + 0x70] + bytes(0x2c8 - 0x70)) if a.raw_fpu else verts + bytes(0x2c8 - 36)) + (globblk() if a.glob_ptr else derefblk(regs[1]) if a.raw_deref is not None else derefblk(arg1, a.raw_deref_arg1) if a.raw_deref_arg1 is not None else a2))
                                    hits += 1
                                pass
                            objaddr = regs[1] - (0x58 if dump_bps.index(addr) in a.phys_bps else 0)
                            cdata = None if dump_bps.index(addr) in a.raw_bps else read(h, objaddr, 0x2d0)
                            dump = cdata is not None
                            if a.lazy_all and dump_bps.index(addr) != 0 and not a.frame_lo <= frame <= a.frame_hi:
                                dump = False
                            rdata = None
                            pdata = None
                            if dump and dump_bps.index(addr) in a.wheel_bps + a.phys_bps:
                                parent = struct.unpack_from("<I", cdata, 0x40)[0]
                                pdata = read(h, parent, 0x2d0) if parent else None
                                if pdata is None:
                                    dump = False
                            walker = dump and dump_bps.index(addr) in a.racer_dump_bps
                            if dump:
                                racer = regs[1] if walker else struct.unpack_from("<I", pdata or cdata, 0x1bc)[0]
                                rdata = read(h, racer, 0x200) if racer else None
                                r58 = struct.unpack_from("<i", rdata, 0x58)[0] if rdata else None
                                r58s.add(r58)
                                if a.player_only and r58 != a.car:
                                    dump = False
                                if control is not None and r58 == 0 and pdata is None and dump_bps.index(addr) == 0                                         and race_started[0] and frame in control:
                                    write(h, racer + 0xb0, control[frame])
                                    rdata = read(h, racer, 0x200)
                                    injected[0] += 1
                                if r58 == 0 and dump_bps.index(addr) == 0 and frame == 0:
                                    race_started[0] = True
                                if inject is not None and r58 == 0:
                                    ax = struct.unpack_from("<I", cdata, 0x238)[0] if pdata is not None else 0
                                    key = (frame, dump_bps.index(addr), ax)
                                    val = inject.get(key)
                                    if val is not None:
                                        write(h, racer + 0x128, val)
                                        rdata = read(h, racer, 0x200)
                                        injected[0] += 1
                            if dump:
                                wdata = []
                                if pdata is not None:
                                    arg1 = struct.unpack_from("<I", read(h, regs[4], 8) or bytes(8), 4)[0]
                                    argblk = (read(h, arg1, 0x100) if 0x10000 < arg1 < 0x80000000 else None) or bytes(0x100)
                                    wdata = [pdata[:0x2c8], read(h, regs[4], 0x2c8) or bytes(0x2c8),
                                             argblk + bytes(0x2c8 - 0x100), bytes(0x2c8)]
                                if walker:
                                    # a walking boss racer: its body (+0x1f4) in two blocks, the racer's tail
                                    body = struct.unpack_from("<I", cdata, 0x1f4)[0]
                                    for off in (0, WHL):
                                        wdata.append((read(h, body + off, WHL) if body else None) or bytes(WHL))
                                    wdata.append(cdata[0x200:0x2d0] + bytes(WHL - 0xd0))
                                    wdata.append(bytes(WHL))
                                for i in range(4 if pdata is None and not walker else 0):
                                    w = struct.unpack_from("<I", cdata, 0x1c0 + 4 * i)[0]
                                    wdata.append((read(h, w, 0x2c8) if w else None) or b"\0" * 0x2c8)
                                if a.ai_dump and pdata is None and rdata is not None:
                                    aip = struct.unpack_from("<I", rdata, 0x8c)[0]
                                    wdata[3] = (read(h, aip + a.ai_base, 0x2c8) if aip else None) or bytes(0x2c8)
                                if a.side_glob and frame != last_side[0]:
                                    last_side[0] = frame
                                    ga, gs = a.side_glob
                                    side.write(struct.pack("<II", frame, gs) + (read(h, ga, gs) or bytes(gs)))
                                out.write(b"REC1" + struct.pack("<IdI", dump_bps.index(addr), time.time() - start, frame)
                                          + struct.pack("<8I", *regs) + stack + cdata + (rdata or b"\0" * 0x200)
                                          + b"".join(wdata))
                                hits += 1
                        write(h, addr, orig[addr])
                        struct.pack_into("<I", ctx, O_EIP, addr)
                        efl = struct.unpack_from("<I", ctx, O_EFL)[0]
                        struct.pack_into("<I", ctx, O_EFL, efl | 0x100)
                        k.Wow64SetThreadContext(th, ctx)
                        k.CloseHandle(th)
                        stepping[tid] = addr
                elif exc in (0x80000004, 0x4000001E) and tid in stepping:
                    sb = stepping.pop(tid)
                    if sb not in lazy or lazy_on[0]:
                        write(h, sb, CC)
                else:
                    print("exception %x at %x first=%d" % (exc, addr, struct.unpack_from("<I", event, 168)[0]),
                          flush=True)
                    status = 0x80010001
            elif code == 5:
                print("process exited", flush=True)
                k.ContinueDebugEvent(epid, tid, status)
                break
            k.ContinueDebugEvent(epid, tid, status)
    finally:
        try:
            for b in all_bps:
                write(h, b, orig[b])
            k.DebugActiveProcessStop(pid)
        except Exception:
            pass
        out.close()
        print("perbp " + " ".join("%x=%d" % kv for kv in sorted(perbp.items())), flush=True)
        print("hits %d injected %d" % (hits, injected[0]), flush=True)


if __name__ == "__main__":
    main()
