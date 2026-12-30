#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
src=prism-native-12
build=prism-native-build
if [[ ! -e "$src" ]]; then
  git clone --depth 1 --branch 12.0.0 https://github.com/PrismLauncher/PrismLauncher.git "$src"
fi
[[ $(git -C "$src" describe --tags --exact-match HEAD) == 12.0.0 ]] || { echo "Expected tag 12.0.0" >&2; exit 1; }
git -C "$src" submodule update --init --depth 1 libraries/libnbtplusplus
patch="$PWD/patches/prism-12.0.0.patch"
if ! git -C "$src" apply --reverse --check "$patch" 2>/dev/null; then
  git -C "$src" apply --check "$patch"
  git -C "$src" apply "$patch"
fi
cmake -S "$src" -B "$build" -DCMAKE_INSTALL_PREFIX="$HOME/.local/opt/prism-native-12" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DLauncher_ENABLE_JAVA_DOWNLOADER=ON -DLauncher_BUILD_PLATFORM=linux-local-mirror -DCMAKE_POLICY_VERSION_MINIMUM=3.5 "$@"
cmake --build "$build" --parallel "${JOBS:-4}"
install -m 644 scripts/ftb-bulk.py "$build/ftb-bulk.py"
