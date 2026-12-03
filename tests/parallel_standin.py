"""A stand-in for one game copy in tests/test_parallel_regression.py.

    python parallel_standin.py [--x X] [--y Y] [--crash-after S] [--exit-after S] [--active-only]

Opens a 320 x 240 window at X, Y whose colour changes five times a second
(so screenshots differ), until killed. --crash-after starts a thread at an
unmapped address after S seconds (an access violation nothing handles, as
a crashing game); --exit-after ends the process with code 3 after S
seconds. --active-only draws only while its window is the active window,
as the game does (DisplayRenderer::BeginScene): until then it stays black.
The tests freeze it from outside (created suspended, or suspended
once its window is up) to stand for a copy held by a debug event.
"""
import argparse
import ctypes
import os
import tkinter


def crash():
    kernel32 = ctypes.WinDLL("kernel32")
    kernel32.CreateThread.restype = ctypes.c_void_p
    kernel32.CreateThread.argtypes = [ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p, ctypes.c_void_p,
                                      ctypes.c_uint32, ctypes.c_void_p]
    kernel32.CreateThread(None, 0, ctypes.c_void_p(0x10), None, 0, None)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--x", type=int, default=50)
    parser.add_argument("--y", type=int, default=50)
    parser.add_argument("--crash-after", type=float)
    parser.add_argument("--exit-after", type=float)
    parser.add_argument("--active-only", action="store_true")
    args = parser.parse_args()
    root = tkinter.Tk()
    root.title("lr2 parallel stand-in")
    root.geometry("320x240+%d+%d" % (args.x, args.y))
    canvas = tkinter.Canvas(root, width=320, height=240, highlightthickness=0, background="#000000")
    canvas.pack()
    # Seven colours at five frames a second: a period of 1.4 s, so shots a whole
    # number of seconds apart (the tests take them at 1, 3 and 5 s) still differ.
    colours = ["#c03030", "#30c030", "#3030c0", "#c0c030", "#30c0c0", "#c030c0", "#808080"]
    state = {"frame": 0}

    user32 = ctypes.WinDLL("user32")
    user32.GetForegroundWindow.restype = ctypes.c_void_p

    def paint():
        if args.active_only and user32.GetForegroundWindow() != int(root.wm_frame(), 16):
            root.after(50, paint)
            return
        state["frame"] += 1
        canvas.configure(background=colours[state["frame"] % len(colours)])
        canvas.delete("all")
        canvas.create_text(160, 120, text=str(state["frame"]), fill="white", font=("Arial", 48))
        root.after(200, paint)

    paint()
    if args.crash_after is not None:
        root.after(int(args.crash_after * 1000), crash)
    if args.exit_after is not None:
        root.after(int(args.exit_after * 1000), lambda: os._exit(3))
    root.mainloop()


if __name__ == "__main__":
    main()
