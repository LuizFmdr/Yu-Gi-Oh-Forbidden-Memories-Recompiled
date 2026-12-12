"""Compile an offline, date-limited card index and a separate FM preview."""
import argparse
import csv
import json
import sqlite3
from collections import Counter
from datetime import date
from pathlib import Path
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

from fetch import BUILD

ROOT = Path(__file__).resolve().parent
RELEASES = ROOT / "data/releases.csv"
RETAIL = ROOT.parent / "notes/card-catalog.csv"
CUTOFF = date(2005, 12, 31)
MOD = "tcg2005-preview"
# These World Championship prize cards cannot be included in a tournament deck.
PRIZES = {501000000, 501000001, 501000002, 501000003}
# Missing or incorrect tcg_date fields in the first extract. See LEARNINGS.md.
CORRECTIONS = {4031928: "2002-03-29", 58921041: "2003-11-18", 70781052: "2002-03-29"}
NORMAL_MONSTER = 0x11
RACES = ("Warrior", "Spellcaster", "Fairy", "Fiend", "Zombie", "Machine", "Aqua",
         "Pyro", "Rock", "Winged Beast", "Plant", "Insect", "Thunder", "Dragon",
         "Beast", "Beast-Warrior", "Dinosaur", "Fish", "Sea Serpent", "Reptile")
ATTRIBUTES = ("Earth", "Water", "Fire", "Wind", "Light", "Dark")


def snapshot(data, db):
    """Import only dates and canonical passcodes, never prices, text or artwork."""
    dates = {}
    for card in data:
        code = int(card["id"])
        release = date.fromisoformat(card["misc_info"][0]["tcg_date"])
        if release > CUTOFF or code in PRIZES:
            continue
        if code == 81480461:  # Barrel Dragon alternate printing
            code = 81480460
        entry = db.execute("SELECT alias FROM datas WHERE id=?", (code,)).fetchone()
        if entry is None:
            raise ValueError(f"No YGOPro record for {code}")
        alias, = entry
        # ocgcore treats nearby aliases as alternate art. Distant aliases can
        # be distinct cards (e.g. Harpie Lady 1) sharing a deck limit.
        if alias and abs(alias - code) < 10:
            code = alias
        dates[code] = min(release, dates.get(code, release))
    for code, value in CORRECTIONS.items():
        dates[code] = date.fromisoformat(value)
    return dates


def limits():
    result = {}
    for line in (ROOT / "data/october-2005.txt").read_text().splitlines():
        if not line or line.startswith("#"):
            continue
        limit, *codes = map(int, line.split())
        for code in codes:
            if code in result:
                raise ValueError(f"Duplicate limit for {code}")
            result[code] = limit
    if Counter(result.values()) != {0: 23, 1: 46, 2: 10}:
        raise ValueError("Incomplete October 2005 list")
    return result


def read_pool():
    dates = {}
    with RELEASES.open() as source:
        for row in csv.DictReader(source):
            code = int(row["passcode"])
            release = date.fromisoformat(row["tcg_date"])
            if code in dates or not 0 < code < 100000000 or release > CUTOFF:
                raise ValueError(f"Invalid release record {row}")
            dates[code] = release
    if missing := limits().keys() - dates.keys():
        raise ValueError(f"Missing restricted cards: {sorted(missing)}")
    return dates


def read_cards(dates, db):
    query = """SELECT id, alias, setcode, type, atk, def, level, race, attribute, name
               FROM datas JOIN texts USING(id) WHERE id=?"""
    cards = {}
    for code in sorted(dates):
        card = db.execute(query, (code,)).fetchone()
        if card is None:
            raise ValueError(f"No card data for {code}")
        cards[code] = card
    return cards


def retail_cards():
    with RETAIL.open() as source:
        return list(csv.DictReader(source))


