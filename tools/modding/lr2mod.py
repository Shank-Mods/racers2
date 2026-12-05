"""LEGO Racers 2 modding toolkit (command line). See docs/modding.md.

    lr2mod.py extract [--game DIR] OUT          archive -> folder
    lr2mod.py pack FOLDER OUT [--reference DIR] folder -> archive (FILELIST.INF, COMPRESS.INF, GAMEDATA.GTC)
    lr2mod.py list [--game DIR] [PATTERN]       files in the archive
    lr2mod.py cat [--game DIR] NAME OUT         one file out of the archive
    lr2mod.py verify [--game DIR] OUT           pack an unchanged extraction and compare
    lr2mod.py texture-to-png IN.MIP OUT.png [--all-levels]
    lr2mod.py png-to-texture IN.png OUT.MIP [--like ORIGINAL.MIP]
    lr2mod.py car-to-json IN.ccd OUT.json  /  json-to-car IN.json OUT.ccd
    lr2mod.py strings-to-text IN OUT.txt   /  text-to-strings IN.txt OUT
    lr2mod.py model-to-obj IN.MD2 OUT.obj [--textures DIR]
    lr2mod.py model-to-gltf IN.MD2 OUT.gltf
    lr2mod.py obj-to-model IN.obj OUT.MD2 --like ORIGINAL.MD2 [--collision box|mesh|keep|none]
    lr2mod.py world-to-json IN.WRL OUT.json  /  json-to-world IN.json OUT.WRL
    lr2mod.py sound-to-wav IN.AIF OUT.wav    /  wav-to-sound IN.wav OUT.AIF
    lr2mod.py music-to-wav IN OUT.wav        /  wav-to-music IN.wav OUT --like ORIGINAL
    lr2mod.py play [--env NAME=VALUE] FOLDER [quick_test.py options]

--game defaults to the installation named in reccmp-user.yml. Nothing here
ever writes into the installation folder.
"""
import argparse
import fnmatch
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import archive  # noqa: E402
import gtc  # noqa: E402

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))


def default_game():
    path = os.path.join(ROOT, "reccmp-user.yml")
    if not os.path.exists(path):
        # A worktree: look at the main checkout's settings too.
        main = os.path.abspath(os.path.join(ROOT, "..", "..", ".."))
        path = os.path.join(main, "reccmp-user.yml")
    try:
        with open(path, encoding="utf-8") as f:
            match = re.search(r'path:\s*"([^"]+)"', f.read())
    except OSError:
        match = None
    if not match:
        raise SystemExit("give --game (the folder with GAMEDATA.GTC)")
    return os.path.dirname(match.group(1).replace("\\\\", "\\"))


def _inside(path, folder):
    path = os.path.normcase(os.path.abspath(path))
    folder = os.path.normcase(os.path.abspath(folder))
    try:
        return os.path.commonpath([path, folder]) == folder
    except ValueError:
        return False


def _refuse_install(game, out):
    folders = [game]
    try:
        folders.append(default_game())
    except SystemExit:
        pass
    for folder in folders:
        if folder and _inside(out, folder):
            raise SystemExit("refusing to write into the game's folder: %s" % out)


def cmd_extract(a):
    game = a.game or default_game()
    _refuse_install(game, a.out)
    archive.extract(game, a.out, a.jobs)


def cmd_pack(a):
    _refuse_install(a.reference, a.out)
    archive.pack(a.folder, a.out, a.reference, a.relayout, a.jobs)


def cmd_list(a):
    arc = gtc.Archive(a.game or default_game())
    pattern = (a.pattern or "*").upper()
    for e in arc.entries:
        if fnmatch.fnmatch(e.name, pattern) or pattern in e.name:
            print("%10d  %s" % (e.size, e.name))


def cmd_cat(a):
    arc = gtc.Archive(a.game or default_game())
    data = arc.read(a.name)
    with open(a.out, "wb") as f:
        f.write(data)
    print("%s: %d bytes" % (a.out, len(data)))


