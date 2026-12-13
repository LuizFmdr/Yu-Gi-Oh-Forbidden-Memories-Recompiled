"""Stage a reproducible, local-only data pack for the ARM64 Free Duel target."""
import csv
import hashlib
import json
import zipfile

from catalog import BUILD, runtime_scripts


def notices():
    # Keep the authors' notices with the local build. The data source has
    # separate distribution questions documented in docs/android.md.
    core = BUILD / "core"
    scripts = BUILD / "scripts"
    lua = (core / "lua/src/lua.h").read_text(encoding="utf-8")
    credit = (scripts / "README.md").read_text(encoding="utf-8")
    notices = [
        (core / "LICENSE").read_text(encoding="utf-8"),
        lua[lua.index("* Copyright (C)"):lua.rindex("****/") + 5],
        credit[credit.index("## Copyright notice and license"):],
        (core / "COPYING").read_text(encoding="utf-8"),
    ]
    return "\n\n".join(notices)


def stage():
    assets = BUILD / "live" / "assets"
    assets.mkdir(parents=True, exist_ok=True)
    (assets / "notices.txt").write_text(notices(), encoding="utf-8")
    with (BUILD / "catalog.csv").open(encoding="utf-8", newline="") as source:
        names = {int(row["passcode"]): row["name"] for row in csv.DictReader(source)}
    archive = assets / "duel.zip"
    with zipfile.ZipFile(archive, "w") as pack:
        def add(name, data):
            # Fixed timestamps keep the installed data usable across identical builds.
            pack.writestr(zipfile.ZipInfo(name), data, compress_type=zipfile.ZIP_DEFLATED)

        add("duel.tsv", (BUILD / "duel.tsv").read_bytes())
        add("names.json", json.dumps(names, separators=(",", ":")))
        for name, path in runtime_scripts(BUILD / "scripts", historical=True):
            add(f"scripts/{name}", path.read_bytes())
    (assets / "duel.sha256").write_text(hashlib.sha256(archive.read_bytes()).hexdigest(),
                                        encoding="ascii")


if __name__ == "__main__":
    stage()
