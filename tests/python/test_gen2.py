import hashlib
import json
from pathlib import Path
import re
import struct
import tempfile
import unittest
from unittest.mock import patch
import xml.etree.ElementTree as ET

from tools.rigmatch import gen2


class Gen2Test(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.recipe = json.loads(gen2.RECIPE.read_text(encoding="utf-8"))
        self.sample = b'{"test":"A & B"}\n'
        for rig in self.recipe["rigs"].values():
            if cap := rig.get("capture"):
                (self.root / gen2.model_name(cap)).write_bytes(self.sample)
                cap["sha256"] = hashlib.sha256(self.sample).hexdigest()
        self.path = self.root / "recipe.json"
        self.path.write_text(json.dumps(self.recipe), encoding="utf-8")
        self.out = self.root / "output"

    def test_roundtrip(self):
        header = Path(__file__).resolve().parents[2] / "Source/core/Params.h"
        ids = set(re.findall(r'^\s*\{\s*"([^"]+)",', header.read_text(encoding="utf-8"), re.M))
        with patch.object(gen2, "RECIPE", self.path):
            self.assertEqual(gen2.build(self.root, self.out), 9)
            with self.assertRaises(FileExistsError):
                gen2.build(self.root, self.out)
        for file in self.out.glob("*/*.strata"):
            raw = file.read_bytes()
            self.assertEqual(raw[:4], b"VC2!")
            self.assertEqual(struct.unpack_from("<I", raw, 4)[0], len(raw) - 9)
            self.assertEqual(raw[-1], 0)
            tree = ET.fromstring(raw[8:-1])
            values = {p.get("id"): float(p.get("value")) for p in tree.find("PARAMETERS")}
            self.assertEqual(set(values), ids)
            self.assertEqual(values["input"], gen2.TRIMS[file.parent.name])
            self.assertEqual(values["transpose"], 12)
            self.assertEqual(values["di_touch"], 0)
            cap = tree.find("Capture")
            if file.stem.startswith("A-"):
                self.assertIsNone(cap.get("json"))
            else:
                self.assertEqual(values["amp_model"], 3)
                self.assertEqual(cap.get("cab"), "1")
                self.assertEqual(cap.get("json").encode(), self.sample)

    def test_touch_override(self):
        for invalid in (-1, 101, float("nan")):
            with self.assertRaises(ValueError):
                gen2.build(self.root, self.out, invalid)
        with patch.object(gen2, "RECIPE", self.path):
            gen2.build(self.root, self.out, 67.5)
        for file in self.out.glob("*/*.strata"):
            tree = ET.fromstring(file.read_bytes()[8:-1])
            param = tree.find("PARAMETERS/PARAM[@id='di_touch']")
            self.assertEqual(float(param.get("value")), 67.5)

    def test_amp_response(self):
        for bad in (-1, 101, float("nan")):
            with self.assertRaises(ValueError):
                gen2.build(self.root, self.out, damping=bad)
        with patch.object(gen2, "RECIPE", self.path):
            gen2.build(self.root, self.out, damping=64, impact=52, g2_cab=True)
        for file in self.out.glob("*/*.strata"):
            tree = ET.fromstring(file.read_bytes()[8:-1])
            v = {p.get("id"): float(p.get("value")) for p in tree.find("PARAMETERS")}
            self.assertEqual((v["amp_damping"], v["amp_impact"], v["cab_gen2"]), (64, 52, 1))
            self.assertEqual(v["amp_gen2"], 0)

    def test_wrong_model_does_not_create_presets(self):
        with self.assertRaisesRegex(ValueError, "SHA-256"):
            gen2.build(self.root, self.out)
        self.assertFalse(self.out.exists())
