#!/usr/bin/env python3
"""Generate original Viceroy application icons (SVG, PNG, ICO, ICNS) without third-party dependencies."""

from __future__ import annotations

import math
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

ROOT_DIR = Path(__file__).resolve().parent


def clamp(v: float, lo: float = 0.0, hi: float = 1.0) -> float:
    return lo if v < lo else (hi if v > hi else v)


def smoothstep(edge0: float, edge1: float, x: float) -> float:
    t = clamp((x - edge0) / (edge1 - edge0))
    return t * t * (3.0 - 2.0 * t)


def lerp(a: float, b: float, t: float) -> float:
    return a + (b - a) * t


def blend(dst: tuple[float, float, float, float],
          src: tuple[float, float, float, float]) -> tuple[float, float, float, float]:
    sr, sg, sb, sa = src
    dr, dg, db, da = dst
    out_a = sa + da * (1.0 - sa)
    if out_a <= 1e-6:
        return (0.0, 0.0, 0.0, 0.0)
    r = (sr * sa + dr * da * (1.0 - sa)) / out_a
    g = (sg * sa + dg * da * (1.0 - sa)) / out_a
    b = (sb * sa + db * da * (1.0 - sa)) / out_a
    return (r, g, b, out_a)


def dist_segment(px: float, py: float, ax: float, ay: float, bx: float, by: float) -> float:
    abx = bx - ax
    aby = by - ay
    apx = px - ax
    apy = py - ay
    ab_len2 = abx * abx + aby * aby
    if ab_len2 <= 1e-9:
        return math.hypot(apx, apy)
    t = clamp((apx * abx + apy * aby) / ab_len2)
    return math.hypot(px - (ax + t * abx), py - (ay + t * aby))


def dist_rounded_box(px: float, py: float, half_w: float, half_h: float, radius: float) -> float:
    qx = abs(px) - (half_w - radius)
    qy = abs(py) - (half_h - radius)
    return math.hypot(max(qx, 0.0), max(qy, 0.0)) + min(max(qx, qy), 0.0) - radius


def point_in_triangle(px: float, py: float,
                      ax: float, ay: float,
                      bx: float, by: float,
                      cx: float, cy: float) -> float:
    """Signed edge distance (negative inside)."""
    edges = [
        (ax, ay, bx, by),
        (bx, by, cx, cy),
        (cx, cy, ax, ay),
    ]
    # Compute centroid to orient outward normals consistently
    gx = (ax + bx + cx) / 3.0
    gy = (ay + by + cy) / 3.0
    d_max = -1e9
    for x1, y1, x2, y2 in edges:
        ex, ey = x2 - x1, y2 - y1
        ln = math.hypot(ex, ey)
        nx, ny = ey / ln, -ex / ln
        if (gx - x1) * nx + (gy - y1) * ny > 0:
            nx, ny = -nx, -ny
        sd = (px - x1) * nx + (py - y1) * ny
        if sd > d_max:
            d_max = sd
    return d_max


