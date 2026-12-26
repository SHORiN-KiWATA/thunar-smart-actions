"""Resolve the current Wayland selection identically for menus and actions."""

import base64
import io
import os
import re
import subprocess as sp
import sys
import time
from html.parser import HTMLParser
from pathlib import Path
from urllib.parse import unquote_to_bytes, urlsplit

LIMIT = 128 << 20


def read_clip(*args):
    # Bound the transfer even if the owner never finishes writing.
    with sp.Popen(
        ["wl-paste", *args], stdin=sp.DEVNULL, stdout=sp.PIPE, stderr=sp.DEVNULL
    ) as p:
        try:
            data = p.stdout.read(LIMIT + 1)
            if len(data) <= LIMIT and p.wait() == 0:
                return data
        finally:
            if p.poll() is None:
                p.kill()
    return b""


def image(data):
    if not data:
        return
    if re.search(rb"<svg(?:\s|>)", data[:4096]) and data.lstrip().startswith(b"<"):
        r = sp.run(
            ["rsvg-convert", "-w", "8", "-h", "8"],
            input=data,
            capture_output=True,
            check=False,
        )
        if r.returncode == 0:
            return ("svg", data)
        return
    from PIL import Image

    try:
        with Image.open(io.BytesIO(data)) as im:
            if im.width * im.height > 80000000:
                return
            fmt = im.format
            im.load()
            return ({"JPEG": "jpg", "TIFF": "tif"}.get(fmt, fmt.lower()), data)
    except (
        OSError,
        ValueError,
        SyntaxError,
        OverflowError,
        Image.DecompressionBombError,
    ):
        return


class Sources(HTMLParser):
    def __init__(self):
        super().__init__()
        self.src = []

    def handle_starttag(self, tag, attrs):
        key = {"img": "src", "editelement": "filepath"}.get(tag)
        if key and dict(attrs).get(key):
            self.src.append(dict(attrs)[key])


def local(s):
    if s.startswith("file:"):
        u = urlsplit(s)
        if u.netloc.lower() not in ("", "localhost"):
            return
        s = os.fsdecode(unquote_to_bytes(u.path))
    if s.startswith(("/", "~/")) and "\0" not in s:
        p = Path(os.path.expanduser(s))
        if p.name and (p.is_file() or p.is_dir()):
            return p


def cached(url):
    # Same key as cliphist-tui. Never send copied text to the network.
    import ctypes as c

    h = c.CDLL("libxxhash.so.0").XXH3_128bits

    class Hash(c.Structure):
        _fields_ = [("lo", c.c_uint64), ("hi", c.c_uint64)]

    h.argtypes = [c.c_char_p, c.c_size_t]
    h.restype = Hash
    raw = url.encode()
    v = h(raw, len(raw))
    d = Path(os.getenv("XDG_CACHE_HOME", Path.home() / ".cache")) / "cliphist-tui"
    return next(
        (p for p in d.glob(f"web-{v.hi:x}{v.lo:016x}.*") if p.suffix != ".part"), None
    )


def decode(s):
    if s.startswith("data:"):
        head, sep, s = s.partition(",")
        if not sep:
            return
        if ";base64" not in head.lower():
            return image(unquote_to_bytes(s))
        s = unquote_to_bytes(s).decode("ascii")
    if len(s) >= 16 and re.fullmatch(r"[a-zA-Z0-9+/=\s_-]+", s):
        return image(
            base64.b64decode("".join(s.split()), altchars=b"-_", validate=True)
        )


