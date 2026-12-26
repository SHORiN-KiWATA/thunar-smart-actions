import base64
import tempfile
import unittest
from pathlib import Path

from PIL import Image

from paste import resolve, save


class ClipboardTest(unittest.TestCase):
    def test_sources(self):
        with tempfile.TemporaryDirectory() as folder:
            dest = Path(folder)
            src = dest / "a b.png"
            Image.new("RGB", (4, 4)).save(src)
            data = src.read_bytes()
            encoded = base64.b64encode(data)
            for payload in (
                data,
                encoded,
                b'<img src="data:image/png;base64,' + encoded + b'">',
            ):
                self.assertEqual(
                    resolve(payload, "application/octet-stream"), ([("png", data)], [])
                )
            for text in (
                str(src),
                src.as_uri(),
                "copy\n" + src.as_uri(),
                '<img src="' + src.as_uri() + '">',
            ):
                self.assertEqual(
                    resolve(text.encode(), "text/plain"), ([("png", data)], [src])
                )
            mixed = src.as_uri() + "\r\n" + dest.as_uri()
            self.assertEqual(
                resolve(mixed.encode(), "text/uri-list"), ([], [src, dest])
            )
            save(dest, src.name, src)
            self.assertEqual((dest / "a b (1).png").readlink(), src)
            save(dest, src.name, data)
            self.assertEqual((dest / "a b (2).png").read_bytes(), data)
            self.assertEqual(src.read_bytes(), data)

    def test_negative(self):
        for payload in (
            b"ordinary text",
            b"file://remote/etc",
            b"data:image/png;base64,YWJj",
            b"wrong\n/etc",
            b"file:///missing/nonexistent",
        ):
            self.assertEqual(resolve(payload, "text/plain"), ([], []))


if __name__ == "__main__":
    unittest.main()
