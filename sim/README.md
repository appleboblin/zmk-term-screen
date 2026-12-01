# Desktop simulator

Runs the screen firmware on a PC in an SDL window (280×240 at 3×), using ZMK's
`native_sim//zmk_display_testing` board. Use it to check layout, fonts and
widget logic against `docs/renders/` before flashing (PLAN 0.5).

From zmk-config, inside `nix develop`:

```bash
just sim                      # build from the pinned fork and open the window
TERM_SCREEN_DIR=~/github/zmk-term-screen just sim   # build your local checkout
just sim --stop_at=30         # extra arguments go to the simulator
```

| File | What it does |
| --- | --- |
| `sim.overlay` | SDL window labelled `st7789`, fake PWM for the backlight |
| `sim.conf` | no rotation, panel byte order (big-endian RGB565), 3× zoom, no split |
| `config/term_screen.keymap` | Corne layer names on the 2×2 mock matrix. The bar and layer numbers come from `term_screen_bar.dtsi` when the build has it on the include path (zmk-config's `just sim` does), else from the example copy in this file |
| `sim_stubs.c` | ZMK BLE/USB/battery stand-ins; a scripted 2 s loop of layers and battery levels (0 = half disconnected) |
| `zephyr/module.yml`, `CMakeLists.txt` | separate module, passed only to simulator builds |

What it can't show: real panel colours and corner radius, backlight
brightness, pairing, both halves, the XIAO's RAM and flash. Keys typed in the
window don't reach ZMK; data comes only from `sim_stubs.c`.

The window opens through X11 (XWayland). SDL's native Wayland path fails on
the owner's desktop (no Vulkan), so `just sim` sets `SDL_VIDEODRIVER=x11`.
