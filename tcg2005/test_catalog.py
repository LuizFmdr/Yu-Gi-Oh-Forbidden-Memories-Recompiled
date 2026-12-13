"""Offline checks. Use the port's actual ZIP importer and editor on synthetic retail data."""
import json
import sqlite3
import subprocess
import sys
import tempfile
import unittest
from collections import Counter
from datetime import date
from pathlib import Path
from zipfile import ZipFile

import catalog

sys.path.insert(0, str(catalog.ROOT.parent / "tools/pc"))
from fm_editor import gamedata, manifest, validate
from fm_editor.tests.fixtures import Fixture


class CatalogTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.db = sqlite3.connect((catalog.BUILD / "cards.cdb").as_uri() + "?mode=ro", uri=True)
        cls.addClassCleanup(cls.db.close)
        cls.db.row_factory = sqlite3.Row
        cls.dates = catalog.read_pool()
        cls.cards = catalog.read_cards(cls.dates, cls.db)
        cls.mapping = catalog.retail_mapping(cls.cards)

    def test_inclusive_cutoff_and_alternate_prints(self):
        def row(code, day):
            return {"id": code, "misc_info": [{"tcg_date": day}]}

        dates = catalog.snapshot([row(70095154, "2005-12-31"), row(10000000, "2006-01-01"),
                                  row(73915053, "2003-03-30"),
                                  row(18144507, "2003-04-15"), row(18144506, "2004-01-01"),
                                  row(501000001, "2004-08-01"), row(81480461, "2002-06-26")], self.db)
        self.assertEqual(dates[70095154], catalog.CUTOFF)
        self.assertEqual(dates[18144506], date(2003, 4, 15))
        self.assertIn(81480460, dates)
        self.assertFalse({10000000, 18144507, 501000001, 81480461, 73915052, 73915053} & dates.keys())

    def test_snapshot(self):
        self.assertEqual(len(self.dates), 1843)
        self.assertEqual(max(self.dates.values()).year, 2005)
        self.assertEqual(self.dates[70095154], date(2005, 8, 6))
        self.assertTrue({4031928, 58921041, 35809262, 25366484} <= self.dates.keys())
        self.assertFalse({10000000, 64599569, 44508094} & self.dates.keys())
        self.assertEqual(Counter(catalog.limits().values()), {0: 23, 1: 46, 2: 10})
        self.assertEqual([catalog.limits()[key] for key in (83764718, 53129443, 70368879)], [0, 1, 2])

    def test_mapping(self):
        existing = [cid for cid in self.mapping.values() if cid]
        self.assertEqual(len(existing), len(set(existing)))
        self.assertEqual(len(existing), 421)
        self.assertEqual(self.mapping[89631139], 1)
        self.assertEqual(self.mapping[76232340], 703)  # retail has no password
        self.assertIsNone(self.mapping[21844576])

    def test_retail_report(self):
        rows = (catalog.BUILD / "retail.tsv").read_text().splitlines()
        report = dict(row.split("\t") for row in rows)
        self.assertEqual(len(report), 722)
        self.assertEqual(report["132"], "00032864")
        self.assertEqual(report["703"], "76232340")
        self.assertEqual(Counter(report.values())["unmatched"], 301)
        self.assertNotIn("ambiguous", report.values())

    def test_ambiguous_retail_rows(self):
        def row(cid, name, password="N/A"):
            return dict(id=str(cid), name=name, password=password)

        cards = {1: {"name": "A"}, 2: {"name": "a"}, 3: {"name": "B"}, 4: {"name": "C"}}
        retail = [row(1, "A"), row(2, "B", "00000003"), row(3, "B", "00000003"),
                  row(4, "C", "99999999"), row(5, "c")]
        report = catalog.retail_report(cards, retail)
        self.assertEqual(report, {1: "ambiguous", 2: "ambiguous", 3: "ambiguous",
                                  4: "unmatched", 5: "00000004"})
        self.assertEqual(catalog.retail_mapping(cards, report), {1: None, 2: None, 3: None, 4: 5})
        for bad in [row(5, "Duplicate"), row(6, "C", "4")]:
            with self.assertRaises(ValueError):
                catalog.retail_report(cards, [*retail, bad])

    def test_runtime_table(self):
        lines = (catalog.BUILD / "duel.tsv").read_text().splitlines()
        tokens = set()
        limits = Counter()
        for line in lines:
            code, limit, alias, sets, kind, atk, defense, level, race, attr = map(int, line.split())
            if kind & catalog.TOKEN:
                self.assertNotIn(code, self.cards)
                self.assertEqual((limit, atk, defense, level, race, attr), (0, 0, 0, 1, 0x4000, 1))
                tokens.add(code)
                continue
            limits[limit] += 1
            self.assertEqual(self.cards[code]["type"], kind)
            if alias:
                self.assertIn(alias, self.cards)
            if kind != catalog.NORMAL_MONSTER:
                script = catalog.BUILD / "scripts" / "official" / f"c{code}.lua"
                self.assertTrue(script.is_file(), script)
        self.assertEqual(limits, {0: 23, 1: 46, 2: 10, 3: 1764})
        self.assertEqual(tokens, set(catalog.SHEEP_TOKENS))
        self.assertEqual(len(lines), len(self.cards) + len(tokens))

    def test_historical_script_selection(self):
        scripts = catalog.BUILD / "scripts"
        default = dict(catalog.runtime_scripts(scripts, historical=False))
        historical = dict(catalog.runtime_scripts(scripts, historical=True))
        self.assertEqual(default.keys(), historical.keys())
        self.assertEqual({name: path for name, path in historical.items() if default[name] != path},
                         {"official/c87910978.lua": scripts / "pre-errata/c511002995.lua"})
        for name, source in historical.items():
            self.assertTrue(source.is_file(), name)
            self.assertTrue(name.endswith(".lua"))
            if name.startswith("official/c"):
                self.assertIn(int(Path(name).stem[1:]), self.dates)

    def test_android_zip_and_editor(self):
        archive = catalog.BUILD / f"{catalog.MOD}.zip"
        with ZipFile(archive) as zip_file:
            self.assertEqual(zip_file.namelist(), [f"{catalog.MOD}/mod.json"])
            mod = json.loads(zip_file.read(zip_file.namelist()[0]))
        self.assertFalse(mod["enabled"])
        self.assertEqual(len(mod["cards"]), 137)
        retail = Fixture().game()
        for row in catalog.retail_cards():
            cid = int(row["id"])
            retail.cards[cid].name = row["name"]
            retail.cards[cid].type = gamedata.TYPE_NAMES.index(row["type"])
            if row["password"].isdigit():
                retail.passwords[cid] = row["password"]
        with tempfile.TemporaryDirectory() as folder:
            subprocess.run([catalog.BUILD / "host/import-test", archive, folder], check=True)
            project, messages = manifest.open_mod(retail, Path(folder) / catalog.MOD)
            self.assertFalse(messages)
            self.assertFalse(validate.errors(validate.validate(project)))
            self.assertEqual(len(project.added), 137)
            for cid in project.added:
                self.assertNotIn(project.base_of(cid), range(17, 22))
                code = int(project.password(cid))
                card = project.cards[cid]
                raw = self.cards[code]
                self.assertEqual(raw["type"], catalog.NORMAL_MONSTER)
                self.assertIsNone(self.mapping[code])
                self.assertEqual((card.attack, card.defense, card.level),
                                 (raw["atk"], raw["def"], raw["level"]))
                self.assertEqual(project.starchip_cost(cid), 1)
