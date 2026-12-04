#!/usr/bin/env python3
"""Static checks for localized arguments, Android keycodes and TV focus links."""
from collections import Counter
from pathlib import Path
import re
import unittest
import xml.etree.ElementTree as ET

RES = Path(__file__).resolve().parents[1] / "android/app/src/main/res"
ANDROID = "{http://schemas.android.com/apk/res/android}"
FORMAT = re.compile(r"%(?:(\d+)\$)?[-+#, 0(]*\d*(?:\.\d+)?([a-zA-Z%])")


def resources(folder):
    result = {}
    for path in sorted((RES / folder).glob("*.xml")):
        for node in ET.parse(path).getroot():
            if node.tag in {"string", "string-array", "plurals"}:
                key = (node.tag, node.attrib["name"])
                if key in result:
                    raise ValueError(f"Repeated {key} in {folder}")
                result[key] = node
    return result


def signature(node):
    if node.get("formatted") == "false":
        return Counter()
    args = Counter()
    implicit = 0
    for index, kind in FORMAT.findall("".join(node.itertext())):
        if kind in ("%", "n"):
            continue
        if not index:
            implicit += 1
        args[(int(index) if index else implicit, kind)] += 1
    return args


class TvResources(unittest.TestCase):
    def test_localized_formats_and_array_lengths(self):
        base = resources("values")
        for key, translation in resources("values-pt-rBR").items():
            with self.subTest(resource=key):
                original = base[key]
                if key[0] == "string-array":
                    self.assertEqual(len(original), len(translation))
                    for a, b in zip(original, translation):
                        self.assertEqual(signature(a), signature(b))
                elif key[0] == "plurals":
                    items = {v.get("quantity"): v for v in original}
                    for item in translation:
                        self.assertEqual(signature(items.get(item.get("quantity"), items["other"])), signature(item))
                    self.assertIn("other", [item.get("quantity") for item in translation])
                else:
                    self.assertEqual(signature(original), signature(translation))

    def test_button_mapping_preserves_android_keycodes(self):
        effective = resources("values")
        effective.update(resources("values-pt-rBR"))
        codes = [int(e.text) for e in effective["string-array", "mapping_button_values"]]
        self.assertEqual(codes, [96, 97, 99, 100, *range(102, 111), *range(188, 196)])
        self.assertEqual(len(effective["string-array", "mapping_button_entries"]), len(codes))

    def test_home_focus_targets_and_sidebar_order(self):
        root = ET.parse(RES / "layout/activity_main.xml")
        elements = {n.get(ANDROID + "id").split("/")[-1]: n for n in root.iter() if n.get(ANDROID + "id")}
        for widget, element in elements.items():
            for key, target in element.attrib.items():
                if key.startswith(ANDROID + "nextFocus"):
                    with self.subTest(widget=widget):
                        self.assertIn(target.split("/")[-1], elements)
        order = ["navPlay", "navAccount", "navSettings", "navLocal", "navSystem"]
        for index, name in enumerate(order):
            with self.subTest(widget=name):
                element = elements[name]
                self.assertEqual(element.get(ANDROID + "focusable"), "true")
                self.assertEqual(element.get(ANDROID + "nextFocusUp"), "@id/" + order[max(0, index - 1)])
                self.assertEqual(element.get(ANDROID + "nextFocusDown"), "@id/" + order[min(index + 1, len(order) - 1)])


if __name__ == "__main__":
    unittest.main()
