"""Extracting GAMEDATA.GTC to a folder and building an archive from one.

extract(game, folder)  writes every file under its archive path, plus
    _lr2archive.json   the order, offsets and sizes, a SHA-1 per file and per
                       128 KiB block, COMPRESS.INF's two unread words
    _lr2archive.pad    (zlib) the bytes between files: the original packer
                       left buffer garbage there (mostly 0xc7), kept so that
                       an unchanged folder packs back to identical bytes.

pack(folder, out, reference=game) writes FILELIST.INF, COMPRESS.INF and
GAMEDATA.GTC. Every file keeps its place when it still fits there (up to
the next file); a file that grew, and every new file, goes after the last
one. A block whose contents are unchanged is copied from the reference
archive as stored, so an unchanged folder gives byte-identical files and a
small mod rebuilds in seconds; other blocks are compressed by gtc.compress.
relayout=True packs the files back to back in manifest order instead.
"""
import hashlib
import json
import multiprocessing
import os
import struct
import zlib

try:
    from . import gtc
except ImportError:
    import gtc

MANIFEST = "_lr2archive.json"
PADDING = "_lr2archive.pad"
FORMAT = 1


def _sha1(data):
    return hashlib.sha1(data).hexdigest()


def local_path(folder, name):
    return os.path.join(folder, *name.split("\\"))


def archive_name(folder, path):
    rel = os.path.relpath(path, folder)
    return rel.replace(os.sep, "\\").replace("/", "\\").upper()


def _unpack_worker(args):
    path, index, position, length, stored = args
    with open(path, "rb") as f:
        f.seek(position)
        data = f.read(min(stored, gtc.BLOCK))
    return gtc.unpack_block(gtc.Record(position, length, stored, 0, 0), data)


def read_stream(game, jobs=None):
    """The whole uncompressed stream of the archive in `game` and its
    index: (entries, records, stream)."""
    with open(os.path.join(game, gtc.FILELIST), "rb") as f:
        entries = gtc.parse_filelist(f.read())
    with open(os.path.join(game, gtc.COMPRESS), "rb") as f:
        records = gtc.parse_compress(f.read())
    path = os.path.join(game, gtc.GAMEDATA)
    work = [(path, i, r.position, r.length, r.stored) for i, r in enumerate(records)]
    with multiprocessing.Pool(jobs) as pool:
        blocks = pool.map(_unpack_worker, work, chunksize=16)
    return entries, records, b"".join(blocks)


