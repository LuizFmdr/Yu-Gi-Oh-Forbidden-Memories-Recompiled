"""Fetch pinned development dependencies into the ignored build tree."""
from hashlib import sha256
from pathlib import Path
from tempfile import TemporaryDirectory
import shutil
import subprocess
import tarfile

BUILD = Path(__file__).resolve().parents[1] / "tmp" / "tcg2005"
# The Lua revision is the gitlink at lua/src in this ocgcore commit.
ARCHIVES = (
    ("core", "edo9300/ygopro-core", "e7f3e9b461c09c1aca63a291883bb33ac21d6f58",
     "8fa04e59adb4872b0d365c78cf212e7dd06b35815d3b9fdad0c83dd205f36859"),
    ("core/lua/src", "lua/lua", "6e22fedb74cf0c9b6656e9fce8b7331db847c605",
     "3d7c84b8d255a831dab310c7fae723cf778fcac6ca0c6cfe46822b18f7db0af8"),
    ("scripts", "ProjectIgnis/CardScripts", "35c181d29d86d0cb9b457069ba466c88dab3d20f",
     "a20165957f1f4694718a293db1d0476528502d1c5264b6462a3affb42e4d877d"),
)
DATABASE = "https://raw.githubusercontent.com/ProjectIgnis/BabelCDB/7395fe7d69d548331dedeb6e09b2213f9b82a4a8/cards.cdb"
DB_SHA = "5f140d33a3bdab654b7c8e9764d9c05e4eeba2aa51a692f823655e467edac5c8"


def download(url, file, digest):
    if file.is_file() and sha256(file.read_bytes()).hexdigest() == digest:
        return
    with TemporaryDirectory(dir=BUILD) as folder:
        tmp = Path(folder) / "download"
        subprocess.run(["curl", "-fsSL", "--retry", "2", url, "-o", tmp], check=True)
        if sha256(tmp.read_bytes()).hexdigest() != digest:
            raise SystemExit(f"Unexpected checksum for {url}")
        tmp.replace(file)


def fetch():
    BUILD.mkdir(parents=True, exist_ok=True)
    for name, repo, ref, digest in ARCHIVES:
        dest = BUILD / name
        marker = dest / ".source"
        if marker.is_file() and marker.read_text() == digest:
            continue
        archive = BUILD / (repo.split("/")[-1] + ".tgz")
        download(f"https://codeload.github.com/{repo}/tar.gz/{ref}", archive, digest)
        with TemporaryDirectory(dir=BUILD) as folder:
            with tarfile.open(archive) as tar:
                tar.extractall(folder, filter="data")
            root, = Path(folder).iterdir()
            (root / ".source").write_text(digest)
            if dest.exists():
                if not marker.exists() and any(dest.iterdir()):
                    raise SystemExit(f"Unmanaged directory at {dest}. Move it before fetching.")
                shutil.rmtree(dest)
            root.rename(dest)
    download(DATABASE, BUILD / "cards.cdb", DB_SHA)


if __name__ == "__main__":
    fetch()
