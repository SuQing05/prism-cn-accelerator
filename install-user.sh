#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
prefix="$HOME/.local/opt/prism-native-12"
[[ -x prism-native-build/prismlauncher ]] || { echo "Run ./build.sh first" >&2; exit 1; }
[[ ! -e "$prefix" && ! -L "$prefix" ]] || { echo "Refusing to overwrite $prefix" >&2; exit 1; }
for f in scripts/prism*; do
  [[ ! -e "$HOME/.local/bin/${f##*/}" && ! -L "$HOME/.local/bin/${f##*/}" ]] || { echo "Already installed: ${f##*/}" >&2; exit 1; }
done
for f in systemd/*.service; do
  [[ ! -e "$HOME/.config/systemd/user/${f##*/}" && ! -L "$HOME/.config/systemd/user/${f##*/}" ]] || exit 1
done
cmake --install prism-native-build --prefix "$prefix"
install -Dm644 scripts/ftb-bulk.py "$prefix/bin/ftb-bulk.py"
install -Dm755 -t "$HOME/.local/bin" scripts/prism*
install -Dm644 -t "$HOME/.config/systemd/user" systemd/*.service
systemctl --user daemon-reload
echo "Run ~/.local/bin/prismlauncher-zh"
