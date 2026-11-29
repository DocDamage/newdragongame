"""Rebuild the files of an Epic BuildPatch (binary .manifest) download: parse the manifest, fetch its chunks, assemble.
python -I epic_manifest_fetch.py <manifest> <CloudDir base url> <out dir> [token-query]
Only parses data; nothing downloaded is executed."""
import io, os, struct, sys, zlib, hashlib, urllib.request, json

MAN, BASE, OUT = sys.argv[1], sys.argv[2].rstrip("/"), sys.argv[3]
TOKEN = sys.argv[4] if len(sys.argv) > 4 else ""


class R:
    def __init__(s, b): s.b = io.BytesIO(b)
    def u8(s): return struct.unpack("<B", s.b.read(1))[0]
    def u32(s): return struct.unpack("<I", s.b.read(4))[0]
    def i32(s): return struct.unpack("<i", s.b.read(4))[0]
    def u64(s): return struct.unpack("<Q", s.b.read(8))[0]
    def raw(s, n): return s.b.read(n)
    def tell(s): return s.b.tell()
    def seek(s, p): s.b.seek(p)
    def fstr(s):
        n = s.i32()
        if n == 0:
            return ""
        if n < 0:
            return s.b.read(-n * 2).decode("utf-16-le").rstrip("\x00")
        return s.b.read(n).decode("ascii", "replace").rstrip("\x00")
    def guid(s): return struct.unpack("<4I", s.b.read(16))


data = open(MAN, "rb").read()
h = R(data)
magic, hsize, usize, csize = h.u32(), h.u32(), h.u32(), h.u32()
assert magic == 0x44BEC00C, hex(magic)
sha = h.raw(20); stored = h.u8(); ver = h.u32()
body = data[hsize:hsize + csize]
body = zlib.decompress(body) if stored & 1 else body
r = R(body)
# meta
p0 = r.tell(); msize = r.u32(); mver = r.u8(); feature = r.u32(); isfile = r.u8(); appid = r.u32()
meta = {"app": r.fstr(), "build": r.fstr(), "exe": r.fstr(), "cmd": r.fstr()}
r.seek(p0 + msize)
# chunks
p0 = r.tell(); csz = r.u32(); cver = r.u8(); n = r.u32()
guids = [r.guid() for _ in range(n)]
hashes = [r.u64() for _ in range(n)]
r.raw(20 * n)
groups = [r.u8() for _ in range(n)]
r.raw(4 * n)               # window sizes
r.raw(8 * n)               # file sizes
r.seek(p0 + csz)
chunks = {g: (hashes[i], groups[i]) for i, g in enumerate(guids)}
# files
p0 = r.tell(); fsz = r.u32(); fver = r.u8(); fn = r.u32()
names = [r.fstr() for _ in range(fn)]
[r.fstr() for _ in range(fn)]
fsha = [r.raw(20) for _ in range(fn)]
[r.u8() for _ in range(fn)]
for _ in range(fn):
    [r.fstr() for _ in range(r.u32())]
parts = []
for _ in range(fn):
    pl = []
    for _ in range(r.u32()):
        ps = r.tell(); size = r.u32(); g = r.guid(); off = r.u32(); ln = r.u32(); r.seek(ps + size)
        pl.append((g, off, ln))
    parts.append(pl)
print(json.dumps(meta), len(chunks), "chunks", fn, "files")

cache = {}


def chunk(g):
    if g in cache:
        return cache[g]
    hsh, grp = chunks[g]
    url = f"{BASE}/ChunksV4/{grp:02d}/{hsh:016X}_{''.join('%08X' % x for x in g)}.chunk" + (("?" + TOKEN) if TOKEN else "")
    raw = urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "BuildPatchTool"}), timeout=60).read()
    c = R(raw)
    assert c.u32() == 0xB1FE3AA2
    cv = c.u32(); chs = c.u32(); ccs = c.u32(); c.guid(); c.u64(); st = c.u8()
    payload = raw[chs:chs + ccs]
    payload = zlib.decompress(payload) if st & 1 else payload
    cache[g] = payload
    return payload


for i, name in enumerate(names):
    buf = b"".join(chunk(g)[off:off + ln] for g, off, ln in parts[i])
    ok = hashlib.sha1(buf).digest() == fsha[i]
    dst = os.path.join(OUT, name.replace("\\", "/"))
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    open(dst, "wb").write(buf)
    print(("OK  " if ok else "BAD ") + name, len(buf))
