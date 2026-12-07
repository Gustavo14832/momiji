#!/usr/bin/env python3
"""Check a TV APK offline. No key access, device access or installation."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import zipfile

PACKAGE = "io.github.gustavo14832.momiji.tv"
CERT = "64b03827285befa3d0be43eaaf5c6b295e8b379410f08d015ad1d2e85a509927"
REFERENCE = "4c5f1ccec1ab47ec90fa87f3f436f77fead9a198fc92608804faf4406c5e2c25"
ABIS = {"arm64-v8a": (2, 183), "armeabi-v7a": (1, 40)}
CORE = {"libchiaki-jni.so", "libtwilight-vulkan.so"}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def inspect_elf(data, abi):
    elf_class, machine = ABIS[abi]
    require(data[:6] == b"\x7fELF" + bytes([elf_class, 1]), "Wrong ELF class or endianness")
    require(struct.unpack_from("<HH", data, 16) == (3, machine), "Wrong ELF type or machine")
    wide = elf_class == 2
    offset = struct.unpack_from("<Q" if wide else "<I", data, 32 if wide else 28)[0]
    size, count = struct.unpack_from("<HH", data, 54 if wide else 42)
    fmt = "<IIQQQQQQ" if wide else "<IIIIIIII"
    require(size == struct.calcsize(fmt) and offset + count * size <= len(data), "Invalid ELF headers")
    loads = []
    for n in range(count):
        header = struct.unpack_from(fmt, data, offset + n * size)
        if header[0] == 1:
            file_offset, vaddr = header[2:4] if wide else header[1:3]
            align = header[-1]
            require(align >= 16384 and align & (align - 1) == 0 and (file_offset - vaddr) % align == 0,
                    f"PT_LOAD incompatible with 16 KB pages ({align=})")
            loads.append(align)
    require(loads, "Missing PT_LOAD")
    return loads


def native_libraries(apk):
    result = {}
    with zipfile.ZipFile(apk) as archive:
        names = archive.namelist()
        require(len(names) == len(set(names)), "Duplicate ZIP entry")
        for entry in names:
            if not (entry.startswith("lib/") and entry.endswith(".so")):
                continue
            parts = entry.split("/")
            require(len(parts) == 3 and parts[1] in ABIS, f"Unexpected native library {entry}")
            try:
                result[entry] = inspect_elf(archive.read(entry), parts[1])
            except (ValueError, struct.error) as err:
                raise ValueError(f"{entry}: {err}") from err
    for abi in ABIS:
        for name in CORE:
            require(f"lib/{abi}/{name}" in result, f"Missing {abi}/{name}")
    return result


def run(tool_dir, tool, *args):
    command = str(tool_dir / tool) if tool_dir else tool
    process = subprocess.run([command, *map(str, args)], text=True, capture_output=True,
                             env=dict(os.environ, LC_ALL="C"))
    if process.returncode:
        raise ValueError(f"{tool} failed ({process.returncode}): {(process.stderr or process.stdout).strip()}")
    return process.stdout


def inspect(apk, mode, tool_dir, previous_code=29, recovery_cert=None):
    with apk.open("rb") as stream:
        digest = hashlib.file_digest(stream, "sha256").hexdigest()
    badging = run(tool_dir, "aapt", "dump", "badging", apk)
    metadata = re.search(r"^package: name='([^']+)' versionCode='(\d+)' versionName='([^']+)'", badging, re.M)
    require(metadata, "Missing package metadata")
    package, code_string, version = metadata.groups()
    code = int(code_string)
    require(not re.search(r"^application-debuggable\b", badging, re.M), "APK is debuggable")
    recovery = mode == "recovery"
    require(package == PACKAGE + (".recovery" if recovery else ""), f"Wrong package {package}")
    if mode == "reference":
        require(digest == REFERENCE and code == 29 and version == "1.2.1-mibox", "Wrong reference APK")
    else:
        expected_version = {30: "1.2.2-recovery", 31: "1.2.3-recovery"}.get(code) if recovery else "1.2.2-mibox"
        require(version == expected_version and code > previous_code, f"Invalid upgrade version {version} ({code})")
    libraries = native_libraries(apk)
    run(tool_dir, "zipalign", "-c", "-P", "16", "4", apk)
    cert = None
    if not recovery or recovery_cert is not None:
        expected_cert = recovery_cert if recovery else CERT
        signing = run(tool_dir, "apksigner", "verify", "--verbose", "--print-certs", apk)
        signers = re.findall(r"^(?:Signer #\d+|V[\d.]+ Signer(?: #\d+)?:) certificate SHA-256 digest: ([A-Fa-f0-9]{64})$", signing, re.M)
        require(re.search(r"^Number of signers: 1$", signing, re.M) and
                {s.lower() for s in signers} == {expected_cert}, "Wrong or additional signer")
        cert = expected_cert
    return dict(mode=mode, package=package, versionCode=code, versionName=version, sha256=digest,
                certificateSha256=cert, nativeLoadAlignments=libraries)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=["reference", "recovery", "update"])
    parser.add_argument("apk", type=Path)
    parser.add_argument("--previous", type=Path, help="Original 1.2.1 APK, required for update")
    parser.add_argument("--highest-distributed-code", type=int, default=29)
    parser.add_argument("--tools", type=Path, help="Android SDK build-tools directory")
    parser.add_argument("--recovery-cert", help="Require this test signing certificate SHA-256 in recovery mode")
    args = parser.parse_args()
    if args.recovery_cert:
        args.recovery_cert = args.recovery_cert.lower()
        if args.mode != "recovery" or not re.fullmatch("[a-f0-9]{64}", args.recovery_cert) or args.recovery_cert == CERT:
            parser.error("--recovery-cert requires recovery mode and a test certificate distinct from production")
    if (args.mode == "update") != bool(args.previous):
        parser.error("update requires --previous; omit it for other modes")
    try:
        code = max(29, args.highest_distributed_code)
        if args.previous:
            inspect(args.previous, "reference", args.tools)
        print(json.dumps(inspect(args.apk, args.mode, args.tools, code, args.recovery_cert), indent=2))
    except (ValueError, OSError, zipfile.BadZipFile, struct.error) as err:
        sys.exit(f"Verification failed: {err}")


if __name__ == "__main__":
    main()
