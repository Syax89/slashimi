#!/usr/bin/env bash
# Installs the Pebble SDK and builds slashimi.pbw and notes.md for the version in package.json. Used by GitHub Actions.
set -euo pipefail
cd "$(dirname "$0")/.."

version=$(node -p 'require("./package.json").version')
[[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || { echo "::error::Version $version is not in the form 1.2.3"; exit 1; }

# The release notes are the section of this version in CHANGELOG.md
awk -v h="## $version" '$0 == h {on = 1; next} /^## / {on = 0} on' CHANGELOG.md | sed '/./,$!d' > notes.md
grep -q '[^[:space:]]' notes.md || { echo "::error::Write a \"## $version\" section in CHANGELOG.md"; exit 1; }

if ! command -v pebble > /dev/null; then
  pip install pebble-tool==5.5.0 uv==0.14.0 # the SDK installer needs uv
  pebble sdk install 4.44 < /dev/null
fi
npm ci
pebble build
built=(build/*.pbw)
[ "${#built[@]}" = 1 ] || { echo "::error::Expected one package in build/"; exit 1; }
cp "${built[0]}" slashimi.pbw

# Both watches must be in the package
for platform in emery gabbro; do unzip -l slashimi.pbw | grep -q "$platform/pebble-app.bin"; done
echo "Slashimi $version built"
if [ -n "${GITHUB_OUTPUT:-}" ]; then echo "version=$version" >> "$GITHUB_OUTPUT"; fi
