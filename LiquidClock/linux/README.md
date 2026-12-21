# LiquidClock — Linux X11

This standalone Python/X11 port renders the same 1.5 CPU reference simulation live. It is not a recording and does not require Chromium. It supports a normal window, a standalone fullscreen window and embedding in the window provided via `XSCREENSAVER_WINDOW` or `--window-id 0x...`. It does not provide a secure lock screen, native Wayland integration, multi-monitor per-output simulation, D3D11 acceleration or Windows settings parity. The CPU may run slower than the requested FPS. Do not use the standalone window as a lock screen.

Debian/Ubuntu prerequisites: `sudo apt install python3 python3-venv python3-pip xscreensaver fonts-dejavu-core`.

From the `LiquidClock` directory:

```sh
sh linux/install.sh
~/.local/bin/liquidclock --window
~/.local/bin/liquidclock --grid 128 --resolution 480 --seconds
```

For XScreenSaver, stop the daemon before editing `~/.xscreensaver`; add the absolute path to the executable as an entry in the existing `programs:` list, with the same line continuation syntax as other entries. Start the daemon and select LiquidClock. The daemon owns locking and handles input in embedded mode. For Wayland use the HTML version as a manual visualizer, or an XWayland desktop session where supported; no native Wayland screen locking is provided.
