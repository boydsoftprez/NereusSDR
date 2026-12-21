"""Stage the pinned WDSP release and apply Nereus changes outside the source tree."""
import argparse
from pathlib import Path
import subprocess
import tempfile
import shutil

HERE = Path(__file__).resolve().parent
PIN = "92e842f90aa903f56f48a5df9a9375cdb1db7c38"
URL = "https://github.com/TAPR/OpenHPSDR-wdsp.git"


def stage(upstream, local, out):
    with tempfile.TemporaryDirectory() as scratch:
        work = Path(scratch)
        for line in (HERE / "sources.txt").read_text().splitlines():
            owner, name = line.split()
            origin = {"TAPR": upstream, "Nereus": local}[owner]
            data = (origin / name).read_bytes().replace(b"\r\n", b"\n").rstrip(b"\n") + b"\n"
            (work / name).write_bytes(data)
        subprocess.run(["git", "apply", "--whitespace=nowarn", str(HERE / "nereus.patch")],
                       cwd=work, check=True)
        out.mkdir(parents=True, exist_ok=True)
        for file in work.iterdir():
            dest = out / file.name
            if not dest.exists() or dest.read_bytes() != file.read_bytes():
                shutil.copyfile(file, dest)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("build", type=Path)
    parser.add_argument("--repo", type=Path, help="existing TAPR Git checkout containing the pin")
    args = parser.parse_args()
    repo = args.repo or args.build / "tapr.git"
    if not args.repo:
        if not repo.exists():
            subprocess.run(["git", "init", "--bare", str(repo)], check=True)
        if subprocess.run(["git", "cat-file", "-e", PIN + "^{commit}"], cwd=repo).returncode:
            subprocess.run(["git", "fetch", "--depth=1", URL, PIN], cwd=repo, check=True)
    # Read Git objects at PIN even if a supplied checkout has local edits.
    with tempfile.TemporaryDirectory() as temp:
        root = Path(temp)
        tree = PIN + ":wdsp 2.2.0/Source"
        for line in (HERE / "sources.txt").read_text().splitlines():
            owner, name = line.split()
            if owner == "TAPR":
                data = subprocess.check_output(["git", "show", tree + "/" + name], cwd=repo)
                (root / name).write_bytes(data)
        stage(root, HERE.parent / "src", args.build / "src")


if __name__ == "__main__":
    main()
