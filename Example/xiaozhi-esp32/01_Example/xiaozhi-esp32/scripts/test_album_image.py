"""Host regression tests for the actual album decoder and its bundled codecs.

Run after IDF resolves components:
    python scripts/test_album_image.py --cc D:/mingw64/bin/gcc.exe
Only ESP allocation/logging/RTOS calls are stubbed; JPEG/libpng/zlib are real.
"""
import argparse
from pathlib import Path
import struct
import subprocess
import tempfile
import zlib

ROOT = Path(__file__).resolve().parents[1]


def png(width, height, depth, kind, rows, extra=b""):
    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, depth, kind, 0, 0, 0))
            + extra + chunk(b"IDAT", zlib.compress(b"".join(b"\0" + row for row in rows))) + chunk(b"IEND", b""))


def bmp(width, height, rows, top_down=False):
    stride = (width * 3 + 3) & ~3
    data = b"".join(b"".join(bytes(reversed(pixel)) for pixel in row).ljust(stride, b"\0")
                    for row in (rows if top_down else reversed(rows)))
    return (struct.pack("<2sIHHI", b"BM", 54 + len(data), 0, 0, 54)
            + struct.pack("<IiiHHIIiiII", 40, width, -height if top_down else height, 1, 24, 0, len(data), 0, 0, 0, 0) + data)


