"""Check every 64-bit native library in a Meet APK for 16 KiB page support."""

import argparse
from pathlib import Path
import struct
import zipfile


PAGE_SIZE = 16 * 1024
PT_LOAD = 1
MACHINES = {"arm64-v8a": 183, "x86_64": 62}


def check_elf(data, abi):
    # The two Android ABIs supported by Meet both use little-endian ELF64.
    if data[:6] != b"\x7fELF\x02\x01" or struct.unpack_from("<H", data, 18)[0] != MACHINES[abi]:
        raise ValueError(f"expected a {abi} shared library")
    offset = struct.unpack_from("<Q", data, 32)[0]
    entry_size, count = struct.unpack_from("<HH", data, 54)
    if entry_size < 56 or offset + entry_size * count > len(data):
        raise ValueError("invalid ELF program header table")
    loads = 0
    for i in range(count):
        kind, _, file_offset, address, _, _, _, alignment = struct.unpack_from(
            "<II6Q", data, offset + i * entry_size
        )
        if kind != PT_LOAD:
            continue
        loads += 1
        if alignment < PAGE_SIZE or alignment & (alignment - 1):
            raise ValueError(f"LOAD segment {i} has alignment {alignment}")
        if (address - file_offset) % PAGE_SIZE:
            raise ValueError(f"LOAD segment {i} has incompatible file and memory offsets")
    if not loads:
        raise ValueError("no LOAD segments")


def check_apk(path, abi):
    errors = []
    with zipfile.ZipFile(path) as apk, path.open("rb") as raw:
        libraries = [entry for entry in apk.infolist() if entry.filename.endswith(".so")]
        for entry in libraries:
            try:
                if not entry.filename.startswith(f"lib/{abi}/"):
                    raise ValueError(f"expected a single-ABI {abi} APK")
                # Stored libraries can be mapped directly from the ZIP file.
                if entry.compress_type == zipfile.ZIP_STORED:
                    raw.seek(entry.header_offset + 26)
                    name_size, extra_size = struct.unpack("<HH", raw.read(4))
                    if (raw.tell() + name_size + extra_size) % PAGE_SIZE:
                        raise ValueError("uncompressed library is not ZIP-aligned")
                check_elf(apk.read(entry), abi)
            except (ValueError, struct.error) as exc:
                errors.append(f"{entry.filename}: {exc}")
        for name in (f"libqt_livekit_meet_{abi}.so", "liblivekitclient.so"):
            if f"lib/{abi}/{name}" not in apk.namelist():
                errors.append(f"missing {name}")
    if errors:
        raise SystemExit("\n".join(errors))
    print(f"{path.name} passed 16 KiB alignment checks for {len(libraries)} {abi} libraries")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("apk", type=Path)
    parser.add_argument("--abi", choices=MACHINES, default="arm64-v8a")
    args = parser.parse_args()
    check_apk(args.apk, args.abi)
