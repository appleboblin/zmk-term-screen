# zmk-term-screen

A terminal-style status screen for a ZMK dongle: a shell prompt, the active layer, both halves' batteries, held modifiers and a tmux-like bar, in the Catppuccin Macchiato colours.

It is a fork of [YADS (zmk-dongle-screen)](https://github.com/janpfischer/zmk-dongle-screen) by Jan Fischer, reworked into a new layout. The display driver, brightness and idle code come from YADS.

| Normal | NUMPAD latched | Caps word |
| --- | --- | --- |
| ![Normal screen](docs/screens/normal.png) | ![NUMPAD latched](docs/screens/numpad-latched.png) | ![Caps word](docs/screens/caps-word.png) |

_Screenshots from the desktop simulator (`sim/`), at 2×._

> **Status:** everything above is checked in the simulator. It hasn't run on the real screen yet; expect small changes (brightness, the lock's position) once it has.

## What it shows

| Part | Shows |
| --- | --- |
| Prompt | `host ~ ❯ status`. The host is the keyboard's name (or your own); a user name can go in front. `❯` is green while both halves are connected, red otherwise. In caps word the line turns uppercase and peach. After a brightness change it reads `brightness NN%` for 1.5 s |
| Layer | The highest active layer's name. Peach with a lock when a latching layer (e.g. a sticky or toggled numpad) is on with no key held. `OFFLINE` in red while neither half is connected |
| Left / right | Each half's battery as a bar, `[####-]`, green, yellow or red; an empty bar in a red box while that half is disconnected. A keyboard that isn't split gets one wide `battery` panel instead (below) |
| Mods | `sft ctl alt gui`, uppercase and pink while held |
| Bar | The output in use (`usb` or `bleN`), red while nothing is connected to the computer; then the layers, the active one pink with `*` |

The screen learns which half is the left one from the first key press, so it doesn't matter which half paired first.

**Keyboards that aren't split:** when the dongle expects one peripheral (`CONFIG_ZMK_SPLIT_BLE_CENTRAL_PERIPHERALS=1`, e.g. zmk-dual-mode's `dual_mode_dongle` set up for a non-split keyboard), the two battery panels become one full-width `battery` panel with a 10-cell bar. `❯` is green while the keyboard is connected; `OFFLINE` shows while it isn't. Checked in the simulator only (`SIM_PERIPHERALS=1`):

![One battery](docs/screens/one-battery.png)

## Hardware

- Seeed XIAO nRF52840 (`xiao_ble//zmk`) as the dongle.
- Waveshare 1.69inch LCD Module (24382), ST7789V2, 240 × 280, used in landscape. The touch version (27057) has the same screen pins; its touch wires stay unconnected.

The wiring follows Seeed's diagram on its [1.69" LCD wiki page](https://wiki.seeedstudio.com/1-69inch_lcd_spi_display/):

| Screen | XIAO |
| --- | --- |
| CLK (SCK) | D8 |
| DIN (MOSI) | D10 |
| CS | D1 |
| DC | D3 |
| RST | D0 |
| BL | D6 (PWM) |
| VCC, GND | 3V3, GND (the panel runs at 3.3 V; not yet checked on hardware) |

Until Dec 14, 2026 CS, DC and RST were on D9, D7 and D3, as in YADS and the Prospector. A screen wired that way needs those three wires moved.

The YADS overlay and wiring guide for a nice!nano are still here (`boards/shields/term_screen/boards/`, `docs/nice_nano_wire_guide.md`), but this fork only builds and checks the XIAO.

## Requirements

