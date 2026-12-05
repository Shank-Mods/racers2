"""Command-line glue for the format converters (see lr2mod.py)."""
import os


def _read(path):
    with open(path, "rb") as f:
        return f.read()


def _write(path, data, log=print):
    folder = os.path.dirname(os.path.abspath(path))
    os.makedirs(folder, exist_ok=True)
    mode = "wb" if isinstance(data, bytes) else "w"
    with open(path, mode, **({} if mode == "wb" else {"encoding": "utf-8", "newline": "\n"})) as f:
        f.write(data)
    log("wrote %s" % path)


def texture_to_png(a):
    import textures

    t = textures.parse(_read(a.input))
    if a.all_levels:
        stem, _ = os.path.splitext(a.output)
        for i in range(len(t.levels)):
            _write("%s.level%d.png" % (stem, i) if i else a.output, textures.to_png(t, i, a.opaque))
    else:
        _write(a.output, textures.to_png(t, 0, a.opaque))
    aif = t.aif
    print("%dx%d, %d-bit, %d mip level(s)%s" % (t.width, t.height, t.bpp, len(t.levels),
                                                ", AIF1 %s" % aif if aif else ""))


def png_to_texture(a):
    import textures

    like = a.like or a.output
    if not os.path.exists(like):
        raise SystemExit("png-to-texture needs the original texture as a template: give --like ORIGINAL.MIP "
                         "(or write over the original in an extracted folder)")
    template = textures.parse(_read(like))
    data = textures.from_png(_read(a.input), template)
    _write(a.output, data)
    if data == textures.build(template):
        print("picture unchanged: the texture is identical to the template")


def car_to_json(a):
    import cars

    bricks = a.bricks or cars.find_brick_list(a.input)
    models = cars.brick_models(bricks) if bricks else None
    _write(a.output, cars.to_json(_read(a.input), models) + "\n")


def json_to_car(a):
    import cars

    with open(a.input, encoding="utf-8") as f:
        _write(a.output, cars.from_json(f.read()))


def strings_to_text(a):
    import strings

    sf = strings.parse(_read(a.input))
    _write(a.output, strings.to_text(sf, os.path.basename(a.input)))


def text_to_strings(a):
    import strings

    with open(a.input, encoding="utf-8-sig") as f:
        sf = strings.from_text(f.read(), a.allow_missing_glyphs)
    _write(a.output, strings.build(sf))


def model_info(a):
    import models

    print(models.summary(models.parse(_read(a.input))))


def model_to_obj(a):
    import models

    m = models.parse(_read(a.input))
    models.to_obj(m, a.output, a.textures)
    print("wrote %s (+ .mtl%s)" % (a.output, " and textures" if a.textures else ""))


def model_to_gltf(a):
    import models

    m = models.parse(_read(a.input))
    models.to_gltf(m, a.output, a.textures)
    print("wrote %s%s" % (a.output, " (+ textures)" if a.textures else ""))


def model_preview(a):
    import models

    m = models.parse(_read(a.input))
    _write(a.output, models.render_preview(m, a.textures, a.size, a.yaw, a.pitch))


def world_to_json(a):
    import worlds

    _write(a.output, worlds.to_json(_read(a.input)))


def json_to_world(a):
    import worlds

    with open(a.input, encoding="utf-8") as f:
        _write(a.output, worlds.from_json(f.read()))


def sound_to_wav(a):
    import audio

    audio.aiff_to_wav(_read(a.input), a.output)
    print("wrote %s" % a.output)


def wav_to_sound(a):
    import audio

    _write(a.output, audio.wav_to_aiff(a.input))


def music_to_wav(a):
    import audio

    channels, rate, samples = audio.decode_music(_read(a.input))
    audio.write_wav(a.output, channels, rate, samples)
    print("wrote %s (%d channels, %d Hz, %.1f s)" % (a.output, channels, rate, len(samples) / channels / rate))


def wav_to_music(a):
    import audio

    like = a.like or a.output
    if not os.path.exists(like):
        raise SystemExit("wav-to-music needs an original music file as a template: --like FILE")
    template = _read(like)
    channels, rate, samples = audio.read_wav(a.input)
    data = audio.encode_music(channels, rate, samples, template)
    _write(a.output, data)
    if data == template:
        print("sound unchanged: the file is identical to the template")


def obj_to_model(a):
    import modelimport

    like = a.like or a.output
    if not os.path.exists(like):
        raise SystemExit("obj-to-model needs the original model as a template: --like ORIGINAL.MD2")
    with open(a.input, encoding="utf-8", errors="replace") as f:
        text = f.read()
    _write(a.output, modelimport.from_obj(text, _read(like), a.collision))


