#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
export VISUAL_BUILD_VERSION="${VISUAL_BUILD_VERSION:-1.1.4-rc1}"
export VISUAL_FPB_ACTION_DIAGNOSTIC=0 VISUAL_PERF_DIAGNOSTICS=0 VISUAL_STRIP=1
if [[ -n "$(git status --porcelain --untracked-files=normal)" ]]; then
  echo "Commit the candidate sources before packaging" >&2
  exit 1
fi

bash scripts/build-mingw.sh
python3 scripts/package.py --candidate "$VISUAL_BUILD_VERSION"
python3 - <<'PY'
import os
from pathlib import Path
import subprocess
from zipfile import ZipFile

version = os.environ["VISUAL_BUILD_VERSION"]
binary = Path("build/L4D2Visual.dll").read_bytes()
pe = int.from_bytes(binary[0x3C:0x40], "little")
assert binary[pe:pe+4] == b"PE\x00\x00"
assert int.from_bytes(binary[pe+4:pe+6], "little") == 0x14C
assert f"L4D2Visual {version} startup".encode() in binary
assert b"VISUAL_PERF (5s approximate" not in binary
revision = subprocess.check_output(["git", "rev-parse", "HEAD"], text=True).strip()
with ZipFile(f"build/L4D2Visual-{version}.zip") as archive:
    assert set(archive.namelist()) == {"README.md", "bin/neko/plugins/L4D2Visual.dll"}
    assert archive.testzip() is None
    assert archive.read("bin/neko/plugins/L4D2Visual.dll") == binary
    readme = archive.read("README.md").decode()
    assert f"Source commit: {revision}" in readme
    assert f"Candidate version: {version}" in readme
PY
git archive --format=zip --prefix="L4D2Visual-$VISUAL_BUILD_VERSION/" \
  -o "build/L4D2Visual-$VISUAL_BUILD_VERSION-source.zip" HEAD
cd build
sha256sum "L4D2Visual-$VISUAL_BUILD_VERSION.zip" > "L4D2Visual-$VISUAL_BUILD_VERSION.zip.sha256"
sha256sum -c "L4D2Visual-$VISUAL_BUILD_VERSION.zip.sha256"
