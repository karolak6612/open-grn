#!/usr/bin/env python3
"""
@file grn_dump.py
@brief Container-level GRN 3D asset file inspector.

Inspects the GRN container structure:
- 64-byte signature at 0x00
- GrnHeader at 0x40 (MagicValue, HeaderSize, HeaderFormat)
- GrnSectionEntry table at 0x60 (0x14 bytes each)
- Per-section chunk stream (count at +0x00, GrnChunkEntry table at +0x10)

Decodes only container framing; chunk payload semantics (bones, meshes,
textures) are handled by dedicated decoders. No external library loading required;
works with any Python interpreter.

Usage:
    python tools/grn_dump.py <file.grn> [--json]
    python tools/grn_dump.py <file.grn> --strings 4
"""

import argparse
import json
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SIGNATURE_SRC = ROOT / "src" / "format" / "grn_signature.inc"

#: Human-readable section tags.
SECTION_TAG_NAMES = {
    0xCA5E0101: "SECTION_FOOTER",
    0xCA5E0102: "SECTION_HEADER_CHUNK",
    0xCA5E0103: "SECTION_PAYLOAD",
}

#: Human-readable chunk tags.
CHUNK_TAG_NAMES = {
    0xCA5E0200: "STRING_TABLE",
    0xCA5E0F03: "TYPES",
    0xCA5E0A01: "VECTOR_CHANNEL",
    0xCA5E0B01: "OBJECTS",
    0xCA5E0602: "MESHES",
    0xCA5E0507: "BONES",
    0xCA5E0304: "TEXTURE_SECTION",
    0xCA5E0D01: "MATERIALS",
    0xCA5E0C01: "FORMS",
    0xCA5E0E01: "ENTRIES",
    0xCA5E1205: "ANIMATIONS",
    0xCA5EFFFF: "FOOTER_SENTINEL",
}


def load_signature() -> bytes:
    """
    @brief Load the 64-byte GRN signature from the signature source file.
    @return 64-byte container signature.
    @throws RuntimeError if the source does not contain 64 bytes.
    """

    text = SIGNATURE_SRC.read_text(encoding="utf-8")
    hex_bytes = re.findall(r"0x([0-9A-Fa-f]{2})", text.split("{", 1)[1])
    sig = bytes(int(h, 16) for h in hex_bytes[:64])
    if len(sig) != 64:
        raise RuntimeError(
            f"expected 64 signature bytes from {SIGNATURE_SRC}, got {len(sig)}"
        )
    return sig


def tag_name(table: dict, tag: int) -> str:
    """
    @brief Lookup human-readable tag name.
    @param table Tag name table (e.g. SECTION_TAG_NAMES).
    @param tag Tag value.
    @return Name or "?" if unknown.
    """
    return table.get(tag, "?")


def find_strings(data: bytes, min_len: int = 4) -> list:
    """
    @brief Scan raw bytes for printable ASCII runs.
    @param data File bytes.
    @param min_len Minimum run length.
    @return List of dicts with offset and text.
    @note Unstructured byte scan, not scoped to StringTable record layout.
    """
    pattern = re.compile(rb"[\x20-\x7e]{%d,}" % max(1, min_len))
    out = []
    for m in pattern.finditer(data):
        out.append({"offset": m.start(), "text": m.group().decode("ascii")})
    return out


