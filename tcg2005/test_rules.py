"""Compare the pinned default scripts with an isolated 2005 script selection."""
import subprocess
import sys
import tempfile
from pathlib import Path

import catalog


def run(executable):
    build = catalog.BUILD
    scripts = build / "scripts"
    with tempfile.TemporaryDirectory(dir=build) as tmp:
        historical = Path(tmp)
        catalog.historical_scripts(scripts, historical)
        subprocess.run([executable, build / "duel.tsv", scripts, historical], check=True)


if __name__ == "__main__":
    run(sys.argv[1])
