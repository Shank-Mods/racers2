"""A stand-in for one game copy with the in-game test hooks, for
tests/test_parallel_regression.py (HookedRunnerTests).

    python hooked_standin.py TEMP_DIR KIND SECONDS SHOTS

Writes TEMP_DIR/test.log and TEMP_DIR/shots/*.bmp as the rebuild does with
/testlog test.log /capture shots SHOTS /exitafter SECONDS, without a window.
KIND: normal (ends itself at SECONDS, exit code 0), crash (logs a crash
event, exit code 0xC0000005), guard (writes lr2-unfinished.log and waits),
hang (logs the start line, then nothing).
"""
import os
import struct
import sys
import time


def write_bmp(path, colour, width=32, height=24):
    stride = (width * 3 + 3) & ~3
    # Two colours: a one-colour picture counts as blank.
    row = (bytes(colour) * (width // 2) + bytes(255 - c for c in colour) * (width - width // 2)
           + b"\0" * (stride - width * 3))
    header = struct.pack("<2sIHHI", b"BM", 54 + stride * height, 0, 0, 54)
    info = struct.pack("<IiiHHIIiiII", 40, width, height, 1, 24, 0, 0, 0, 0, 0, 0)
    with open(path, "wb") as f:
        f.write(header + info + row * height)


def main():
    temp, kind, seconds, shots = sys.argv[1], sys.argv[2], float(sys.argv[3]), sys.argv[4]
    shot_times = [float(t) for t in shots.split(",") if t]
    os.makedirs(os.path.join(temp, "shots"), exist_ok=True)
    log = open(os.path.join(temp, "test.log"), "w")

    def line(text):
        log.write(text + "\n")
        log.flush()

    started = time.time()
    line("t=0.00 event=start pid=%d exitafter=%.2f" % (os.getpid(), seconds))
    if kind == "hang":
        time.sleep(600)
    next_line = 0.5
    colours = [(200, 40, 40), (40, 200, 40), (40, 40, 200), (200, 200, 40)]
    while True:
        now = time.time() - started
        if kind == "crash" and now >= 1.0:
            line("t=%.2f event=crash code=0xc0000005 addr=0x00401234 access=read target=0x00000000 "
                 "stack=00401234,00402000" % now)
            log.close()
            # os._exit takes a C int, too small for 0xC0000005.
            import ctypes
            ctypes.WinDLL("kernel32").ExitProcess(ctypes.c_uint(0xC0000005))
        if kind == "guard" and now >= 1.0:
            with open(os.path.join(temp, "lr2-unfinished.log"), "w") as f:
                f.write("Unfinished post-menu controller function at original VA 0x00412345\nstack: 00401000\n")
            line("t=%.2f event=guard addr=0x00412345" % now)
            time.sleep(600)
        while shot_times and now >= shot_times[0]:
            when = shot_times.pop(0)
            path = os.path.join(temp, "shots", "shot-%07.2fs.bmp" % when)
            write_bmp(path, colours[int(when) % len(colours)])
            line('t=%.2f event=capture file="%s" size=32x24' % (now, path))
        if now >= next_line:
            next_line += 0.5
            line("t=%.2f real=%.2f fps=60.0 gc=4 race=2 lap=1 laps=2 place=3 scenes=30/30 device=ok" % (now, now))
        if now >= seconds:
            path = os.path.join(temp, "shots", "end.bmp")
            write_bmp(path, (90, 90, 90))
            line('t=%.2f event=capture file="%s" size=32x24' % (now, path))
            line("t=%.2f event=exit reason=exitafter" % now)
            log.close()
            os._exit(0)
        time.sleep(0.05)


if __name__ == "__main__":
    main()