ZMK `main` on Zephyr 4.1 (the fork is based on YADS's `upgrade-4.1` branch). A dongle setup: a dongle shield that makes the board a split central with no keys of its own. [zmk-dual-mode](https://github.com/appleboblin/zmk-dual-mode)'s `dual_mode_dongle` is one; any other dongle shield works too.

## Adding it to your config

`config/west.yml`:

```yaml
manifest:
  remotes:
    - name: appleboblin
      url-base: https://github.com/appleboblin
  projects:
    - name: zmk-term-screen
      remote: appleboblin
      revision: main   # or a commit
```

`build.yaml`, with your dongle shield in front of `term_screen`:

```yaml
include:
  - board: xiao_ble//zmk
    shield: dual_mode_dongle term_screen
```

Every image that compiles your keymap gets the module, but only a build with the `term_screen` shield draws anything.

## Keymap settings

All optional. Put them in your keymap (e.g. `corne.keymap`); only the screen dongle reads them.

### Bottom bar

Without settings, every layer gets a slot labelled with the shortest start of its name that tells it apart from the others (`gra qwe numr nav fun nump sys`), shown while it fits; the rest appear only while active. To choose the slots and labels yourself:

```dts
/ {
    term_screen_config: term_screen_config {
        compatible = "zmk,term-screen";
        bar {
            base   { layers = <QWERT GRAPHITE>; labels = "qwt", "gph"; };
            numrow { layers = <NUMROW>; labels = "nr"; };
            nav    { layers = <NAV>;    labels = "nav"; };
            fn     { layers = <FN>;     labels = "fn"; };
            numpad { layers = <NUMPAD>; labels = "pad"; only-while-active; latch; };
            sys    { layers = <SYS>;    labels = "sys"; only-while-active; };
        };
    };
};
```

- Slots appear in the order listed. Use your keymap's layer macros, so reordering layers can't break the bar.
- A slot with several layers shows the label of the first active one (here `qwt` while QWERTY is on, else `gph`).
- `only-while-active` hides a slot while none of its layers is on.
- `latch` gives that layer the latched look (peach, lock, no `*`) while it's on with no key held.
- Labels are at most 6 characters. A longer label, or a layer number past your keymap's last layer, fails the build with a message. If all the slots together would run past the screen edge, the screen logs a warning at boot and clips the end.

### Left half's keys

The screen decides which keys are on the left half from your keyboard's physical layout (left of its middle). That gives the right answer for every split layout ZMK ships (Corne, Lily58, Sofle, Ferris, Jian, …). If it ever guesses wrong, list the left half's key positions:

```dts
term_screen_config: term_screen_config {
    compatible = "zmk,term-screen";
    left-positions = <0 1 2 3 4 5 12 13 14 15 16 17 24 25 26 27 28 29 36 37 38>;
};
```

### Screen keys (`&dscr`)

```dts
#include <behaviors/dscr.dtsi>

// in a layer:
&dscr DSCR_TOG   // screen off / on
&dscr DSCR_DN    // brightness down one step
&dscr DSCR_UP    // brightness up one step
```

They run on the dongle wherever the key is, and nothing reaches the computer. On any image without the screen they do nothing.

A screen turned off with `DSCR_TOG`, or dimmed below the minimum with `DSCR_DN`, stays off until you press `DSCR_TOG` again or change the brightness (which turns it on at the new level), or reset the dongle. Typing, the idle timeout and a half reconnecting don't turn it back on. The brightness you set stays until a reset; after the idle timeout the screen comes back at that level when you type.

## Options (`.conf`)

| Option | Default | |
| --- | --- | --- |
| `CONFIG_TERM_SCREEN_PROMPT_USER` | `""` | User shown before the host (`user@host`) |
| `CONFIG_TERM_SCREEN_PROMPT_SHOW_HOST` | `y` | Show the host |
| `CONFIG_TERM_SCREEN_PROMPT_HOST` | `""` | Host text; empty = `CONFIG_ZMK_KEYBOARD_NAME`, lowercased, spaces as `-`. User + host over 16 characters are cut with `…` and the build warns |
| `CONFIG_TERM_SCREEN_SHOW_LOWER_LAYERS` | `n` | Show active layers below the highest in the text colour instead of gray |
| `CONFIG_DONGLE_SCREEN_IDLE_TIMEOUT_S` | `600` | Screen off after this many seconds without a key; 0 = never |
| `CONFIG_DONGLE_SCREEN_MAX_BRIGHTNESS` | `80` | Brightness limits and start value, in % |
| `CONFIG_DONGLE_SCREEN_MIN_BRIGHTNESS` | `1` | |
| `CONFIG_DONGLE_SCREEN_DEFAULT_BRIGHTNESS` | max | |
| `CONFIG_DONGLE_SCREEN_BRIGHTNESS_STEP` | `10` | Step for `&dscr DSCR_DN` / `DSCR_UP`: each press goes to the next multiple of it (10, 20, …), or to the min or max. Down from the min turns the screen off; up from there turns it on at the min |
| `CONFIG_DONGLE_SCREEN_BRIGHTNESS_KEYBOARD_CONTROL` | `y` | `&dscr` works |
| `CONFIG_DONGLE_SCREEN_FLIPPED` | `n` | Flip the picture, for a screen mounted the other way up |

YADS's ambient light sensor options are still there (`CONFIG_DONGLE_SCREEN_AMBIENT_LIGHT`, off), untested in this fork. LVGL's heap is 24 KiB (`CONFIG_LV_Z_MEM_POOL_SIZE`); the XIAO uses about 89 % of its RAM.

## Notes

- **Caps word:** ZMK raises no event for it, so the screen reads caps word's internal state. That struct can change between ZMK versions; check `boards/shields/term_screen/src/widgets/prompt.c` when moving to a newer ZMK.
- **Pairing:** any order. Before the first key press the first-paired half counts as left; after it the sides are right.
- **Resetting the dongle:** flash `settings_reset` for the XIAO, then pair the halves again.

## Simulator

`sim/` runs the screen on your desktop in an SDL window, with scripted fake data (layers, batteries, disconnects, key presses), so layout changes can be checked without hardware. It draws your own bar if your config keeps it in `term_screen_bar.dtsi` and the build puts that folder on the include path (zmk-config's `just sim` does); otherwise a copy of the Corne's. See [`sim/README.md`](sim/README.md).

## Fonts

MesloLGS Nerd Font, generated in four sizes by `scripts/gen_fonts.sh` with `lv_font_conv`; re-running it reproduces the committed files. Licences are in `boards/shields/term_screen/src/fonts/`.

## Credits

- [YADS](https://github.com/janpfischer/zmk-dongle-screen) by Jan Fischer, which this is a fork of, itself inspired by [prospector-zmk-module](https://github.com/carrefinho/prospector-zmk-module) and [zmk-dongle-display](https://github.com/englmaxi/zmk-dongle-display).
- [Catppuccin](https://github.com/catppuccin/catppuccin) Macchiato colours.
- [Meslo LG](https://github.com/andreberg/Meslo-Font) and [Nerd Fonts](https://www.nerdfonts.com/), with the lock from Font Awesome.

## License

MIT, as YADS (see `LICENSE`). Font licences in `boards/shields/term_screen/src/fonts/`.