def extract(game, folder, jobs=None, log=print):
    entries, records, stream = read_stream(game, jobs)
    os.makedirs(folder, exist_ok=True)
    padding = bytearray()
    files = []
    end = 0
    for e in entries:
        if e.offset < end:
            raise ValueError("overlapping files at %s" % e.name)
        padding += stream[end:e.offset]
        data = stream[e.offset:e.offset + e.size]
        path = local_path(folder, e.name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as f:
            f.write(data)
        files.append({"name": e.name, "offset": e.offset, "size": e.size, "sha1": _sha1(data)})
        end = e.offset + e.size
    padding += stream[end:]
    with open(os.path.join(folder, PADDING), "wb") as f:
        f.write(zlib.compress(bytes(padding), 9))
    blocks = []
    for i, r in enumerate(records):
        blocks.append({"sha1": _sha1(stream[i * gtc.BLOCK:(i + 1) * gtc.BLOCK]),
                       "length": r.length, "stored": r.stored, "unk0c": r.unk0c, "unk10": r.unk10})
    manifest = {
        "format": FORMAT,
        "comment": "Written by tools/modding/lr2mod.py extract. Keep this file and %s next to the extracted "
                   "files; 'pack' needs them." % PADDING,
        "stream_size": len(stream),
        "archive_size": os.path.getsize(os.path.join(game, gtc.GAMEDATA)),
        "files": files,
        "blocks": blocks,
    }
    with open(os.path.join(folder, MANIFEST), "w", encoding="utf-8") as f:
        json.dump(manifest, f, indent=1)
    log("extracted %d files (%d bytes of stream, %d blocks) to %s" % (len(files), len(stream), len(records), folder))
    return manifest


def load_manifest(folder):
    with open(os.path.join(folder, MANIFEST), encoding="utf-8") as f:
        manifest = json.load(f)
    if manifest.get("format") != FORMAT:
        raise ValueError("unknown manifest format in %s" % folder)
    pad_path = os.path.join(folder, PADDING)
    padding = b""
    if os.path.exists(pad_path):
        with open(pad_path, "rb") as f:
            padding = zlib.decompress(f.read())
    return manifest, padding


def _scan_folder(folder):
    found = {}
    for root, dirs, names in os.walk(folder):
        for name in names:
            path = os.path.join(root, name)
            if os.path.dirname(path) == folder.rstrip("\\/") and name in (MANIFEST, PADDING):
                continue
            found[archive_name(folder, path)] = path
    return found


def _align(value):
    return -(-value // gtc.SECTOR) * gtc.SECTOR


def layout(folder, relayout=False, log=print):
    """(entries, stream) for the folder's current contents."""
    manifest, padding = load_manifest(folder)
    files = manifest["files"]
    on_disk = _scan_folder(os.path.abspath(folder))
    known = {f["name"].upper() for f in files}
    missing = [f["name"] for f in files if f["name"].upper() not in on_disk]
    if missing:
        raise SystemExit("%d archive files are missing from the folder, e.g. %s" % (len(missing), missing[0]))
    new_names = sorted(n for n in on_disk if n not in known)
    for name in new_names:
        if len(name.encode("latin-1")) >= 0x80:
            raise SystemExit("path too long for the archive (127 characters at most): %s" % name)

    stream = bytearray(manifest["stream_size"])
    if not relayout:
        # The original padding at its original places.
        pos = 0
        end = 0
        for f in files:
            gap = f["offset"] - end
            stream[end:f["offset"]] = padding[pos:pos + gap]
            pos += gap
            end = f["offset"] + f["size"]
        stream[end:] = padding[pos:pos + len(stream) - end]

    entries = []
    changed = []
    appended = []
    tail = 0
    placed = []
    for i, f in enumerate(files):
        with open(on_disk[f["name"].upper()], "rb") as h:
            data = h.read()
        is_changed = len(data) != f["size"] or _sha1(data) != f["sha1"]
        if is_changed:
            changed.append(f["name"])
        placed.append((f["name"], data, f, is_changed))
        tail = max(tail, f["offset"] + f["size"])

    def put(offset, data):
        if offset + len(data) > len(stream):
            stream.extend(bytes(offset + len(data) - len(stream)))
        stream[offset:offset + len(data)] = data

    if relayout:
        offset = 0
        for name, data, f, _ in placed:
            put(offset, data)
            entries.append(gtc.Entry(name, offset, len(data)))
            offset = _align(offset + len(data))
        tail = offset
    else:
        next_offsets = [f["offset"] for f in files[1:]] + [None]
        later = []
        for (name, data, f, is_changed), next_offset in zip(placed, next_offsets):
            limit = (next_offset if next_offset is not None else _align(tail)) - f["offset"]
            if is_changed:
                # Clear the old contents of the slot (the original's padding stays).
                stream[f["offset"]:f["offset"] + f["size"]] = bytes(f["size"])
            if len(data) <= limit:
                put(f["offset"], data)
                entries.append(gtc.Entry(name, f["offset"], len(data)))
            else:
                entries.append(None)
                later.append((len(entries) - 1, name, data))
        tail = _align(tail)
        if later or new_names:
            # The original's garbage after the last file makes way for them.
            stream[tail:] = bytes(len(stream) - tail)
        for index, name, data in later:
            put(tail, data)
            entries[index] = gtc.Entry(name, tail, len(data))
            appended.append(name)
            tail = _align(tail + len(data))
    for name in new_names:
        with open(on_disk[name], "rb") as h:
            data = h.read()
        put(tail, data)
        entries.append(gtc.Entry(name, tail, len(data)))
        tail = _align(tail + len(data))
    if relayout:
        del stream[tail:]
    size = -(-max(len(stream), 1) // gtc.BLOCK) * gtc.BLOCK
    stream.extend(bytes(size - len(stream)))
    log("%d files, %d changed, %d moved to the end, %d new" % (len(entries), len(changed), len(appended), len(new_names)))
    for name in (changed + new_names)[:20]:
        log("  %s %s" % ("new    " if name in new_names else "changed", name))
    if len(changed) + len(new_names) > 20:
        log("  ...")
    return entries, bytes(stream), manifest, changed + new_names


def _compress_worker(block):
    return gtc.store_block(block)


def pack(folder, out, reference=None, relayout=False, jobs=None, log=print):
    entries, stream, manifest, changed = layout(folder, relayout, log)
    ref_records = None
    ref_file = None
    if reference:
        with open(os.path.join(reference, gtc.COMPRESS), "rb") as f:
            ref_records = gtc.parse_compress(f.read())
        if os.path.getsize(os.path.join(reference, gtc.GAMEDATA)) != manifest["archive_size"] or \
                len(ref_records) != len(manifest["blocks"]):
            raise SystemExit("the reference archive is not the one this folder was extracted from")
        ref_file = open(os.path.join(reference, gtc.GAMEDATA), "rb")

    count = len(stream) // gtc.BLOCK
    reuse = {}
    todo = []
    for i in range(count):
        block = stream[i * gtc.BLOCK:(i + 1) * gtc.BLOCK]
        if ref_records and i < len(manifest["blocks"]) and manifest["blocks"][i]["sha1"] == _sha1(block):
            reuse[i] = ref_records[i]
        else:
            todo.append(i)
    log("%d blocks: %d copied from the reference, %d compressed" % (count, len(reuse), len(todo)))
    compressed = {}
    if todo:
        blocks = [stream[i * gtc.BLOCK:(i + 1) * gtc.BLOCK] for i in todo]
        if len(todo) > 2:
            with multiprocessing.Pool(jobs) as pool:
                results = pool.map(_compress_worker, blocks, chunksize=1)
        else:
            results = [gtc.store_block(b) for b in blocks]
        compressed = dict(zip(todo, results))

    os.makedirs(out, exist_ok=True)
    records = []
    position = 0
    with open(os.path.join(out, gtc.GAMEDATA), "wb") as g:
        for i in range(count):
            if i in reuse:
                r = reuse[i]
                ref_file.seek(r.position)
                data = ref_file.read(min(r.stored, gtc.BLOCK))
                records.append(gtc.Record(position, r.length, r.stored, r.unk0c, r.unk10))
            else:
                (length, stored, unk0c, unk10), data = compressed[i]
                records.append(gtc.Record(position, length, stored, unk0c, unk10))
            g.write(data)
            position += len(data)
    if ref_file:
        ref_file.close()
    with open(os.path.join(out, gtc.FILELIST), "wb") as f:
        f.write(gtc.build_filelist(entries))
    with open(os.path.join(out, gtc.COMPRESS), "wb") as f:
        f.write(gtc.build_compress(records))
    log("wrote %s (%d bytes), %s, %s" % (gtc.GAMEDATA, position, gtc.FILELIST, gtc.COMPRESS))
    return changed
