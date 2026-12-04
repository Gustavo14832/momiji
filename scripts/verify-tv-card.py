#!/usr/bin/env python3
"""Check the compiled TV card, focus drawables and launcher art against the 1.2.1 APK."""
import argparse
import hashlib
from pathlib import Path
import re
import subprocess

REFERENCE_SHA256 = "4c5f1ccec1ab47ec90fa87f3f436f77fead9a198fc92608804faf4406c5e2c25"
RESOURCES = ("layout/item_display_host", "drawable/tv_card_art", "drawable/tv_card_background",
             "drawable/tv_button_background", "drawable/ic_momiji_tv", "drawable/tv_banner",
             "drawable/tv_launcher_foreground")


class ResourceTable:
    def __init__(self, aapt2, apk):
        self.apk = apk
        self.aapt2 = aapt2
        self.names = {}
        self.files = {}
        name = None
        output = subprocess.check_output([aapt2, "dump", "resources", apk], text=True)
        for line in output.splitlines():
            header = re.match(r"^    resource (0x[0-9a-f]+) (\S+)", line)
            if header:
                name = header[2]
                self.names[header[1]] = name
            elif name in RESOURCES:
                entry = re.match(r"^      \(([^)]*)\) \(file\) (\S+) type=XML", line)
                if entry:
                    self.files[name, entry[1]] = entry[2]

    def tree(self, name, qualifier):
        file = self.files[name, qualifier]
        output = subprocess.check_output([self.aapt2, "dump", "xmltree", "--file",
                                          file, self.apk], text=True)
        nodes = []
        root_depth = None
        for line in output.splitlines():
            element = re.match(r"^( *)E: (\S+)", line)
            if element:
                depth = len(element[1])
                if root_depth is None:
                    root_depth = depth
                nodes.append((depth-root_depth, element[2], {}))
                continue
            attribute = re.match(r"^ *A: ([^(=]+)(?:\(0x[0-9a-f]+\))?=(.*)", line)
            if attribute:
                key, value = attribute.groups()
                if key.startswith("http://schemas.android.com/tools:"):
                    continue
                value = re.sub(r"0x7f[0-9a-f]{6}", lambda m: self.names[m[0]], value)
                nodes[-1][2][key] = value
        if not nodes:
            raise ValueError(f"Empty XML tree in {file}")
        return nodes


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("original", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("--aapt2", default="aapt2")
    args = parser.parse_args()
    if hashlib.sha256(args.original.read_bytes()).hexdigest() != REFERENCE_SHA256:
        parser.error("Reference APK SHA-256 differs from 1.2.1-mibox")
    original = ResourceTable(args.aapt2, args.original)
    candidate = ResourceTable(args.aapt2, args.candidate)
    failures = 0
    for name in RESOURCES:
        qualifier = "television" if name == "layout/item_display_host" else ""
        if (name, qualifier) not in candidate.files:
            print(f"{name} ({qualifier}): missing")
            failures += 1
        elif original.tree(name, "") != candidate.tree(name, qualifier):
            print(f"{name} ({qualifier}): differs")
            failures += 1
        else:
            print(f"{name}: matches")
    return int(failures > 0)


if __name__ == "__main__":
    raise SystemExit(main())
