"""Compile the cards, starting deck and duelists used by the classic Android app."""
import csv
import json
import shutil
import sqlite3
import textwrap
from collections import Counter, defaultdict

import catalog
from stage_android import notices

BUILD = catalog.BUILD
PACK = BUILD / "campaign/mods/tcg2005"
POOLS = catalog.ROOT.parent / "notes/research/fusion-and-drop-tables/drops.csv"
# Keep generated decks on interactions the campaign controller can play.
CYBER, TORRENT, POLY, WINGMAN = 70095154, 53582587, 24094653, 35809262
BRAIN, FISSURE, SAKURETSU, TRAP_HOLE = 87910978, 66788016, 56120475, 4206964
DARK_HOLE, OOKAZI, SHEEP = 53129443, 19523799, 73915051
# Distinct disc art for the new starters, so e.g. the two traps can
# be told apart on the original field even without an external art pack.
ART = {CYBER: 415, WINGMAN: 41, POLY: 350, SHEEP: 341, BRAIN: 349, FISSURE: 331,
       TRAP_HOLE: 685, SAKURETSU: 684, TORRENT: 686}
EFFECTS = {
    CYBER: "Can Special Summon itself when only your opponent controls a monster.",
    TORRENT: "When a monster is Summoned, destroy all monsters on the field.",
    POLY: "Fusion Summon using materials from your hand or field.",
    WINGMAN: "Avian + Burstinatrix. Inflicts battle victim's ATK as damage.",
    BRAIN: "Pay 800 LP to take an opposing face-up monster until the End Phase.",
    FISSURE: "Destroy a face-up enemy monster with the lowest ATK.",
    SAKURETSU: "When an opposing monster attacks, destroy the attacker.",
    TRAP_HOLE: "Destroy an opposing Normal or Flip Summon with at least 1000 ATK.",
    SHEEP: "Summon four Sheep Tokens. No other Summons this turn. No Tribute Summons with them.",
    DARK_HOLE: "Destroy all monsters on the field.",
    OOKAZI: "Inflict 800 damage to your opponent.",
}


def decks(cards, mapping):
    # Filter the original opponent's own pool first. Fill missing places with
    # contemporary monsters, retaining the original progression in strength.
    limits = catalog.limits()
    pools = defaultdict(Counter)
    retail = {cid: code for code, cid in mapping.items() if cid}
    with POOLS.open() as source:
        for row in csv.DictReader(source):
            code = retail.get(int(row["card_id"]))
            if row["pool"] == "deck" and code and cards[code]["type"] == catalog.NORMAL_MONSTER:
                pools[int(row["duelist_id"])][code] = int(row["weight"])
    starter = [21844576, 58932615, 84327329, 20721928, 91152256, 15025844, 5053103,
               50930991, 5818798, 13429800] * 3 + [70781052, CYBER, POLY, POLY,
               TORRENT, TRAP_HOLE, SAKURETSU, FISSURE, BRAIN, SHEEP]
    yield "starter", starter
    normal = [c for c, row in cards.items() if row["type"] == catalog.NORMAL_MONSTER
              and row["level"] <= 4 and c not in limits]
    for i in range(1, 39):  # Duel Master K (39) mirrors the player's build.
        pool = pools[i]
        target = min(1900, 1200 + i * 22)
        fill = sorted(normal, key=lambda c: (abs(cards[c]["atk"] - target), c))
        core = [c for c in pool.most_common() if cards[c[0]]["level"] <= 4]
        high = [c for c in pool if cards[c]["level"] > 4]
        high.sort(key=lambda c: -cards[c]["atk"])
        deck = [FISSURE, TRAP_HOLE, OOKAZI, SAKURETSU]
        if i >= 7:
            deck += [CYBER, BRAIN, TORRENT, DARK_HOLE]
        if i >= 17:
            deck += [CYBER, TRAP_HOLE, FISSURE, SAKURETSU]
        deck += high[:4]
        for code in [c for c, _ in core[:7]] + fill:
            deck.extend([code] * min(40 - len(deck), limits.get(code, 3) - deck.count(code)))
            if len(deck) == 40:
                break
        yield str(i), deck