def render_rgba(size: int) -> bytes:
    """Render size x size RGBA icon in normalized [-1, 1] space."""
    aa = 2.0 / size  # 1px antialiasing band
    pixels = bytearray(size * size * 4)

    for iy in range(size):
        # Normalized coordinates in [-1, 1]
        ny = (iy + 0.5) / size * 2.0 - 1.0
        for ix in range(size):
            nx = (ix + 0.5) / size * 2.0 - 1.0
            col = (0.0, 0.0, 0.0, 0.0)

            # 1. Rounded shield / tile background (colonial deep navy to slate gradient)
            box_d = dist_rounded_box(nx, ny, 0.90, 0.90, 0.22)
            bg_alpha = 1.0 - smoothstep(-aa, aa, box_d)
            if bg_alpha > 0.0:
                grad = clamp(0.5 - 0.5 * ny + 0.15 * (1.0 - math.hypot(nx, ny)))
                bg_r = lerp(0.055, 0.125, grad)
                bg_g = lerp(0.115, 0.235, grad)
                bg_b = lerp(0.220, 0.420, grad)
                col = blend(col, (bg_r, bg_g, bg_b, bg_alpha))

                # Subtle inner bevel / parchment gold rim
                rim_d = abs(box_d + 0.065) - 0.022
                rim_alpha = (1.0 - smoothstep(-aa, aa, rim_d)) * bg_alpha
                if rim_alpha > 0.0:
                    rim_shade = clamp(0.65 - 0.35 * ny)
                    col = blend(col, (lerp(0.62, 0.90, rim_shade),
                                      lerp(0.45, 0.71, rim_shade),
                                      lerp(0.16, 0.28, rim_shade),
                                      rim_alpha))

            # 2. Outer compass rose ring
            r = math.hypot(nx, ny)
            ring_d = abs(r - 0.62) - 0.028
            ring_alpha = 1.0 - smoothstep(-aa, aa, ring_d)
            if ring_alpha > 0.0:
                ring_hi = clamp(0.6 - 0.4 * ny)
                col = blend(col, (lerp(0.58, 0.92, ring_hi),
                                  lerp(0.42, 0.74, ring_hi),
                                  lerp(0.14, 0.30, ring_hi),
                                  ring_alpha * 0.95))

            # 3. Four cardinal compass needles (N/S/E/W parchment cream & crimson-gold)
            cardinal_pts = [
                ((0.0, -0.78), (-0.075, -0.50), (0.075, -0.50), (0.93, 0.88, 0.73)),
                ((0.0,  0.78), (-0.075,  0.50), (0.075,  0.50), (0.76, 0.65, 0.46)),
                (( 0.78, 0.0), ( 0.50, -0.075), ( 0.50,  0.075), (0.82, 0.72, 0.52)),
                ((-0.78, 0.0), (-0.50, -0.075), (-0.50,  0.075), (0.82, 0.72, 0.52)),
            ]
            for (x1, y1), (x2, y2), (x3, y3), rgb in cardinal_pts:
                td = point_in_triangle(nx, ny, x1, y1, x2, y2, x3, y3)
                ta = 1.0 - smoothstep(-aa, aa, td)
                if ta > 0.0:
                    col = blend(col, (rgb[0], rgb[1], rgb[2], ta))

            # 4. Bold gold 'V' emblem at the center with dark drop shadow
            d_left_sh = dist_segment(nx - 0.02, ny - 0.03, -0.34, -0.34, 0.0, 0.42) - 0.088
            d_right_sh = dist_segment(nx - 0.02, ny - 0.03, 0.34, -0.34, 0.0, 0.42) - 0.088
            d_sh = min(d_left_sh, d_right_sh)
            sh_a = (1.0 - smoothstep(-aa, aa, d_sh)) * 0.55
            if sh_a > 0.0:
                col = blend(col, (0.02, 0.04, 0.08, sh_a))

            d_left = dist_segment(nx, ny, -0.34, -0.34, 0.0, 0.42) - 0.085
            d_right = dist_segment(nx, ny, 0.34, -0.34, 0.0, 0.42) - 0.085
            d_v = min(d_left, d_right)
            v_alpha = 1.0 - smoothstep(-aa, aa, d_v)
            if v_alpha > 0.0:
                hi = clamp(0.65 - 0.55 * ny)
                vr = lerp(0.76, 0.99, hi)
                vg = lerp(0.54, 0.84, hi)
                vb = lerp(0.14, 0.34, hi)
                # Crimson colonial accent along center spine
                col = blend(col, (vr, vg, vb, v_alpha))

            idx = (iy * size + ix) * 4
            pixels[idx] = int(clamp(col[0]) * 255.0 + 0.5)
            pixels[idx + 1] = int(clamp(col[1]) * 255.0 + 0.5)
            pixels[idx + 2] = int(clamp(col[2]) * 255.0 + 0.5)
            pixels[idx + 3] = int(clamp(col[3]) * 255.0 + 0.5)

    return bytes(pixels)


def encode_png(size: int, rgba: bytes) -> bytes:
    """Encode RGBA buffer as an uncompressed/zlib PNG."""
    stride = size * 4
    raw = bytearray()
    for y in range(size):
        raw.append(0)  # Filter type 0 (None)
        raw.extend(rgba[y * stride:(y + 1) * stride])

    def chunk(chunk_type: bytes, data: bytes) -> bytes:
        crc = zlib.crc32(chunk_type + data) & 0xFFFFFFFF
        return struct.pack(">I", len(data)) + chunk_type + data + struct.pack(">I", crc)

    ihdr = struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)
    idat = zlib.compress(bytes(raw), level=9)
    return (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", ihdr)
        + chunk(b"IDAT", idat)
        + chunk(b"IEND", b"")
    )