def retail_mapping(cards):
    retail = retail_cards()
    by_code = {int(c["password"]): int(c["id"]) for c in retail if c["password"].isdigit()}
    by_name = {c["name"].casefold(): int(c["id"]) for c in retail if c["password"] == "N/A"}
    return {code: by_code.get(code) or by_name.get(card["name"].casefold())
            for code, card in cards.items()}


def flag_name(value, names):
    if value <= 0 or value & (value - 1) or value.bit_length() > len(names):
        raise ValueError(f"Unsupported category flag {value}")
    return names[value.bit_length() - 1]


def preview(cards, mapping):
    # Use Normal Monsters of the same race for disc visuals. The port treats
    # copies of Exodia pieces specially in the deck builder.
    normal = {mapping[k] for k, c in cards.items() if c["type"] == NORMAL_MONSTER}
    normal.difference_update(range(17, 22))
    bases = [c for c in retail_cards() if int(c["id"]) in normal]
    entries, shop = [], {}
    for code, card in cards.items():
        if mapping[code] or card["type"] != NORMAL_MONSTER:
            continue
        race = flag_name(card["race"], RACES)
        attribute = flag_name(card["attribute"], ATTRIBUTES)
        base = min((c for c in bases if c["type"] == race),
                   key=lambda c: (c["attribute"] != attribute,
                                  abs(int(c["attack"]) - card["atk"])))
        key = f"card-{code:08d}"
        entries.append(dict(id=key, copy=int(base["id"]), name=card["name"],
                            description="Normal Monster", type=race, attribute=attribute,
                            level=card["level"], attack=card["atk"], defense=card["def"],
                            fusions=[], monster_effects=[], drops=False, opponents=False))
        shop[f"{MOD}:{key}:1"] = dict(password=f"{code:08d}", starchips=1)
    return dict(id=MOD, name="TCG 2005 - Normal Monster preview", version="0.1.0",
                description="Password shop test. Uses placeholder disc art and original duel rules.",
                enabled=False, cards=entries, passwords=shop)


def build(db):
    dates = read_pool()
    cards = read_cards(dates, db)
    restrictions = limits()
    mapping = retail_mapping(cards)
    mod = preview(cards, mapping)
    with (BUILD / "duel.tsv").open("w") as runtime, (BUILD / "catalog.csv").open("w") as index:
        writer = csv.writer(index)
        writer.writerow(["passcode", "name", "tcg_date", "limit", "retail_id", "preview"])
        for code, card in cards.items():
            limit = restrictions.get(card["alias"] or code, 3)
            writer.writerow([f"{code:08d}", card["name"], dates[code], limit, mapping[code],
                             not mapping[code] and card["type"] == NORMAL_MONSTER])
            print(code, limit, card["alias"], card["setcode"] & ((1 << 64) - 1), card["type"],
                  card["atk"], card["def"], card["level"], card["race"], card["attribute"],
                  file=runtime, sep="\t")
    with ZipFile(BUILD / f"{MOD}.zip", "w") as archive:
        archive.writestr(ZipInfo(f"{MOD}/mod.json"), json.dumps(mod, indent=2), ZIP_DEFLATED)
    existing = sum(bool(value) for value in mapping.values())
    print(f"{len(cards)} records, {existing} matched to disc, {len(cards)-existing} additional, "
          f"{len(mod['cards'])} Normal Monsters in preview")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--refresh", type=Path, help="Regenerate releases.csv from a YGOPRODeck JSON response")
    args = parser.parse_args()
    with sqlite3.connect((BUILD / "cards.cdb").as_uri() + "?mode=ro", uri=True) as db:
        db.row_factory = sqlite3.Row
        if args.refresh:
            dates = snapshot(json.loads(args.refresh.read_text())["data"], db)
            if not limits().keys() <= dates.keys():
                raise SystemExit("Refusing incomplete source")
            with RELEASES.open("w") as out:
                print("passcode,tcg_date", file=out)
                for code, release in sorted(dates.items()):
                    print(f"{code:08d},{release}", file=out)
        build(db)
