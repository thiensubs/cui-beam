# cui-beam — an animated "this endpoint is working" border for CUI

![one lap of the demo scene](docs/beam.gif)

**The main point:** an activity indicator any CUI app can link in one call.
Not an app, not a theme, not a renderer — a small library that puts a moving
comet on the border of the row or card that is doing the work, and fades out
when the result lands. The only dependency is CUI itself.

A moving highlight that traces the border of a row or a card: a bright head, a
fading tail, a soft glow. It is the cheapest honest way to say **this endpoint
is working right now** — a request in flight, a server answering, a job
running. Idle, it fades out and the row looks like any other row.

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

That is the whole integration. The chip is a rounded row with a muted surface,
a hairline, a label, a mono value, and the comet on its own border.

## Why it is a library and not three lines of `cui_draw_line`

- **The border is measured by distance, not by angle.** Walking the border by
  angle around the centre gives a comet whose ends fan out and whose corners
  look wrong. Walking it by arc length keeps the ends perpendicular to the
  edge and the corners round. Four straight runs joined by quarter arcs, one
  function, easy to get wrong.
- **CUI has no blur.** The glow is three wide, faint polylines under one crisp
  one, with a bell-shaped alpha along the tail. Same read, no second renderer.
- **CUI has no z-order, and draw calls only land from a canvas paint
  callback.** A beam drawn "next to" your widgets is silently dropped. The
  chip *is* a canvas, which is why it works anywhere a widget works.
- **CUI has no free-running animation.** While the comet moves the library
  calls `cui_request_wakeup(ui, 1/60)`, so an event-driven app animates
  without scheduling frames itself.

## API

`cui_beam` is the ticking state: phase, alpha, active flag. `cui_beam_frame`
advances it, capping the step at 0.1 s so a stalled run loop does not make the
comet leap. `cui_beam_draw` / `cui_beam_draw_ex` paint it on any rect you own
inside a paint callback. `cui_beam_chip` is the ready-made row.

`cui_beam_style` controls stroke width, corner radius, comet length and glow.
The comet length is a target **in points** (default 320), clamped to 18–50 %
of the border: a fixed fraction would swallow a whole edge on a long row and
read as a plain outline instead of a moving highlight. `cui_beam_draw*`
accepts a theme token as well as a literal color, and the chip returns CUI's
canvas result — hover and click included — if the row should react, e.g.
click-to-copy.

```c
cui_beam_style st = cui_beam_style_default();
st.corner_radius = 18.0f;      // <0 means capsule
beam.lap_seconds = 1.2;        // on the beam, not the style; 0 = 2.4 s per lap
cui_beam_draw_ex(ui, &beam, rect, cui_color_of(ui, CUI_COLOR_ACCENT), &st);
```

Two rules that cost real time, both enforced by CUI rather than by this
library:

1. The chip's struct is copied into frame memory at submit, but **its strings
   are not**. Anything built per frame must come from `cui_frame_alloc` /
   `cui_frame_strdup`; a stack buffer paints garbage.
2. `cui_beam_draw*` outside a canvas paint callback draws nothing. Use the
   chip, or your own canvas.

## Reduce Motion

macOS Accessibility's Reduce Motion and Windows' animation settings are
honoured; the comet parks as a still frame at 15 % of a lap instead of moving.
`CUI_BEAM_REDUCED_MOTION=1` forces it, `=0` overrides it, on every platform —
Linux has no system query here, so use the variable.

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
`cui_beam::cui_beam`. Options: `CUI_BEAM_BUILD_EXAMPLES`,
`CUI_BEAM_BUILD_TOOLS`, `CUI_BEAM_BUILD_TESTS`, `CUI_BEAM_SANITIZE`.

- `cui_beam_demo` — a window with a running chip, an idle chip, a value too
  long to fit, and a bare comet around a card. Space toggles the jobs.
- `cui_beam_render out.png [phase] [width] [height]` — the demo scene,
  headless, to a PNG. Same arguments, same file: handy for diffing two builds.
- `tools/gif.sh` — renders one lap (48 frames at 20 fps) with that same
  headless renderer and assembles `docs/beam.gif` with ffmpeg. The gif above
  is generated from source, not captured from a screen, so it is reproducible
  and safe to re-render after any change. `FRAMES`, `FPS`, `WIDTH`, `HEIGHT`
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
