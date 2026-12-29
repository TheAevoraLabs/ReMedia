#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
(cd dist && find libraries -type f -name '*.so' -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS.txt)
out="ReMedia-1.0-RC6P-Library-Kiwi.zip"
rm -f "$out"
(cd dist && zip -q -r "../$out" properties.toml icon.png README.md MODDING.md QUALIFICATION.md RECAVER-1.5-MEDIA-TODO.md SHA256SUMS.txt licenses libraries)
unzip -t "$out"