def reference(rows):
    palette = [(0, 0, 0), (255, 255, 255), (255, 0, 0), (0, 255, 0), (0, 0, 255), (255, 255, 0)]
    codes = [0, 1, 3, 6, 5, 2]
    h, w = len(rows), len(rows[0])
    rgb = [[list(pixel) for pixel in row] for row in rows]
    out = bytearray([0x11] * (((w + 1) // 2) * h))
    for y in range(h):
        for x in range(w):
            pixel = rgb[y][x]
            best = min(range(6), key=lambda i: sum((pixel[c] - palette[i][c]) ** 2 for c in range(3)))
            i = y * ((w + 1) // 2) + x // 2
            out[i] = ((out[i] & 0xf0) | codes[best]) if x & 1 else ((out[i] & 15) | (codes[best] << 4))
            error = [pixel[c] - palette[best][c] for c in range(3)]
            for dx, dy, weight in [(1, 0, 7), (-1, 1, 3), (0, 1, 5), (1, 1, 1)]:
                if 0 <= x + dx < w and y + dy < h:
                    target = rgb[y + dy][x + dx]
                    for c in range(3):
                        target[c] = max(0, min(255, target[c] + int(error[c] * weight / 16)))
    return bytes(out)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--cc", default="gcc")
    parser.add_argument("--image", type=Path, help="Also decode a user-supplied compatible image")
    args = parser.parse_args()
    deps = ROOT / "managed_components"
    jpg = deps / "espressif__esp_jpeg"
    libpng = deps / "espressif__libpng"
    libz = deps / "espressif__zlib" / "zlib"
    with tempfile.TemporaryDirectory(prefix="album-test-", dir=ROOT) as temporary:
        work = Path(temporary)
        headers = {
            "esp_err.h": '''#pragma once
#include <stdint.h>
#include <stddef.h>
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_FAIL -1
#define ESP_ERR_NO_MEM 1
#define ESP_ERR_INVALID_ARG 2
#define ESP_ERR_INVALID_SIZE 3
#define ESP_ERR_NOT_FOUND 4
#define ESP_ERR_NOT_SUPPORTED 5
''',
            "esp_log.h": "#define ESP_LOGI(...) ((void)0)\n#define ESP_LOGW(...) ((void)0)\n#define ESP_LOGE(...) ((void)0)\n",
            "esp_heap_caps.h": "#pragma once\n#include <stdlib.h>\n#define MALLOC_CAP_SPIRAM 1\n#define MALLOC_CAP_8BIT 2\n#define MALLOC_CAP_DEFAULT 0\n#define heap_caps_malloc(size, caps) malloc(size)\n",
            "esp_system.h": '#include <assert.h>\n#include <stdbool.h>\n#include <stdio.h>\n#include "esp_heap_caps.h"\n',
            "esp_rom_caps.h": "",
            "esp_check.h": '#define ESP_GOTO_ON_FALSE(a,b,c,tag,fmt,...) do { if (!(a)) { fprintf(stderr,fmt "\\n", ##__VA_ARGS__); ret=(b); goto c; } } while(0)\n#define ESP_RETURN_ON_FALSE(a,b,...) do { if (!(a)) return (b); } while(0)\n',
            "freertos/FreeRTOS.h": '#include "esp_heap_caps.h"\n',
            "freertos/task.h": "#define vTaskDelay(ticks) ((void)0)\n",
            "sdkconfig.h": "#define CONFIG_JD_SZBUF 512\n#define CONFIG_JD_FORMAT 0\n#define CONFIG_JD_FASTDECODE 0\n",
        }
        for name, text in headers.items():
            path = work / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text)
        (work / "runner.c").write_text('''#include <stdio.h>
#include <stdlib.h>
#include "album_image.h"
int main(int argc, char **argv) {
    unsigned w=atoi(argv[2]), h=atoi(argv[3]); size_t size=((w+1)/2)*h;
    unsigned char *out=malloc(size);
    int err=album_image_load(argv[1],out,size,w,h);
    if (!err) { FILE *f=fopen(argv[4],"wb"); fwrite(out,1,size,f); fclose(f); }
    if (err) fprintf(stderr,"decode error: %d\\n",err);
    free(out); return err ? 1 : 0;
}
''')
        # TJpgDec's Windows typedefs predate stdint.h, and the ESP adapter
        # assumes 32-bit size_t. Adjust only these ABI details in test copies.
        (work / "tjpgd.h").write_text((jpg / "tjpgd/tjpgd.h").read_text().replace("#if defined(_WIN32)", "#if 0"))
        (work / "tjpgd.c").write_text((jpg / "tjpgd/tjpgd.c").read_text())
        (work / "jpeg_decoder.c").write_text((jpg / "jpeg_decoder.c").read_text().replace(
            "static unsigned int jpeg_decode_in_cb", "static size_t jpeg_decode_in_cb").replace(
            "uint8_t *buff, unsigned int nbyte", "uint8_t *buff, size_t nbyte"))
        sources = [ROOT / "components/album_image/album_image.c", work / "runner.c", work / "jpeg_decoder.c", work / "tjpgd.c"]
        sources += [p for p in (libpng / "libpng").glob("*.c") if p.name not in ("example.c", "pngtest.c")]
        sources += [libz / (name + ".c") for name in "adler32 compress crc32 deflate infback inffast inflate inftrees trees uncompr zutil".split()]
        includes = [work, ROOT / "components/album_image", jpg / "include", jpg / "tjpgd", libpng, libpng / "libpng", libz]
        exe = work / "runner.exe"
        subprocess.run([args.cc, "-std=gnu11", "-O1", "-include", str(work / "sdkconfig.h"),
                        *["-I" + str(p) for p in includes], *map(str, sources), "-lm", "-o", str(exe)], check=True)
        count = 0

        def check(name, data, w=1, h=1, expected=None, valid=True):
            nonlocal count
            file, output = work / name, work / "output.bin"
            file.write_bytes(data)
            output.unlink(missing_ok=True)
            result = subprocess.run([str(exe), str(file), str(w), str(h), str(output)], capture_output=True)
            assert (result.returncode == 0) == valid, (name, result.stderr.decode(errors="replace"))
            if valid:
                packed = output.read_bytes()
                assert len(packed) == ((w + 1) // 2) * h, name
                assert all((b >> 4) in (0, 1, 2, 3, 5, 6) and (b & 15) in (0, 1, 2, 3, 5, 6) for b in packed), name
                if expected is not None:
                    assert packed == expected, (name, packed[:16], expected[:16])
            else:
                assert not output.exists(), name
            count += 1

        colors = [(0, 0, 0), (255, 255, 255), (255, 0, 0), (0, 255, 0), (0, 0, 255), (255, 255, 0)]
        for i, color in enumerate(colors):
            check(f"color{i}.PNG", png(1, 1, 8, 2, [bytes(color)]), 400, 400,
                  bytes([([0, 1, 3, 6, 5, 2][i] * 17)]) * 80000)
        rows = [[colors[0], colors[2], colors[4]], [colors[1], colors[3], colors[5]]]
        for top_down in (False, True):
            check(f"padded{top_down}.bmp", bmp(3, 2, rows, top_down), 3, 2, reference(rows))
        gradient = [[(v, v, v) for v in range(0, 256, 17)] for _ in range(6)]
        check("gradient.bmp", bmp(16, 6, gradient), 16, 6, reference(gradient))
        check("transparent.png", png(1, 1, 8, 6, [b"\xff\x00\x00\x00"]), expected=b"\x11")
        check("transparent16.png", png(1, 1, 16, 6, [b"\xff\xff\0\0\0\0\0\0"]), expected=b"\x11")
        check("gray.png", png(1, 1, 1, 0, [b"\x80"]), expected=b"\x11")
        check("gray16.png", png(1, 1, 16, 0, [b"\xff\xff"]), expected=b"\x11")
        def chunk(tag, data):
            return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data))
        check("palette.png", png(1, 1, 8, 3, [b"\0"], chunk(b"PLTE", b"\xff\0\0")), expected=b"\x31")
        check("palette_alpha.png", png(1, 1, 8, 3, [b"\0"], chunk(b"PLTE", b"\xff\0\0") + chunk(b"tRNS", b"\0")), expected=b"\x11")
        check("jpeg.JPG", (jpg / "test_apps/main/logo.jpg").read_bytes(), 400, 400)
        check("mjpeg_without_huffman.jpg", (jpg / "test_apps/main/usb_camera.jpg").read_bytes(), valid=False)
        interlaced = (libpng / "libpng/pngtest.png").read_bytes()
        assert interlaced[28] == 1
        check("interlaced.png", interlaced, 400, 400)
        check("unknown.bin", b"unknown", valid=False)
        check("truncated.bmp", bmp(3, 2, rows)[:-5], valid=False)
        check("truncated.png", png(1, 1, 8, 2, [b"\0\0\0"])[:-15], valid=False)
        check("truncated.jpg", b"\xff\xd8\xff\xe0\xff\xff", valid=False)
        check("oversized.png", png(1700, 1, 8, 2, [bytes(5100)]), valid=False)
        if args.image:
            check("user_image" + args.image.suffix, args.image.read_bytes(), 400, 400)
        print(f"PASS: {count} real-codec cases, scaling, six panel codes, BMP row orientation/padding, PNG transparency/palette/grayscale, JPEG, dithering and malformed inputs")


if __name__ == "__main__":
    main()
