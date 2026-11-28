# Changelog

## 1.0.0 — 2026-11-28

Extracted from dsaudio's workbench (`src/app/beam.c`) into a standalone CUI
package. The border maths, the comet shape, the glow stack and the chip
layout are unchanged: the extraction was verified by rendering the old
`ds_beam_draw` and the new `cui_beam_draw` with the same phase and alpha in
one process and comparing the vertex streams.

Added while extracting:

- `cui_beam_style`: stroke width, corner radius, comet length, glow passes.
- `cui_beam_now()`, a monotonic clock, so the library no longer depends on
  the host application's time helper.
- Reduce Motion on Windows (`SPI_GETCLIENTAREAANIMATION`) as well as macOS,
  and the `CUI_BEAM_REDUCED_MOTION` override on every platform.
- `cui_request_wakeup()` while the comet moves, so an event-driven host
  animates without the app scheduling frames.
- Binary-search ellipsis fitting in the chip: the same fitted text as the
  linear search, about six text measures per frame instead of one per
  character.
- A headless renderer (`cui_beam_render`), a windowed example
  (`cui_beam_demo`), logic + render tests, and `tools/gif.sh`, which renders
  the demo gif from source with the software rasteriser.

Fixed by the sanitizer gate, after the extraction looked done:

- `chip_paint` kept the ellipsised value in a block-scoped buffer while CUI
  reads the text pointer after that block ends — a stack-use-after-scope on
  any value long enough to need the ellipsis. The buffer is function-scoped
  now; ASan + UBSan run clean on both suites.

Deliberate difference from the app code it came from: the old draw capped the
corner radius at 24 px. The library's default is a capsule (half the short
side); pass `corner_radius` for a fixed radius. At the 26 px row the app uses,
the two are the same.
