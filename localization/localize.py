#!/usr/bin/env python3
"""Translated game data.

  localize.py build <original data dir> <output dir>      (run by scripts/stage-assets.sh)
      For every localization/<lang>/ writes <output dir>/LANG/<lang>/:
        messages.mo      compiled from messages.po
        <game files>     originals with the translated pictures applied (images.delta)

  localize.py pack <original data dir> <translated dir> <lang>
      Rebuilds localization/<lang>/images.delta from edited copies of game files. They must keep the
      size of the originals: pictures are redrawn in place.

images.delta is an xz stream: magic, then a JSON index (path, size, SHA-256 of the original, number of
changed runs), then for every file the runs as (u32 skip, u32 length) pairs, then all the new bytes.
Only the standard library is used.
"""
import ast
import hashlib
import json
import lzma
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
MAGIC = b"SKLOC1\n"


def read(path):
    with open(path, "rb") as f:
        return f.read()


def write(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(data)


def parse_po(path):
    """Returns {msgid key: msgstr} as they appear in a .mo file."""
    out, cur, field = {}, {}, None

    def flush():
        if "msgid" in cur and not cur.get("fuzzy"):
            key = cur["msgid"]
            if "msgctxt" in cur:
                key = cur["msgctxt"] + "\x04" + key
            if "msgid_plural" in cur:
                key += "\0" + cur["msgid_plural"]
                n = [cur[k] for k in sorted(cur) if k.startswith("msgstr[")]
                value = "\0".join(n) if all(n) else ""
            else:
                value = cur.get("msgstr", "")
            if value:
                out[key] = value
        cur.clear()

    with open(path, encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if not line:
                flush()
                field = None
            elif line.startswith("#"):
                if line.startswith("#,") and "fuzzy" in line:
                    cur["fuzzy"] = True
            elif line.startswith('"'):
                cur[field] += ast.literal_eval(line)
            else:
                field, text = line.split(" ", 1)
                if field in ("msgid", "msgctxt") and "msgid" in cur:
                    flush()
                cur[field] = ast.literal_eval(text)
    flush()
    return out


def make_mo(messages):
    items = sorted((k.encode("utf-8"), v.encode("utf-8")) for k, v in messages.items())
    n = len(items)
    ids_at, strs_at, pos = 28, 28 + 8 * n, 28 + 16 * n
    ids, strs, blob = b"", b"", b""
    for k, _ in items:
        ids += struct.pack("<II", len(k), pos + len(blob))
        blob += k + b"\0"
    for _, v in items:
        strs += struct.pack("<II", len(v), pos + len(blob))
        blob += v + b"\0"
    return struct.pack("<7I", 0x950412DE, 0, n, ids_at, strs_at, 0, pos) + ids + strs + blob


def diff_runs(a, b):
    runs, i, n, last = [], 0, len(a), 0
    while i < n:
        if a[i:i + 4096] == b[i:i + 4096]:
            i += 4096
            continue
        if a[i] == b[i]:
            i += 1
            continue
        j = end = i + 1
        while j < n and j - end < 8:         # close runs are merged
            if a[j] != b[j]:
                end = j + 1
            j += 1
        runs.append((i - last, end - i, b[i:end]))
        last = i = end
    return runs


def pack(data, translated, lang):
    index, tables, blob = [], b"", b""
    for root, _, files in sorted(os.walk(translated)):
        for name in sorted(files):
            path = os.path.join(root, name)
            rel = os.path.relpath(path, translated).replace(os.sep, "/")
            if rel == "messages.mo":
                continue
            old, new = read(os.path.join(data, rel)), read(path)
            if len(old) != len(new):
                sys.exit("localize: %s does not have the size of the original" % rel)
            runs = diff_runs(old, new)
            index.append([rel, len(old), hashlib.sha256(old).hexdigest(), len(runs)])
            tables += b"".join(struct.pack("<II", s, l) for s, l, _ in runs)
            blob += b"".join(r[2] for r in runs)
    head = json.dumps(index).encode()
    raw = MAGIC + struct.pack("<I", len(head)) + head + tables + blob
    write(os.path.join(HERE, lang, "images.delta"), lzma.compress(raw, preset=9 | lzma.PRESET_EXTREME))


def apply_delta(path, data, out):
    raw = lzma.decompress(read(path))
    if not raw.startswith(MAGIC):
        sys.exit("localize: %s is not a delta file" % path)
    size, = struct.unpack_from("<I", raw, len(MAGIC))
    at = len(MAGIC) + 4
    index = json.loads(raw[at:at + size])
    at += size
    new = at + 8 * sum(e[3] for e in index)
    for rel, length, sha, count in index:
        buf = bytearray(read(os.path.join(data, rel)))
        if len(buf) != length or hashlib.sha256(buf).hexdigest() != sha:
            sys.exit("localize: %s is not the file the translation was made for" % rel)
        pos = 0
        for _ in range(count):
            skip, run = struct.unpack_from("<II", raw, at)
            at += 8
            pos += skip
            buf[pos:pos + run] = raw[new:new + run]
            new += run
            pos += run
        write(os.path.join(out, rel), buf)
    return len(index)


def build(data, out):
    for lang in sorted(os.listdir(HERE)):
        po = os.path.join(HERE, lang, "messages.po")
        if not os.path.isfile(po):
            continue
        dest = os.path.join(out, "LANG", lang)
        messages = parse_po(po)
        write(os.path.join(dest, "messages.mo"), make_mo(messages))
        delta = os.path.join(HERE, lang, "images.delta")
        files = apply_delta(delta, data, dest) if os.path.isfile(delta) else 0
        print("localize: %s, %d messages, %d files" % (lang, len(messages) - ("" in messages), files))


if __name__ == "__main__":
    if len(sys.argv) == 4 and sys.argv[1] == "build":
        build(sys.argv[2], sys.argv[3])
    elif len(sys.argv) == 5 and sys.argv[1] == "pack":
        pack(*sys.argv[2:])
    else:
        sys.exit(__doc__)
