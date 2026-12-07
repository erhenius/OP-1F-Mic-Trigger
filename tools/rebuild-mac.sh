#!/bin/bash
set -euo pipefail
kit="$(cd "$(dirname "$0")/.." && pwd)"
py=""
for name in /opt/homebrew/opt/python@3.12/bin/python3.12 python3.12 python3; do
    if bin="$(command -v "$name")" && "$bin" -Ic 'import sys; sys.exit(sys.version_info < (3,9))'; then
        py="$bin"
        break
    fi
done
[[ -n "$py" ]] || { echo "Python 3.9 or later is needed." >&2; exit 1; }
scratch="$(mktemp -d "${TMPDIR:-/tmp}/field-music.XXXXXXXX")"
trap 'rm -rf "$scratch"' EXIT
checkout() {
    local url="$1" rev="$2" dest="$3"
    git init -q "$dest"
    git -C "$dest" fetch -q --depth=1 "$url" "$rev"
    git -C "$dest" checkout -q --detach FETCH_HEAD
    test "$(git -C "$dest" rev-parse HEAD)" = "$rev"
}
field="$scratch/open-field"
checkout https://github.com/LaP0573/open-field.git 7a91c9da1b3341e4532d48eedd7fd2fa62005585 "$field"
checkout https://github.com/etcetc000/open-xy.git f10f6bdc397b2766bb02ee68041687fcc478bdd1 "$field/open-xy"
"$py" -I "$kit/tools/fetch_toolchain.py" "$field/open-xy" "$scratch"
"$py" -I "$kit/tools/build.py" --field "$field" --out "$kit/out/mictrig.pack"