def cmd_verify(a):
    import filecmp

    game = a.game or default_game()
    _refuse_install(game, a.out)
    folder = os.path.join(a.out, "extracted")
    packed = os.path.join(a.out, "packed")
    archive.extract(game, folder, a.jobs)
    archive.pack(folder, packed, game, False, a.jobs)
    same = True
    for name in (gtc.FILELIST, gtc.COMPRESS, gtc.GAMEDATA):
        equal = filecmp.cmp(os.path.join(game, name), os.path.join(packed, name), shallow=False)
        print("%-14s %s" % (name, "identical" if equal else "DIFFERENT"))
        same &= equal
    raise SystemExit(0 if same else 1)


def cmd_play(a):
    """Runs tools/fork/quick_test.py with a packed mod folder as the game's
    working folder instead of the installation (the game finds
    FILELIST.INF, COMPRESS.INF and GAMEDATA.GTC there; everything else, the
    CD and the movies, comes from the installation's registry settings)."""
    folder = os.path.abspath(a.folder)
    for name in (gtc.FILELIST, gtc.COMPRESS, gtc.GAMEDATA):
        if not os.path.exists(os.path.join(folder, name)):
            raise SystemExit("%s has no %s: give the output folder of 'pack'" % (folder, name))
    sys.path.insert(0, os.path.join(ROOT, "tools", "fork"))
    import quick_test

    quick_test.install_folder = lambda: folder
    if a.env:
        # The game is started through Explorer (a .cmd wrapper), so extra
        # environment variables go into that wrapper.
        original_launch = quick_test.launch
        extra = []
        for item in a.env:
            name, _, value = item.partition("=")
            extra.append('set "%s=%s"' % (name, value))

        def launch(temp_dir, game_args="", exe=quick_test.REBUILT_EXE):
            real_popen = quick_test.subprocess.Popen

            def popen(command, *args, **kwargs):
                wrapper = command[-1]
                with open(wrapper, encoding="ascii") as f:
                    lines = f.read().splitlines()
                lines[1:1] = extra
                with open(wrapper, "w", encoding="ascii", newline="") as f:
                    f.write("\r\n".join(lines) + "\r\n")
                return real_popen(command, *args, **kwargs)

            quick_test.subprocess.Popen = popen
            try:
                return original_launch(temp_dir, game_args, exe)
            finally:
                quick_test.subprocess.Popen = real_popen

        quick_test.launch = launch
    rest = [x for x in a.rest if x != "--"]
    sys.argv = ["quick_test.py"] + rest
    raise SystemExit(quick_test.main())


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest="command", required=True)

    s = sub.add_parser("extract", help="extract the whole archive to a folder")
    s.add_argument("out")
    s.add_argument("--game")
    s.add_argument("--jobs", type=int)
    s.set_defaults(func=cmd_extract)

    s = sub.add_parser("pack", help="build FILELIST.INF, COMPRESS.INF and GAMEDATA.GTC from an extracted folder")
    s.add_argument("folder")
    s.add_argument("out")
    s.add_argument("--reference", help="the archive the folder came from: unchanged blocks are copied as stored")
    s.add_argument("--relayout", action="store_true", help="pack the files back to back instead of keeping places")
    s.add_argument("--jobs", type=int)
    s.set_defaults(func=cmd_pack)

    s = sub.add_parser("list", help="list the archive's files")
    s.add_argument("pattern", nargs="?")
    s.add_argument("--game")
    s.set_defaults(func=cmd_list)

    s = sub.add_parser("cat", help="copy one file out of the archive")
    s.add_argument("name")
    s.add_argument("out")
    s.add_argument("--game")
    s.set_defaults(func=cmd_cat)

    s = sub.add_parser("verify", help="extract and repack the archive into OUT and compare with the original")
    s.add_argument("out")
    s.add_argument("--game")
    s.add_argument("--jobs", type=int)
    s.set_defaults(func=cmd_verify)

    s = sub.add_parser("play", help="run the game (tools/fork/quick_test.py) on a packed mod folder")
    s.add_argument("folder", help="the output folder of 'pack' (or the installation, e.g. with /moddir)")
    s.add_argument("--env", action="append", default=[], metavar="NAME=VALUE",
                   help="an environment variable for the game (e.g. LR2_AUDIO_CAPTURE=E:/x.wav)")
    s.add_argument("rest", nargs=argparse.REMAINDER, help="quick_test.py options, e.g. --race 0 --seconds 30")
    s.set_defaults(func=cmd_play)

    import converters

    converters.add_commands(sub)

    a = p.parse_args(argv)
    a.func(a)


if __name__ == "__main__":
    main()