def resolve(raw, mime):
    if not raw:
        return [], []
    if (
        mime.startswith("image/")
        or b"\0" in raw[:1024]
        or raw[:1] >= b"\x80"
        or raw.startswith(
            (
                b"GIF8",
                b"RIFF",
                b"BM",
                b"P1",
                b"P2",
                b"P3",
                b"P4",
                b"P5",
                b"P6",
                b"qoif",
                b"8BPS",
            )
        )
    ):
        im = image(raw)
        if im:
            return [im], []
    text = raw.decode("utf-8-sig").strip()
    if "<svg" in text[:4096]:
        im = image(text.encode())
        if im:
            return [im], []
    if re.search(r"<(?:img\b|EditElement\b)", text, re.IGNORECASE):
        parser = Sources()
        parser.feed(text)
        refs = parser.src
    else:
        refs = [x.strip() for x in text.splitlines() if x.strip()]
        if refs and refs[0] in ("copy", "cut"):
            refs.pop(0)
        if any(x.startswith("#") for x in refs) and all(
            x.startswith(("#", "file:")) for x in refs
        ):
            refs = [x for x in refs if not x.startswith("#")]
        if not text.startswith(
            ("/", "~/", "file:", "http:", "https:", "copy\n", "cut\n", "#")
        ) or text.startswith("/9j/"):
            im = decode(text)
            if im:
                return [im], []
    if not refs or len(refs) > 512:
        return [], []
    paths, images = [], []
    remaining = LIMIT
    for ref in refs:
        p = local(ref)
        if p:
            paths.append(p)
        elif ref.startswith(("http://", "https://")):
            p = cached(ref)
        im = None
        if p and p.is_file() and 0 < p.stat().st_size <= remaining:
            with p.open("rb") as f:
                data = f.read(remaining + 1)
                remaining -= len(data)
                if remaining >= 0:
                    im = image(data)
        elif not p:
            im = decode(ref)
        if im:
            images.append(im)
    return images if len(images) == len(refs) else [], paths if len(paths) == len(
        refs
    ) else []


def selection():
    types = read_clip("-l").decode().splitlines()
    images, paths = [], []
    order = ["x-special/gnome-copied-files", "text/uri-list", "image/png"]
    for t in sorted(
        dict.fromkeys(types),
        key=lambda t: (
            order.index(t) if t in order else 3 if t.startswith("image/") else 4
        ),
    ):
        if not (
            t.startswith(
                (
                    "image/",
                    "text/plain",
                    "text/html",
                    "application/octet-stream",
                    "application/x-qt-image",
                    "application/x-kde",
                    "text/uri-list",
                    "x-special/",
                )
            )
            or t == "UTF8_STRING"
        ):
            continue
        if images and (paths or t.startswith("image/")):
            continue
        if t == "UTF8_STRING" and "text/plain" in types:
            continue
        try:
            a, b = resolve(read_clip("-n", "-t", t), t)
            images, paths = images or a, paths or b
            if (paths and t in order[:2]) or (paths and images):
                break
        except (OSError, ValueError, OverflowError):
            continue
    return images, paths


def save(folder, name, src):
    root, ext = os.path.splitext(name)
    n = 0
    while True:
        dest = folder / (name if not n else f"{root} ({n}){ext}")
        try:
            if isinstance(src, Path):
                dest.symlink_to(src)
            else:
                with dest.open("xb") as f:
                    try:
                        f.write(src)
                        f.flush()
                    except OSError:
                        dest.unlink()
                        raise
            return
        except FileExistsError:
            n += 1


def main(mode, folder, uris=None):
    images, paths = resolve(uris.encode(), "text/uri-list") if uris else selection()
    if mode == "probe":
        print("image" if images else "", "link" if paths else "")
    elif mode == "link" and paths:
        for p in paths:
            save(Path(folder), p.name, p)
    elif mode == "image" and images:
        for ext, data in images:
            save(Path(folder), time.strftime("img_%Y-%m-%d_%H-%M-%S.") + ext, data)
    else:
        raise ValueError("剪贴板内容已变化或无法读取")


if __name__ == "__main__":
    try:
        main(*sys.argv[1:])
    except (OSError, ValueError, OverflowError) as e:
        if sys.argv[1] != "probe":
            sp.run(["notify-send", "粘贴失败", str(e)], check=False)
        sys.exit(1)
