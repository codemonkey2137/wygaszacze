#!/bin/sh
set -eu
src=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
base=${XDG_DATA_HOME:-"$HOME/.local/share"}/liquidclock
bin="$HOME/.local/bin"
mkdir -p "$base/linux" "$bin"
cp "$src/reference.py" "$src/requirements.txt" "$base/"
cp "$src/linux/liquidclock.py" "$src/linux/requirements.txt" "$base/linux/"
python3 -m venv "$base/venv"
"$base/venv/bin/python" -m pip install -r "$base/linux/requirements.txt"
cat > "$bin/liquidclock" <<'LAUNCH'
#!/bin/sh
set -eu
base=${XDG_DATA_HOME:-"$HOME/.local/share"}/liquidclock
exec "$base/venv/bin/python" "$base/linux/liquidclock.py" "$@"
LAUNCH
chmod +x "$bin/liquidclock"
printf '%s\n' "Installed: $bin/liquidclock" "Test: $bin/liquidclock --window" "XScreenSaver: add $bin/liquidclock to programs in ~/.xscreensaver (stop daemon first)."