def add_commands(sub):
    s = sub.add_parser("obj-to-model", help="Wavefront OBJ -> .MD2, in place of an original model (the template)")
    s.add_argument("input")
    s.add_argument("output")
    s.add_argument("--like", help="the original model (default: OUTPUT, when it exists)")
    s.add_argument("--collision", default="box", choices=("box", "mesh", "keep", "none"),
                   help="collision block: a box around the model (default), its triangles, the template's, none")
    s.set_defaults(func=obj_to_model)

    s = sub.add_parser("sound-to-wav", help="sound effect .AIF -> WAV")
    s.add_argument("input")
    s.add_argument("output")
    s.set_defaults(func=sound_to_wav)

    s = sub.add_parser("wav-to-sound", help="16-bit PCM WAV -> sound effect .AIF")
    s.add_argument("input")
    s.add_argument("output")
    s.set_defaults(func=wav_to_sound)

    s = sub.add_parser("music-to-wav", help="music file (CD: game data\\music\\<world>.<n>) -> WAV")
    s.add_argument("input")
    s.add_argument("output")
    s.set_defaults(func=music_to_wav)

    s = sub.add_parser("wav-to-music", help="16-bit PCM WAV -> music file (MS-ADPCM, as the template)")
    s.add_argument("input")
    s.add_argument("output")
    s.add_argument("--like", help="the original music file (default: OUTPUT, when it exists)")
    s.set_defaults(func=wav_to_music)

    s = sub.add_parser("world-to-json", help="world .wrl -> JSON (one object per line)")
    s.add_argument("input")
    s.add_argument("output")
    s.set_defaults(func=world_to_json)

    s = sub.add_parser("json-to-world", help="JSON -> world .wrl")
    s.add_argument("input")
    s.add_argument("output")
    s.set_defaults(func=json_to_world)

    s = sub.add_parser("texture-to-png", help=".MIP/.TGA -> PNG (palette images stay palette PNGs)")
    s.add_argument("input")
    s.add_argument("output")
    s.add_argument("--all-levels", action="store_true", help="also write every mip level (NAME.levelN.png)")
    s.add_argument("--opaque", action="store_true", help="ignore the alpha channel (for viewing)")
    s.set_defaults(func=texture_to_png)

    s = sub.add_parser("png-to-texture", help="PNG -> .MIP/.TGA in the format of the original texture")
    s.add_argument("input")
    s.add_argument("output")
    s.add_argument("--like", help="the original texture (default: OUTPUT itself, when it exists)")
    s.set_defaults(func=png_to_texture)

    s = sub.add_parser("car-to-json", help="built car .ccd -> JSON")
    s.add_argument("input")
    s.add_argument("output")
    s.add_argument("--bricks", help="UniqueBricks.txt, to name the bricks (found automatically in an extracted folder)")
    s.set_defaults(func=car_to_json)

    s = sub.add_parser("json-to-car", help="JSON -> built car .ccd")
    s.add_argument("input")
    s.add_argument("output")
    s.set_defaults(func=json_to_car)

    s = sub.add_parser("strings-to-text", help="Lego Strings.<lang> -> editable UTF-8 text")
    s.add_argument("input")
    s.add_argument("output")
    s.set_defaults(func=strings_to_text)

    s = sub.add_parser("text-to-strings", help="UTF-8 text -> Lego Strings.<lang>")
    s.add_argument("input")
    s.add_argument("output")
    s.add_argument("--allow-missing-glyphs", action="store_true",
                   help="accept characters the language's font has no picture for")
    s.set_defaults(func=text_to_strings)

    s = sub.add_parser("model-info", help="what an .MD2 model contains")
    s.add_argument("input")
    s.set_defaults(func=model_info)

    s = sub.add_parser("model-to-obj", help=".MD2 -> Wavefront OBJ + MTL (for viewing)")
    s.add_argument("input")
    s.add_argument("output")
    s.add_argument("--textures", help="an extracted archive folder: its textures are written as PNG beside the OBJ")
    s.set_defaults(func=model_to_obj)

    s = sub.add_parser("model-to-gltf", help=".MD2 -> glTF 2.0 (for viewing)")
    s.add_argument("input")
    s.add_argument("output")
    s.add_argument("--textures", help="an extracted archive folder: its textures are written as PNG beside the file")
    s.set_defaults(func=model_to_gltf)

    s = sub.add_parser("model-preview", help=".MD2 -> a PNG picture of it (software rendering, no 3D viewer needed)")
    s.add_argument("input")
    s.add_argument("output")
    s.add_argument("--textures", help="an extracted archive folder, for the textures")
    s.add_argument("--size", type=int, default=512)
    s.add_argument("--yaw", type=float, default=35.0, help="turn around the vertical axis, degrees")
    s.add_argument("--pitch", type=float, default=25.0, help="look down by this many degrees")
    s.set_defaults(func=model_preview)
