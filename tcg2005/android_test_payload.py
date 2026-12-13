"""Stream the emulator's native test inputs. No ROM, player saves or host links."""
import sys
import tarfile

from catalog import BUILD, runtime_scripts


def write_payload(output):
    with tarfile.open(fileobj=output, mode="w|", format=tarfile.USTAR_FORMAT) as archive:
        for name in ("duel.tsv", "retail.tsv", "android/libocgcore.so", "android/duel-test",
                     "android/rules-test", "android/profile-test"):
            archive.add(BUILD / name, arcname=name, recursive=False)
        for directory in ("scripts", "historical"):
            for name, path in runtime_scripts(BUILD / "scripts", historical=directory == "historical"):
                archive.add(path, arcname=f"{directory}/{name}", recursive=False)


if __name__ == "__main__":
    write_payload(sys.stdout.buffer)
