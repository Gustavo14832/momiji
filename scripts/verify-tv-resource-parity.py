#!/usr/bin/env python3
"""Compare compiled default app strings, plurals and arrays with the TV 1.2.1 APK."""
import argparse
import hashlib
from pathlib import Path
import re
import subprocess
import xml.etree.ElementTree as ET

REFERENCE_SHA256 = "4c5f1ccec1ab47ec90fa87f3f436f77fead9a198fc92608804faf4406c5e2c25"
RESOURCE_HEADER = re.compile(r"^    resource 0x[0-9a-fA-F]+ (\w+/\S+)")
CONFIG_HEADER = re.compile(r"^      \(([^)]*)\) (.*)")
TYPES = {"string": "string", "plurals": "plurals", "string-array": "array"}


def owned_resources(res_dir):
    names = set()
    for file in (res_dir / "values").glob("*.xml"):
        for entry in ET.parse(file).getroot():
            if entry.tag in TYPES:
                names.add(f"{TYPES[entry.tag]}/{entry.attrib['name']}")
    return names


def default_values(aapt2, apk, names):
    output = subprocess.check_output([aapt2, "dump", "resources", apk], text=True)
    values = {}
    key = None
    default_config = False
    for line in output.splitlines():
        header = RESOURCE_HEADER.match(line)
        if header:
            key = header[1]
            default_config = False
        elif line.startswith("  type "):
            key = None
        elif key in names:
            config = CONFIG_HEADER.match(line)
            if config:
                default_config = not config[1]
                if default_config:
                    values[key] = [config[2]]
            elif default_config:
                values[key].append(line)
    return values


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path, help="Original production APK")
    parser.add_argument("candidate", type=Path, help="Recovery build or linked resource fixture")
    parser.add_argument("--aapt2", default="aapt2")
    parser.add_argument("--res", type=Path, default=Path(__file__).resolve().parents[1]
                        / "android/app/src/main/res")
    args = parser.parse_args()
    if hashlib.sha256(args.reference.read_bytes()).hexdigest() != REFERENCE_SHA256:
        parser.error("Reference APK SHA-256 differs from 1.2.1-mibox")
    names = owned_resources(args.res)
    reference = default_values(args.aapt2, args.reference, names)
    candidate = default_values(args.aapt2, args.candidate, names)
    if not reference or not candidate:
        parser.error("No matching compiled app resources; check --res and aapt2")
    absent = sorted(reference.keys() - candidate.keys())
    changed = sorted(key for key in reference.keys() & candidate.keys()
                     if reference[key] != candidate[key])
    for key in absent:
        print(f"missing: {key}")
    for key in changed:
        print(f"changed: {key}")
    print(f"{len(reference)-len(absent)-len(changed)}/{len(reference)} reference resources match; "
          f"{len(candidate.keys()-reference.keys())} candidate resources have no reference")
    return int(bool(absent or changed))


if __name__ == "__main__":
    raise SystemExit(main())