def additions(cards, mapping, descriptions):
    """Keep the starter IDs stable. Resolve every card by passcode at runtime."""
    entries = catalog.preview(cards, mapping)["cards"]
    bases = defaultdict(list)
    for base in catalog.retail_cards():
        if int(base["id"]) not in range(17, 22):
            bases[base["type"]].append(base)

    for code in dict.fromkeys([*EFFECTS, *cards]):
        card = cards[code]
        kind = card["type"]
        if kind == catalog.NORMAL_MONSTER:
            continue
        text = descriptions[code]
        if len(textwrap.wrap(text, 19)) > 8:
            text = textwrap.shorten(text, 90, placeholder="...") + " Triangle in duel for more."
        if mapping[code]:
            item = dict(replace=mapping[code], description=text)
        else:
            item = dict(id=f"card-{code:08d}", name=card["name"].replace("α", "Alpha"),
                        description=text, fusions=[], drops=False, opponents=False)
        if kind & 1:
            race = catalog.flag_name(card["race"], catalog.RACES)
            attribute = catalog.flag_name(card["attribute"], catalog.ATTRIBUTES)
            if not mapping[code]:
                base = min(bases[race], key=lambda c: (c["attribute"] != attribute,
                           abs(int(c["attack"]) - card["atk"])))
                item["copy"] = ART.get(code, int(base["id"]))
            item.update(type=race, attribute=attribute, level=card["level"],
                        attack=max(0, card["atk"]), defense=max(0, card["def"]),
                        frame="Purple" if kind & 0x40 else "Blue" if kind & 0x80 else "Orange")
        elif not mapping[code]:
            category = "Trap" if kind & 4 else "Magic"
            fallback = bases[category][code % len(bases[category])]
            item["copy"] = ART.get(code, int(fallback["id"]))
        entries.append(item)
    return entries


def manifest(cards, mapping, descriptions):
    def ref(code):
        return str(mapping[code]) if mapping[code] else f"tcg2005:card-{code:08d}:1"

    entries = additions(cards, mapping, descriptions)
    shop = {ref(c): dict(password=f"{c:08d}", starchips=10)
            for c in cards if not mapping[c]}
    mod = dict(id="tcg2005", name="December 2005", version="0.3.0", enabled=True,
               cards=entries, passwords=shop, decks={}, drops={})
    limits = catalog.limits()
    for key, deck in decks(cards, mapping):
        counts = Counter(deck)
        for c, n in counts.items():
            if n > limits.get(cards[c]["alias"] or c, 3):
                raise ValueError(f"Illegal deck {key}, card {c}")
        copies = {ref(c): n for c, n in counts.items()}
        if key == "starter":
            mod["starter"] = dict(name="Fusion", **copies)
            continue
        mod["decks"][key] = dict(fixed=True, **copies)
        # Keep the normal chest, rank, award and Star Chip paths. Drop
        # playable cards from this opponent, favoring their aces at high rank.
        mod["drops"][key] = {
            grade: {"replace": True, **{ref(c): 4 if bonus(c) else 1 for c in counts}}
            for grade, bonus in [
                ("bcd", lambda c: False),
                ("pow", lambda c: cards[c]["atk"] >= 1800),
                ("tec", lambda c: c in EFFECTS)]}
    mod["drops"]["39"] = mod["drops"]["38"]
    return mod


def stage():
    with sqlite3.connect((BUILD / "cards.cdb").as_uri() + "?mode=ro", uri=True) as db:
        db.row_factory = sqlite3.Row
        cards = catalog.read_cards(catalog.read_pool(), db)
        descriptions = {}
        for code, card in cards.items():
            if card["type"] == catalog.NORMAL_MONSTER:
                continue
            text, = db.execute("SELECT desc FROM texts WHERE id=?", (code,)).fetchone()
            text = " ".join(text.replace("●", "-").replace("α", "Alpha").split())
            descriptions[code] = EFFECTS.get(code, text)
    mapping = catalog.retail_mapping(cards)
    mod = manifest(cards, mapping, descriptions)
    PACK.mkdir(exist_ok=True, parents=True)
    (PACK / "mod.json").write_text(json.dumps(mod, ensure_ascii=False), encoding="utf-8")
    (PACK / "notices.txt").write_text(notices(), encoding="utf-8")
    shutil.copyfile(BUILD / "duel.tsv", PACK / "duel.tsv")
    with (PACK / "cards.tsv").open("w", encoding="utf-8") as out:
        for code, row in cards.items():
            print(mapping[code] or 0, code, row["name"], sep="\t", file=out)
    # Resolve stable mod keys when Build Deck is opened. Unmapped cards,
    # forbidden cards and Fusion Monsters cannot enter the Main Deck.
    limits = catalog.limits()
    with (PACK / "limits.tsv").open("w", encoding="utf-8") as out:
        for code, row in cards.items():
            key = mapping[code] or f"tcg2005:card-{code:08d}:1"
            fusion = code if row["type"] & 0x40 else 0
            print(key, limits.get(row["alias"] or code, 3), fusion, sep="\t", file=out)
    with (PACK / "effects.tsv").open("w", encoding="utf-8") as out:
        for code, text in descriptions.items():
            print(code, text, sep="\t", file=out)
    scripts = PACK / "scripts"
    if scripts.exists():
        shutil.rmtree(scripts)
    for name, path in catalog.runtime_scripts(BUILD / "scripts", historical=True):
        (scripts / name).parent.mkdir(exist_ok=True, parents=True)
        shutil.copyfile(path, scripts / name)
    with (BUILD / "campaign-decks.tsv").open("w") as out:
        for name, deck in decks(cards, mapping):
            print(name, *(mapping[c] or -c for c in deck), sep="\t", file=out)


if __name__ == "__main__":
    stage()
