"""Check the generated pack against the same card identities used in Build Deck."""
import json
import unittest

from campaign import PACK


def rows(name):
    for line in (PACK / name).read_text(encoding="utf-8").splitlines():
        yield line.split("\t")


class CampaignPackTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.mod = json.loads((PACK / "mod.json").read_text(encoding="utf-8"))
        cls.limits = {key: (int(limit), int(fusion)) for key, limit, fusion in rows("limits.tsv")}

    def test_all_identities_and_limits(self):
        engine = {int(row[0]): (int(row[1]), int(row[4])) for row in rows("duel.tsv")}
        keys = {disc if int(disc) else f"tcg2005:card-{int(code):08d}:1": int(code)
                for disc, code, name in rows("cards.tsv")}
        self.assertEqual(len(keys), 1843)
        self.assertEqual(keys.keys(), self.limits.keys())
        self.assertEqual(sum(n > 0 for n, _ in self.limits.values()), 1820)
        self.assertEqual(sum(bool(code) for _, code in self.limits.values()), 63)
        added = {f'tcg2005:{item["id"]}:1' for item in self.mod["cards"] if "id" in item}
        self.assertEqual(len(added), 1422)
        self.assertEqual(added, self.mod["passwords"].keys())
        for key, code in keys.items():
            limit, kind = engine[code]
            self.assertEqual(self.limits[key], (limit, code if kind & 0x40 else 0))
            if not key.isdecimal():
                self.assertEqual(self.mod["passwords"][key]["password"], f"{code:08d}")

    def test_deck_and_reward_pools(self):
        self.assertTrue(self.mod["enabled"])
        self.assertEqual(len(self.mod["decks"]), 38)
        for deck in [self.mod["starter"], *self.mod["decks"].values()]:
            cards = {k: n for k, n in deck.items() if k not in ("name", "fixed")}
            self.assertEqual(sum(cards.values()), 40)
            for key, copies in cards.items():
                limit, fusion = self.limits[key]
                self.assertEqual(fusion, 0)
                self.assertLessEqual(copies, limit)
        self.assertEqual(len(self.mod["drops"]), 39)
        for grades in self.mod["drops"].values():
            self.assertEqual(set(grades), {"pow", "tec", "bcd"})
            for pool in grades.values():
                self.assertTrue(pool["replace"])
                for key in pool.keys() - {"replace"}:
                    self.assertGreater(self.limits[key][0], 0)
