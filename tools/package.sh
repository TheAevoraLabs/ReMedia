#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
(cd dist && find libraries -type f -name '*.so' -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS.txt)
(cd dist && zip -q -r ../ReMedia-0.1.0-alpha-Kiwi.zip properties.toml icon.png README.md SHA256SUMS.txt licenses libraries)
unzip -t ReMedia-0.1.0-alpha-Kiwi.zip
