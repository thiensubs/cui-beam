# cui-beam — a little light that says "this is working"

![one lap of the demo scene](docs/beam.gif)

A little light runs round the edge of a row or a card while that thing is
working. It is not an app, not a theme, not a painter. It is one call, and the
only thing it needs is CUI itself.

A bright head, a fading tail, a soft glow. Idle, it fades out and the row looks
like any other row. It is the cheapest honest way to say **this endpoint is
working right now**. A request is in flight. A server is answering. A job is
running.

```c
cui_beam job;                       // in your app state, not on the stack
cui_beam_init(&job);

// every frame, before the widgets:
cui_beam_frame(&job, a.job_running, cui_time(ui));

cui_beam_chip chip = {
    .label = "DeepSeek", .value = "POST /v1/tools/tts", .beam = &job,
};
cui_beam_chip_draw(ui, "endpoint", 26, &chip);
```

That is the whole integration. The chip is a rounded row with a label, a mono
value, and the comet on its own border.

## Why a library and not three lines

- **The edge is measured by distance, not by angle.** Walking by angle around the
  middle makes the ends fan out. Walking along the edge keeps them straight, and
  the corners round. Four straight runs and four round corners, one function.
- **CUI has no blur.** The glow is three wide, faint lines under one crisp one.
  Same read, no second renderer.
- **CUI has no z-order.** A beam drawn "next to" your widgets is silently
  dropped. The chip *is* a canvas, so it works anywhere a widget works.
- **CUI has no free-running clock.** While the comet moves the library asks for
  the next frame, so an event-driven app animates by itself.

## API

`cui_beam` is the ticking state: phase, alpha, active. `cui_beam_frame` moves
it. The step is capped at 0.1 s, so a stuck run loop never makes the comet leap.
`cui_beam_draw` / `cui_beam_draw_ex` paint it on any rect you own, inside a
paint callback. `cui_beam_chip` is the ready-made row.

## What you can set

Every knob lives on one of three structs. Zero usually means "default", so you
set only what you want; `cui_beam_style_default()` is the safe starting point
for the look.

### `cui_beam` — the running state (one per beam)

| Field | Default | What it does |
|---|---|---|
| `active` | `false` | set it every frame: is the job running? |
| `lap_seconds` | `0` → 2.4 s | one lap per 2.4 s; `0` picks that, `1.2` doubles the speed |
| `phase` | 0.25 after `init` | read-only: where the comet's head is, 0..1 |
| `alpha` | — | read-only: the fade in/out, 0..1 |

### `cui_beam_style` — the look

| Field | Default | What it does |
|---|---|---|
| `line_width` | `2` | the crisp stroke, in points |
| `corner_radius` | `-1` (capsule) | `<0` capsule; `>=0` that radius, clamped to half the short side; `0` = square |
| `comet_points` | `320` | comet length in points — a long border keeps a comet, not a whole edge |
| `comet_min` | `0.18` | comet length floor, as a fraction of the lap |
| `comet_max` | `0.5` | comet length ceiling, as a fraction of the lap |
| `glow_passes` | `3` | 0..3 faint passes under the crisp line; widths fall 3.0, 1.7, 1.0 × the line |
| `glow_scale` | `3` | the widest glow, in line widths |

### `cui_beam_chip` — the ready-made row

| Field | Default | What it does |
|---|---|---|
| `label` | `NULL` | the left text; `NULL` hides it |
| `value` | — | the mono value, cut with an ellipsis when it does not fit |
| `beam` | `NULL` | the comet to show; `NULL` = a plain row |
| `accent` | alpha 0 | the comet colour; alpha 0 = the theme accent |
| `fill` | alpha 0 | the row surface; alpha 0 = the theme muted surface |
| `border` | alpha 0 | the hairline; alpha 0 = the theme subtle border |
| `text_size` | `0` → 12 | the text size, in points |
| `corner_radius` | `<=0` → capsule | `>0` that radius |
| `style` | `NULL` | the look; `NULL` = `cui_beam_style_default()` |

### Quick looks

```c
cui_beam_style st = cui_beam_style_default();

st.glow_passes   = 2;    st.glow_scale = 5.0f;  // a wide, soft glow
st.line_width    = 4.0f;                        // a fat comet
st.corner_radius = 0.0f;                        // square corners
beam.lap_seconds = 0.8;                         // a faster lap
```

### Env and build switches

- `CUI_BEAM_REDUCED_MOTION=1` — force the still frame (Linux has no system query
  here); `=0` overrides the system answer on every platform.
- CMake options: `CUI_BEAM_BUILD_EXAMPLES`, `CUI_BEAM_BUILD_TOOLS`,
  `CUI_BEAM_BUILD_TESTS`, `CUI_BEAM_SANITIZE`.
- `tools/gif.sh` overrides: `FRAMES`, `FPS`, `WIDTH`, `HEIGHT`.

## Reduce Motion

macOS and Windows say "no movement", and the comet parks as a still frame at
15 % of a lap instead of moving. `CUI_BEAM_REDUCED_MOTION=1` forces it, `=0`
overrides it, on every platform. Linux has no system answer here, so use the
variable.

## Build

It is a CMake package, like cui-iso:

```sh
cmake -S . -B build -DCUI_BEAM_CUI_DIR=/path/to/CUI
cmake --build build -j
ctest --test-dir build
```

CUI is found in this order: a `cui::cui` target the host already made, the
source tree `CUI_BEAM_CUI_DIR` points at, or an installed CUI via
`find_package(cui)`. With no flag at all it looks for `../vendor/CUI` and for a
CUI checkout two directories up.

Consume it the way you consume CUI:

```cmake
add_subdirectory(vendor/cui-beam)     # a copy in your tree, or a submodule
target_link_libraries(your_app PRIVATE cui::beam)
```

or install it and `find_package(cui_beam CONFIG REQUIRED)`, which gives
`cui_beam::cui_beam`.

- `cui_beam_demo` — a window with a running chip, an idle chip, a value too
  long to fit, and a bare comet around a card. Space toggles the jobs.
- `cui_beam_render out.png [phase] [width] [height]` — the demo scene,
  headless, to a PNG. Same arguments, same file: handy for diffing two builds.
- `tools/gif.sh` — renders one lap (48 frames at 20 fps) with that same
  headless renderer and assembles `docs/beam.gif` with ffmpeg. The gif above is
  generated from source, not captured from a screen, so it is reproducible and
  safe to re-render after any change. `FRAMES`, `FPS`, `WIDTH`, `HEIGHT`
  override the defaults.

## Tests

`ctest` runs two offline suites, no window, no GPU, no network:

- **logic** — lap timing, the 0.1 s step cap, fade in and out, idle holding
  still, Reduce Motion pinning, and border geometry: 4000 consecutive samples
  must each be exactly one step apart, which is what catches a wrong branch in
  the border walk.
- **render** — hashes CUI's vertex stream. Invisible beam emits nothing, the
  same phase twice is byte-identical, a different phase differs, fewer glow
  passes means fewer vertices, a thinner stroke changes the output, and a chip
  with a 511-character value does not crash.

## Origin

The idea and the border maths follow
[ismnoiet/border-beam-ios](https://github.com/ismnoiet/border-beam-ios) (MIT).
The CUI port was written for [dsaudio](https://github.com/thiensubs/dsaudio)
and extracted here so other CUI apps can link it. MIT, like CUI.
