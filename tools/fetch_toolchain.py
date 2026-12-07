"""Fetch the pinned Apple Silicon toolchain without importing the OP-XY SDK."""
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import zipfile


def digest(path):
    checksum = hashlib.sha256()
    with path.open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            checksum.update(chunk)
    return checksum.hexdigest()


def install(sdk_root, work):
    profile = json.loads((sdk_root / "profiles/toolchains.json").read_text())
    host = profile["hosts"]["darwin-arm64"]
    pin = host["download"]
    archive = work / "blackfin-arm64.zip"
    subprocess.run(["curl", "--fail", "--location", "--retry", "2",
                    "--output", str(archive), pin["url"]], check=True)
    if digest(archive) != pin["sha256"]:
        raise ValueError("Blackfin archive did not match the pinned SHA-256")

    target = sdk_root / "local/toolchain"
    target.mkdir(parents=True, exist_ok=False)
    with zipfile.ZipFile(archive) as bundle:
        for item in bundle.infolist():
            parts = item.filename.split("/")
            if parts[0] != pin["folder"] or ".." in parts or "\\" in item.filename:
                raise ValueError("Unexpected Blackfin archive member: " + item.filename)
            if item.is_dir() or len(parts) == 1:
                continue
            path = target.joinpath(*parts[1:])
            path.parent.mkdir(parents=True, exist_ok=True)
            with bundle.open(item) as source, path.open("xb") as dest:
                shutil.copyfileobj(source, dest)
            if (item.external_attr >> 16) & 0o111:
                path.chmod(0o755)
    pins = dict(host["compiler"])
    pins.update({"bin/bfin-elf-" + name: checksum for name, checksum in host["tools"].items()})
    for name, checksum in pins.items():
        if digest(target / name) != checksum:
            raise ValueError("Blackfin file did not match its pin: " + name)


if __name__ == "__main__":
    install(Path(sys.argv[1]), Path(sys.argv[2]))
