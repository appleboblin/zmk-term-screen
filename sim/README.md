# Desktop simulator

Runs the screen firmware on a PC in an SDL window (280×240 at 3×), using ZMK's
`native_sim//zmk_display_testing` board. Use it to check layout, fonts and
widget logic against `docs/renders/` before flashing (PLAN 0.5).

From zmk-config, inside `nix develop`:

```bash
just sim                      # build from the pinned fork and open the window
TERM_SCREEN_DIR=~/github/zmk-term-screen just sim   # build your local checkout
just sim --stop_at=30         # extra arguments go to the simulator
SIM_PERIPHERALS=1 just sim    # the screen for a keyboard that isn't split (one battery)
```

Options (`Kconfig` here; `just sim` takes them as environment variables and
rebuilds from scratch when one changes):

| Variable | Kconfig | Default | |
| --- | --- | --- | --- |
| `SIM_PERIPHERALS` | `CONFIG_TERM_SCREEN_SIM_PERIPHERALS` | `2` | peripherals the simulated dongle expects: `2` left/right batteries, `1` one battery (PLAN 8.3) |
| `SIM_DUMP_STEP` | `CONFIG_TERM_SCREEN_SIM_DUMP_STEP` | `-1` | log the screen after this script step, for `frame_to_png.py` |

Each step logs a screen checksum (`sim: screen after step N: …`, plus one 1 s
into the step). The simulated clock is deterministic, so a change that
shouldn't change the picture must give the same checksums; compare the logs
before and after.

Screenshots (`docs/screens/`): run with `SIM_DUMP_STEP=N` and
`SDL_VIDEODRIVER=dummy` (no window), save the log, then
`sim/frame_to_png.py <log> <out.png>` (standard-library Python, 2× scale).

| File | What it does |
| --- | --- |
| `sim.overlay` | SDL window labelled `st7789`, fake PWM for the backlight |
| `sim.conf` | no rotation, panel byte order (big-endian RGB565), 3× zoom, no split |
| `config/term_screen.keymap` | Corne layer names on the 2×2 mock matrix. The bar and layer numbers come from `term_screen_bar.dtsi` when the build has it on the include path (zmk-config's `just sim` does), else from the example copy in this file |
| `sim_stubs.c` | ZMK BLE/USB/battery stand-ins; a scripted 2 s loop of layers and battery levels (0 = half disconnected); screen checksums, heap use and the frame dump |
| `Kconfig` | the options above |
| `frame_to_png.py` | turns a frame dump in the log into a PNG |
| `zephyr/module.yml`, `CMakeLists.txt` | separate module, passed only to simulator builds |

What it can't show: real panel colours and corner radius, backlight
brightness, pairing, both halves, the XIAO's RAM and flash. Keys typed in the
window don't reach ZMK; data comes only from `sim_stubs.c`.

The window opens through X11 (XWayland). SDL's native Wayland path fails on
the owner's desktop (no Vulkan), so `just sim` sets `SDL_VIDEODRIVER=x11`.