def dump(path: Path, strings_min_len: int = 0) -> dict:
    """
    @brief Dump container framing for a .grn file.
    @param path Path to .grn file.
    @param strings_min_len If >0, also scan for ASCII runs >= this length.
    @return Dict with file, size, signature_ok, header, sections and optional strings.
    """
    data = path.read_bytes()
    size = len(data)
    signature = load_signature()

    result = {"file": str(path), "size": size}

    if size < 0x60:
        result["error"] = f"file too small ({size} bytes) for even the signature+header"
        return result

    result["signature_ok"] = data[0x00:0x40] == signature

    magic = struct.unpack_from("<4I", data, 0x40)
    header_size, header_format = struct.unpack_from("<2I", data, 0x50)
    reserved = struct.unpack_from("<2I", data, 0x58)
    result["header"] = {
        "MagicValue": [hex(v) for v in magic],
        "section_count": magic[1],
        "HeaderSize": header_size,
        "HeaderSize_matches_file_size_minus_64": header_size == size - 64,
        "HeaderFormat": header_format,
        "Reserved": list(reserved),
    }

    count = magic[1]
    sections = []
    table_off = 0x60
    for i in range(count):
        off = table_off + i * 0x14
        tag, field4, offset, fieldc, field10 = struct.unpack_from("<5I", data, off)
        sections.append(
            {
                "index": i,
                "tag": hex(tag),
                "tag_name": tag_name(SECTION_TAG_NAMES, tag),
                "field4": field4,
                "offset": offset,
                "fieldC": hex(fieldc),
                "field10": field10,
            }
        )

    for i, sec in enumerate(sections):
        start = sec["offset"]
        end = sections[i + 1]["offset"] if i + 1 < len(sections) else size
        span = max(0, end - start)
        sec["span"] = span
        sec["chunks"] = []
        if span < 0x10 or start + 0x10 > size:
            continue
        chunk_count = struct.unpack_from("<I", data, start)[0]
        chunk_table_off = start + 0x10
        for c in range(chunk_count):
            coff = chunk_table_off + c * 0x0C
            if coff + 0x0C > size:
                sec["chunks"].append({"error": f"chunk table truncated at index {c}"})
                break
            ctag, cdata_off, cdata_size = struct.unpack_from("<3I", data, coff)
            sec["chunks"].append(
                {
                    "index": c,
                    "tag": hex(ctag),
                    "tag_name": tag_name(CHUNK_TAG_NAMES, ctag),
                    "data_offset": cdata_off,
                    "data_size": cdata_size,
                }
            )

    result["sections"] = sections

    if strings_min_len > 0:
        result["strings"] = find_strings(data, strings_min_len)

    return result


def print_human(result: dict) -> None:
    """
    @brief Print a human-readable dump to stdout.
    @param result Dict from dump().
    """
    print(f"{result['file']}  ({result['size']} bytes)")
    if "error" in result:
        print(f"  ERROR: {result['error']}")
        return
    print(f"  signature: {'OK' if result['signature_ok'] else 'MISMATCH'}")
    h = result["header"]
    print(
        f"  header: MagicValue={h['MagicValue']} sections={h['section_count']} "
        f"HeaderSize={h['HeaderSize']} "
        f"({'matches' if h['HeaderSize_matches_file_size_minus_64'] else 'MISMATCH vs'} "
        f"file_size-64) HeaderFormat={h['HeaderFormat']} Reserved={h['Reserved']}"
    )
    for sec in result["sections"]:
        print(
            f"  section[{sec['index']}] tag={sec['tag']} ({sec['tag_name']}) "
            f"offset=0x{sec['offset']:x} span={sec['span']} "
            f"chunks={len(sec['chunks'])}"
        )
        for ch in sec["chunks"]:
            if "error" in ch:
                print(f"      ERROR: {ch['error']}")
                continue
            print(
                f"      [{ch['index']:4d}] tag={ch['tag']} ({ch['tag_name']}) "
                f"data_offset=0x{ch['data_offset']:x} data_size={ch['data_size']}"
            )
    if "strings" in result:
        print(f"  strings (raw byte scan, {len(result['strings'])} found):")
        for s in result["strings"]:
            print(f"      0x{s['offset']:06x}  {s['text']!r}")


def main() -> int:
    """
    @brief CLI entry point.
    @return Exit code (0 on success, 1 on file not found or structural error).
    """
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("grn_file", type=Path, help="Path to .grn file")
    ap.add_argument("--json", action="store_true", help="emit JSON instead of text")
    ap.add_argument(
        "--strings",
        type=int,
        nargs="?",
        const=4,
        default=0,
        metavar="MIN_LEN",
        help="also report printable-ASCII runs >= MIN_LEN anywhere in the file",
    )
    args = ap.parse_args()

    if not args.grn_file.exists():
        print(f"no such file: {args.grn_file}", file=sys.stderr)
        return 1

    result = dump(args.grn_file, strings_min_len=args.strings)
    if args.json:
        print(json.dumps(result, indent=1))
    else:
        print_human(result)
    return 0 if "error" not in result else 1


if __name__ == "__main__":
    sys.exit(main())
