#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Register (or unregister) MiniScratch as a native Non-Steam App in SteamOS Gaming Mode UI.

- Pure Python 3 stdlib only (no pip packages required on stock SteamOS!)
- Safely parses & updates Steam binary `shortcuts.vdf` (creating `.bak` backup first)
- Generates crisp custom Steam Deck Library artwork PNGs (`<appid>p.png`, `<appid>.png`,
  `<appid>_hero.png`, `<appid>_logo.png`, plus square `miniscratch_icon.png`)
"""

from __future__ import annotations

import argparse
import math
import shutil
import struct
import sys
import zlib
from pathlib import Path
from typing import Any

# ==============================================================================
# Binary VDF Parser & Serializer (Steam `shortcuts.vdf` spec)
# ==============================================================================
TYPE_MAP = 0x00
TYPE_STRING = 0x01
TYPE_INT32 = 0x02
TYPE_END = 0x08


def _read_cstr(data: bytes, offset: int) -> tuple[str, int]:
    end = data.index(0, offset)
    return data[offset:end].decode("utf-8", errors="replace"), end + 1


def parse_binary_vdf(data: bytes) -> dict[str, Any]:
    if not data:
        return {"shortcuts": {}}

    def parse_map(offset: int) -> tuple[dict[str, Any], int]:
        out: dict[str, Any] = {}
        while offset < len(data):
            tag = data[offset]
            offset += 1
            if tag == TYPE_END:
                return out, offset
            key, offset = _read_cstr(data, offset)
            if tag == TYPE_MAP:
                val, offset = parse_map(offset)
                out[key] = val
            elif tag == TYPE_STRING:
                val, offset = _read_cstr(data, offset)
                out[key] = val
            elif tag == TYPE_INT32:
                val = struct.unpack_from("<I", data, offset)[0]
                offset += 4
                out[key] = val
            else:
                raise ValueError(f"Unsupported VDF tag 0x{tag:02x} at offset {offset - 1}")
        return out, offset

    parsed, _ = parse_map(0)
    return parsed


def dump_binary_vdf(root: dict[str, Any]) -> bytes:
    buf = bytearray()

    def write_map(mapping: dict[str, Any]) -> None:
        for k, v in mapping.items():
            key_bytes = k.encode("utf-8") + b"\x00"
            if isinstance(v, dict):
                buf.append(TYPE_MAP)
                buf.extend(key_bytes)
                write_map(v)
                buf.append(TYPE_END)
            elif isinstance(v, int):
                buf.append(TYPE_INT32)
                buf.extend(key_bytes)
                buf.extend(struct.pack("<I", v & 0xFFFFFFFF))
            else:
                buf.append(TYPE_STRING)
                buf.extend(key_bytes)
                buf.extend(str(v).encode("utf-8") + b"\x00")

    write_map(root)
    buf.append(TYPE_END)
    return bytes(buf)


def compute_steam_shortcut_appid(exe_quoted: str, app_name: str) -> int:
    crc = zlib.crc32((exe_quoted + app_name).encode("utf-8")) & 0xFFFFFFFF
    return (crc | 0x80000000) & 0xFFFFFFFF


# ==============================================================================
# Pure-Stdlib PNG Artwork Generator for SteamOS Gaming Mode Library
# ==============================================================================
def _png_chunk(chunk_type: bytes, payload: bytes) -> bytes:
    crc = zlib.crc32(chunk_type + payload) & 0xFFFFFFFF
    return struct.pack(">I", len(payload)) + chunk_type + payload + struct.pack(">I", crc)


def write_rgba_png(path: Path, width: int, height: int, rgba: bytearray) -> None:
    raw = bytearray()
    stride = width * 4
    for y in range(height):
        raw.append(0)  # Filter type 0 (None)
        raw.extend(rgba[y * stride : (y + 1) * stride])

    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    png = b"\x89PNG\r\n\x1a\n" + _png_chunk(b"IHDR", ihdr) + _png_chunk(b"IDAT", zlib.compress(bytes(raw), 6)) + _png_chunk(b"IEND", b"")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(png)


def _blend_pixel(buf: bytearray, w: int, h: int, x: int, y: int, r: int, g: int, b: int, a: int) -> None:
    if x < 0 or y < 0 or x >= w or y >= h or a <= 0:
        return
    idx = (y * w + x) * 4
    if a >= 255:
        buf[idx] = r
        buf[idx + 1] = g
        buf[idx + 2] = b
        buf[idx + 3] = 255
        return
    inv = 255 - a
    buf[idx] = (r * a + buf[idx] * inv) // 255
    buf[idx + 1] = (g * a + buf[idx + 1] * inv) // 255
    buf[idx + 2] = (b * a + buf[idx + 2] * inv) // 255
    buf[idx + 3] = min(255, a + (buf[idx + 3] * inv) // 255)


def _draw_circle(buf: bytearray, w: int, h: int, cx: float, cy: float, radius: float,
                 color: tuple[int, int, int, int], ring_width: float = 0.0) -> None:
    x0 = max(0, int(cx - radius - 2))
    x1 = min(w - 1, int(cx + radius + 2))
    y0 = max(0, int(cy - radius - 2))
    y1 = min(h - 1, int(cy + radius + 2))
    r_inner = max(0.0, radius - ring_width) if ring_width > 0.0 else 0.0
    cr, cg, cb, ca = color
    for y in range(y0, y1 + 1):
        dy = y - cy
        for x in range(x0, x1 + 1):
            dx = x - cx
            dist = math.hypot(dx, dy)
            if ring_width > 0.0:
                if r_inner <= dist <= radius:
                    _blend_pixel(buf, w, h, x, y, cr, cg, cb, ca)
            elif dist <= radius:
                _blend_pixel(buf, w, h, x, y, cr, cg, cb, ca)


def _draw_rect(buf: bytearray, w: int, h: int, x0: int, y0: int, rw: int, rh: int,
               color: tuple[int, int, int, int]) -> None:
    cr, cg, cb, ca = color
    for y in range(max(0, y0), min(h, y0 + rh)):
        for x in range(max(0, x0), min(w, x0 + rw)):
            _blend_pixel(buf, w, h, x, y, cr, cg, cb, ca)


def render_miniscratch_card(path: Path, width: int, height: int, transparent_bg: bool = False) -> None:
    buf = bytearray(width * height * 4)
    if not transparent_bg:
        # Deep carbon background with subtle amber/cyan diagonal battle glow
        for y in range(height):
            yf = y / max(1, height - 1)
            for x in range(width):
                xf = x / max(1, width - 1)
                idx = (y * width + x) * 4
                buf[idx] = min(255, int(9 + 24 * (1.0 - xf) * (1.0 - yf)))
                buf[idx + 1] = min(255, int(11 + 18 * xf * (1.0 - yf) + 8 * (1.0 - yf)))
                buf[idx + 2] = min(255, int(15 + 32 * xf))
                buf[idx + 3] = 255

    cx = width * 0.5
    cy = height * (0.44 if not transparent_bg else 0.5)
    rad = min(width, height) * (0.31 if not transparent_bg else 0.40)

    # Vinyl platter body + grooves + amber/cyan glowing rim + marker needle
    _draw_circle(buf, width, height, cx, cy, rad, (13, 17, 24, 245))
    _draw_circle(buf, width, height, cx, cy, rad, (255, 107, 0, 255), ring_width=max(3.0, rad * 0.08))
    _draw_circle(buf, width, height, cx, cy, rad * 0.80, (40, 49, 66, 200), ring_width=2.0)
    _draw_circle(buf, width, height, cx, cy, rad * 0.62, (0, 229, 255, 170), ring_width=2.0)
    _draw_circle(buf, width, height, cx, cy, rad * 0.32, (255, 107, 0, 255))
    _draw_circle(buf, width, height, cx, cy, rad * 0.09, (9, 11, 15, 255))

    # Crisp 12-o'clock white cue sticker line
    nw = max(4, int(rad * 0.09))
    nh = max(12, int(rad * 0.62))
    _draw_rect(buf, width, height, int(cx - nw // 2), int(cy - rad * 0.94), nw, nh, (243, 246, 251, 255))

    if not transparent_bg:
        # Glowing battle crossfader bar beneath the vinyl platter
        slot_w = int(min(width * 0.56, rad * 2.2))
        slot_h = max(6, int(height * 0.025))
        slot_x = int(cx - slot_w // 2)
        slot_y = int(cy + rad * 1.24)
        _draw_rect(buf, width, height, slot_x, slot_y, slot_w, slot_h, (40, 49, 66, 255))
        cap_w = max(14, int(slot_w * 0.16))
        cap_h = max(16, int(slot_h * 2.6))
        _draw_rect(buf, width, height, int(cx - cap_w // 2), int(slot_y - (cap_h - slot_h) // 2),
                   cap_w, cap_h, (16, 232, 138, 255))
        _draw_rect(buf, width, height, int(cx - 2), int(slot_y - (cap_h - slot_h) // 2) + 2,
                   4, max(4, cap_h - 4), (9, 11, 15, 255))

    write_rgba_png(path, width, height, buf)


def generate_artwork_bundle(grid_dir: Path, icon_path: Path, appid: int) -> None:
    if not icon_path.exists():
        render_miniscratch_card(icon_path, 128, 128, transparent_bg=False)
    render_miniscratch_card(grid_dir / f"{appid}p.png", 300, 450, transparent_bg=False)
    render_miniscratch_card(grid_dir / f"{appid}.png", 460, 215, transparent_bg=False)
    render_miniscratch_card(grid_dir / f"{appid}_hero.png", 960, 310, transparent_bg=False)
    render_miniscratch_card(grid_dir / f"{appid}_logo.png", 320, 120, transparent_bg=True)


# ==============================================================================
# Steam Userdata Registration
# ==============================================================================
def find_steam_userdata_dirs(explicit_root: Path | None) -> list[Path]:
    candidates = [explicit_root] if explicit_root else [
        Path.home() / ".local/share/Steam/userdata",
        Path.home() / ".steam/steam/userdata",
    ]
    found: list[Path] = []
    seen: set[Path] = set()
    for base in candidates:
        if base is None or not base.is_dir():
            continue
        real_base = base.resolve()
        if real_base in seen:
            continue
        seen.add(real_base)
        for child in sorted(real_base.iterdir()):
            if child.is_dir() and child.name.isdigit() and child.name != "0":
                found.append(child)
    return found


def register_for_account(account_dir: Path, launcher_path: Path, install_dir: Path,
                         icon_path: Path, app_name: str, uninstall: bool) -> tuple[int, bool]:
    cfg_dir = account_dir / "config"
    cfg_dir.mkdir(parents=True, exist_ok=True)
    vdf_path = cfg_dir / "shortcuts.vdf"
    grid_dir = cfg_dir / "grid"

    data = vdf_path.read_bytes() if vdf_path.is_file() else b""
    parsed = parse_binary_vdf(data)
    shortcuts = parsed.get("shortcuts", {})
    if not isinstance(shortcuts, dict):
        shortcuts = {}

    exe_quoted = f'"{launcher_path}"'
    start_dir_quoted = f'"{install_dir}"'
    appid = compute_steam_shortcut_appid(exe_quoted, app_name)

    existing_items: list[dict[str, Any]] = []
    for k in sorted(shortcuts.keys(), key=lambda s: int(s) if s.isdigit() else 999999):
        entry = shortcuts[k]
        if isinstance(entry, dict):
            existing_items.append(entry)

    def is_miniscratch(entry: dict[str, Any]) -> bool:
        name = str(entry.get("AppName", entry.get("appname", ""))).strip().lower()
        exe = str(entry.get("Exe", entry.get("exe", ""))).lower()
        return name == app_name.lower() or "miniscratch" in exe

    if uninstall:
        filtered = [e for e in existing_items if not is_miniscratch(e)]
        changed = len(filtered) != len(existing_items)
        if changed and vdf_path.is_file():
            shutil.copy2(vdf_path, vdf_path.with_suffix(".vdf.bak"))
            rebuilt = {"shortcuts": {str(i): e for i, e in enumerate(filtered)}}
            vdf_path.write_bytes(dump_binary_vdf(rebuilt))
        return appid, changed

    entry = {
        "appid": appid,
        "AppName": app_name,
        "Exe": exe_quoted,
        "StartDir": start_dir_quoted,
        "icon": str(icon_path),
        "ShortcutPath": "",
        "LaunchOptions": "",
        "IsHidden": 0,
        "AllowDesktopConfig": 1,
        "AllowOverlay": 1,
        "OpenVR": 0,
        "Devkit": 0,
        "DevkitGameID": "",
        "DevkitOverrideAppID": 0,
        "LastPlayTime": 0,
        "FlatpakAppID": "",
        "tags": {"0": "Portablism", "1": "Music"},
    }

    replaced = False
    for i, item in enumerate(existing_items):
        if is_miniscratch(item):
            existing_items[i] = entry
            replaced = True
            break
    if not replaced:
        existing_items.append(entry)

    if vdf_path.is_file():
        shutil.copy2(vdf_path, vdf_path.with_suffix(".vdf.bak"))

    rebuilt = {"shortcuts": {str(i): e for i, e in enumerate(existing_items)}}
    vdf_path.write_bytes(dump_binary_vdf(rebuilt))
    generate_artwork_bundle(grid_dir, icon_path, appid)
    return appid, True


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="Register MiniScratch in SteamOS Gaming Mode primary UI.")
    parser.add_argument("--install-dir", type=Path, default=Path.home() / ".local/share/MiniScratch")
    parser.add_argument("--launcher", type=Path, default=None)
    parser.add_argument("--icon", type=Path, default=None)
    parser.add_argument("--app-name", default="MiniScratch")
    parser.add_argument("--steam-userdata", type=Path, default=None,
                        help="Override Steam userdata root (useful for testing)")
    parser.add_argument("--uninstall", action="store_true")
    args = parser.parse_args(argv)

    install_dir = args.install_dir.expanduser().resolve()
    launcher = (args.launcher or (install_dir / "launch_steamdeck.sh")).expanduser().resolve()
    icon = (args.icon or (install_dir / "miniscratch_icon.png")).expanduser().resolve()

    accounts = find_steam_userdata_dirs(args.steam_userdata)
    if not accounts:
        print("[MiniScratch] No Steam userdata account directory found yet. "
              "Log into Steam once or pass --steam-userdata <path>.", file=sys.stderr)
        return 0

    for acc in accounts:
        appid, changed = register_for_account(acc, launcher, install_dir, icon, args.app_name, args.uninstall)
        verb = "Unregistered" if args.uninstall else "Registered"
        status = "updated" if changed else "unchanged"
        print(f"[MiniScratch] {verb} ({status}) in Steam account {acc.name} (AppID={appid})")

    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
