#!/bin/sh
# Renders one lap of the demo scene to docs/beam.gif.
#
#   tools/gif.sh [path/to/cui_beam_render] [out.gif]
#
# No window, no GPU, no network: every frame is the software rasteriser, so
# the gif is reproducible from source on any machine. Needs ffmpeg.
set -eu

repo=$(cd "$(dirname "$0")/.." && pwd)
bin=${1:-"$repo/build/cui_beam_render"}
out=${2:-"$repo/docs/beam.gif"}
frames=${FRAMES:-48}
fps=${FPS:-20}
width=${WIDTH:-720}
height=${HEIGHT:-300}

command -v ffmpeg >/dev/null || { echo "gif.sh: ffmpeg not found" >&2; exit 1; }
[ -x "$bin" ] || { echo "gif.sh: $bin not built (cmake --build build -j)" >&2; exit 1; }
mkdir -p "$(dirname "$out")"

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

i=0
while [ "$i" -lt "$frames" ]; do
  phase=$(awk "BEGIN{printf \"%.6f\", $i / $frames}")
  "$bin" "$(printf '%s/f_%03d.png' "$tmp" "$i")" "$phase" "$width" "$height" >/dev/null
  i=$((i + 1))
done

# One lap, looping. palettegen on the frames that change keeps the comet's
# gradient; bayer dithering keeps the flat surfaces free of crawling noise.
ffmpeg -v error -y -framerate "$fps" -i "$tmp/f_%03d.png" \
  -vf "split[a][b];[a]palettegen=stats_mode=diff[p];[b][p]paletteuse=dither=bayer:bayer_scale=3" \
  "$out"
ls -l "$out"