def build_ico(png_by_size: dict[int, bytes]) -> bytes:
    """Pack PNG-encoded icon frames into a Windows .ico container."""
    sizes = sorted(png_by_size.keys())
    header = struct.pack("<HHH", 0, 1, len(sizes))
    offset = 6 + 16 * len(sizes)
    entries = bytearray()
    payload = bytearray()
    for s in sizes:
        data = png_by_size[s]
        dim = 0 if s >= 256 else s
        entries.extend(struct.pack("<BBBBHHII", dim, dim, 0, 0, 1, 32, len(data), offset))
        payload.extend(data)
        offset += len(data)
    return header + bytes(entries) + bytes(payload)


def write_svg(path: Path) -> None:
    svg = """<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 256 256">
  <defs>
    <linearGradient id="navyBg" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0%" stop-color="#203c6b"/>
      <stop offset="100%" stop-color="#0e1d38"/>
    </linearGradient>
    <linearGradient id="goldRim" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0%" stop-color="#e5b547"/>
      <stop offset="100%" stop-color="#9e7329"/>
    </linearGradient>
    <linearGradient id="vGold" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0%" stop-color="#fcd657"/>
      <stop offset="100%" stop-color="#c28a24"/>
    </linearGradient>
  </defs>
  <rect x="12" y="12" width="232" height="232" rx="34" fill="url(#navyBg)"/>
  <rect x="20" y="20" width="216" height="216" rx="28" fill="none" stroke="url(#goldRim)" stroke-width="5.5"/>
  <circle cx="128" cy="128" r="79" fill="none" stroke="url(#goldRim)" stroke-width="7"/>
  <!-- Cardinal compass points -->
  <polygon points="128,28 118,64 138,64" fill="#ede0ba"/>
  <polygon points="128,228 118,192 138,192" fill="#c2a675"/>
  <polygon points="228,128 192,118 192,138" fill="#d1b885"/>
  <polygon points="28,128 64,118 64,138" fill="#d1b885"/>
  <!-- Drop shadow + Gold V -->
  <path d="M87 87 L131 186 L174 87" fill="none" stroke="#050a14" stroke-opacity="0.55" stroke-width="22" stroke-linecap="round" stroke-linejoin="round"/>
  <path d="M84 84 L128 182 L172 84" fill="none" stroke="url(#vGold)" stroke-width="21" stroke-linecap="round" stroke-linejoin="round"/>
</svg>
"""
    path.write_text(svg, encoding="utf-8")


def main() -> int:
    write_svg(ROOT_DIR / "viceroy.svg")

    png_by_size: dict[int, bytes] = {}
    for s in (16, 32, 48, 64, 128, 256, 512):
        rgba = render_rgba(s)
        png_by_size[s] = encode_png(s, rgba)

    (ROOT_DIR / "viceroy.png").write_bytes(png_by_size[256])

    ico_frames = {s: png_by_size[s] for s in (16, 32, 48, 256)}
    (ROOT_DIR / "viceroy.ico").write_bytes(build_ico(ico_frames))

    iconutil = shutil.which("iconutil")
    if sys.platform == "darwin" and iconutil:
        with tempfile.TemporaryDirectory() as tmpdir:
            iconset = Path(tmpdir) / "viceroy.iconset"
            iconset.mkdir()
            mapping = {
                "icon_16x16.png": 16,
                "icon_16x16@2x.png": 32,
                "icon_32x32.png": 32,
                "icon_32x32@2x.png": 64,
                "icon_128x128.png": 128,
                "icon_128x128@2x.png": 256,
                "icon_256x256.png": 256,
                "icon_256x256@2x.png": 512,
                "icon_512x512.png": 512,
            }
            for fname, sz in mapping.items():
                (iconset / fname).write_bytes(png_by_size[sz])
            subprocess.run(
                [iconutil, "-c", "icns", str(iconset), "-o", str(ROOT_DIR / "viceroy.icns")],
                check=True,
            )

    print("Generated icons in", ROOT_DIR)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
