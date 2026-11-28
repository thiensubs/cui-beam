/*
 * cui_beam.c — border geometry, the comet, and the chip widget.
 *
 * Extracted from dsaudio's workbench (src/app/beam.c) so other CUI apps can
 * link it. The maths is unchanged: a refactor must not move a pixel.
 */
#include "cui/cui_beam.h"
#include "cui_beam_internal.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* MSVC's math.h hides M_PI unless _USE_MATH_DEFINES is set before it. */
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#if defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#elif defined(_WIN32)
#include <windows.h>
#endif

#define CUI_BEAM_SEGMENTS 36
#define CUI_BEAM_DEFAULT_LAP 2.4
#define CUI_BEAM_FADE_PER_SEC 5.0

cui_beam_style cui_beam_style_default(void) {
    return (cui_beam_style){
        .line_width = 2.0f,
        .corner_radius = -1.0f,
        .comet_points = 320.0f,
        .comet_min = 0.18f,
        .comet_max = 0.5f,
        .glow_passes = 3,
        .glow_scale = 3.0f,
    };
}

void cui_beam_init(cui_beam *b) {
    if (!b) return;
    memset(b, 0, sizeof *b);
    b->phase = 0.25;
}

double cui_beam_now(void) {
#if defined(_WIN32)
    static LARGE_INTEGER freq;
    static int have_freq;
    LARGE_INTEGER counter;
    if (!have_freq) {
        QueryPerformanceFrequency(&freq);
        have_freq = 1;
    }
    QueryPerformanceCounter(&counter);
    return freq.QuadPart > 0 ? (double)counter.QuadPart / (double)freq.QuadPart : 0.0;
#else
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0.0;
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
#endif
}

/* The system query is not free on macOS and it runs every frame, so it is
 * cached for a second. The environment override is checked every time: it is
 * the one a developer flips while looking at the animation. */
static bool system_reduce_motion(void) {
    static double checked_at = 0.0;
    static bool reduced = false;
    double now = cui_beam_now();
    if (checked_at > 0.0 && now - checked_at < 1.0) return reduced;
    checked_at = now;
#if defined(__APPLE__)
    CFTypeRef value = CFPreferencesCopyAppValue(CFSTR("reduceMotion"),
                                                CFSTR("com.apple.universalaccess"));
    reduced = value && CFGetTypeID(value) == CFBooleanGetTypeID()
              && CFBooleanGetValue((CFBooleanRef)value);
    if (value) CFRelease(value);
#elif defined(_WIN32)
    BOOL animating = TRUE;
    reduced = SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animating, 0)
              && !animating;
#else
    reduced = false;
#endif
    return reduced;
}

bool cui_beam_reduce_motion(void) {
    const char *forced = getenv("CUI_BEAM_REDUCED_MOTION");
    if (forced && *forced) return forced[0] != '0';
    return system_reduce_motion();
}

void cui_beam_frame(cui_beam *b, bool active, double now) {
    if (!b) return;
    b->active = active;
    bool reduced = cui_beam_reduce_motion();
    if (reduced != b->reduce_motion) {
        b->reduce_motion = reduced;
        if (reduced) b->phase = 0.15;      /* a still beam, like the source library */
    }

    double dt = b->last_t > 0.0 ? now - b->last_t : 0.0;
    if (!(dt > 0.0)) dt = 0.0;
    if (dt > 0.1) dt = 0.1;                /* a stalled run loop must not leap */
    b->last_t = now;

    if (!reduced && active) {
        double lap = b->lap_seconds > 0.0 ? b->lap_seconds : CUI_BEAM_DEFAULT_LAP;
        b->phase += dt / lap;
        b->phase -= floor(b->phase);
    }

    float target = active ? 1.0f : 0.0f;
    float step = (float)(dt * CUI_BEAM_FADE_PER_SEC);
    if (step > 1.0f) step = 1.0f;
    b->alpha += (target - b->alpha) * step;
    if (b->alpha < 0.01f && !active) b->alpha = 0.0f;
}

static float fmod_pos(float value, float modulus) {
    float r = fmodf(value, modulus);
    return r < 0.0f ? r + modulus : r;
}

void cui_beam_geometry(cui_beam_geom *g, cui_rect rect, float radius) {
    memset(g, 0, sizeof *g);
    g->hsx = rect.w * 0.5f;
    g->hsy = rect.h * 0.5f;
    float smallest = g->hsy < g->hsx ? g->hsy : g->hsx;
    float r = radius < 0.0f ? smallest : radius;
    if (r > smallest) r = smallest;
    if (r < 0.0f) r = 0.0f;
    g->radius = r;
    g->ihx = g->hsx - r > 0.0f ? g->hsx - r : 0.0f;
    g->ihy = g->hsy - r > 0.0f ? g->hsy - r : 0.0f;
    g->perimeter = 4.0f * g->ihx + 4.0f * g->ihy + 4.0f * (float)(M_PI * r * 0.5);
}

/* Point at `s` points along the border, measured clockwise from the
 * right-edge midpoint. Four straight runs joined by quarter arcs; measuring
 * by distance rather than angle is what keeps the comet's ends square to the
 * edge it is on. */
void cui_beam_point(float s, const cui_beam_geom *g, cui_vec2 *out) {
    float hsx = g->hsx, hsy = g->hsy, r = g->radius;
    float ihx = g->ihx, ihy = g->ihy;
    out->x = hsx;
    out->y = 0.0f;
    if (!(g->perimeter > 0.0f)) return;
    s = fmod_pos(s, g->perimeter);
    float l;
    l = ihy;     if (s < l) { out->x = hsx; out->y = s; return; } s -= l;
    l = (float)(M_PI * r * 0.5);
    if (s < l) { float a = r > 0.0f ? s / r : 0.0f;
        out->x = ihx + r * cosf(a); out->y = ihy + r * sinf(a); return; } s -= l;
    l = 2.0f * ihx; if (s < l) { out->x = ihx - s; out->y = hsy; return; } s -= l;
    l = (float)(M_PI * r * 0.5);
    if (s < l) { float a = (float)(M_PI * 0.5) + (r > 0.0f ? s / r : 0.0f);
        out->x = -ihx + r * cosf(a); out->y = ihy + r * sinf(a); return; } s -= l;
    l = 2.0f * ihy; if (s < l) { out->x = -hsx; out->y = ihy - s; return; } s -= l;
    l = (float)(M_PI * r * 0.5);
    if (s < l) { float a = (float)M_PI + (r > 0.0f ? s / r : 0.0f);
        out->x = -ihx + r * cosf(a); out->y = -ihy + r * sinf(a); return; } s -= l;
    l = 2.0f * ihx; if (s < l) { out->x = -ihx + s; out->y = -hsy; return; } s -= l;
    l = (float)(M_PI * r * 0.5);
    if (s < l) { float a = (float)(M_PI * 1.5) + (r > 0.0f ? s / r : 0.0f);
        out->x = ihx + r * cosf(a); out->y = -ihy + r * sinf(a); return; } s -= l;
    out->x = hsx;
    out->y = -ihy + s;
}

/* Widest first, then the crisp line. The gains are what makes the stack read
 * as a glow rather than as three visible strokes. */
static const float kGlowWidth[3] = { 3.0f, 1.7f, 1.0f };
static const float kGlowGain[3] = { 0.10f, 0.16f, 0.30f };

void cui_beam_draw_ex(cui_ctx *ui, const cui_beam *b, cui_rect rect,
                      cui_color accent, const cui_beam_style *style) {
    if (!ui || !b) return;
    if (b->alpha <= 0.001f || rect.w < 8.0f || rect.h < 8.0f) return;
    /* Accepts CUI_COLOR_ACCENT and friends as well as literal colors. */
    accent = cui_color_of(ui, accent);

    cui_beam_style st = style ? *style : cui_beam_style_default();
    float line = st.line_width > 0.0f ? st.line_width : 2.0f;
    /* Multiplied after the table, not divided into it: with the default glow
     * scale this factor is exactly 1, so the widths are bit-identical to the
     * original line * 3.0f / 1.7f / 1.0f rather than a ulp off. */
    float glow = st.glow_scale > 0.0f ? st.glow_scale / 3.0f : 1.0f;
    int passes = st.glow_passes < 0 ? 3 : st.glow_passes;
    if (passes > 3) passes = 3;

    cui_beam_geom g;
    cui_beam_geometry(&g, rect, st.corner_radius);
    if (!(g.perimeter > 1.0f)) return;

    float comet = st.comet_points > 0.0f ? st.comet_points : 320.0f;
    float frac = comet / g.perimeter;
    float min_frac = st.comet_min > 0.0f ? st.comet_min : 0.18f;
    float max_frac = st.comet_max > 0.0f ? st.comet_max : 0.5f;
    if (frac < min_frac) frac = min_frac;
    if (frac > max_frac) frac = max_frac;

    if (!b->reduce_motion) {
        /* An event-driven host sleeps between inputs; this keeps the comet
         * moving without the host knowing about it. */
        cui_request_wakeup(ui, 1.0f / 60.0f);
    }

    cui_color head = cui_mix(accent, CUI_RGB(0xffffff), 0.55f);
    float head_at = (float)(b->phase * g.perimeter);

    for (int pass = 0; pass < passes + 1; pass++) {
        float width = pass < passes ? line * kGlowWidth[pass] * glow : line;
        float gain = pass < passes ? kGlowGain[pass] : 0.95f;
        for (int segment = 0; segment < CUI_BEAM_SEGMENTS; segment++) {
            float t0 = (float)segment / (float)CUI_BEAM_SEGMENTS;
            float t1 = (float)(segment + 1) / (float)CUI_BEAM_SEGMENTS;
            float s0 = fmod_pos(head_at - frac * g.perimeter + t0 * frac * g.perimeter,
                                g.perimeter);
            float s1 = fmod_pos(head_at - frac * g.perimeter + t1 * frac * g.perimeter,
                                g.perimeter);
            cui_vec2 p0, p1;
            cui_beam_point(s0, &g, &p0);
            cui_beam_point(s1, &g, &p1);

            float tm = (t0 + t1) * 0.5f;
            cui_color color = cui_mix(accent, head, tm);
            float bell = powf(sinf((float)M_PI * tm), 1.6f);
            color = cui_alpha(color, b->alpha * gain * bell);

            cui_vec2 pts[2] = {
                { rect.x + g.hsx + p0.x, rect.y + g.hsy + p0.y },
                { rect.x + g.hsx + p1.x, rect.y + g.hsy + p1.y },
            };
            cui_draw_polyline(ui, pts, 2, width, color, false);
        }
    }

    cui_vec2 hp;
    cui_beam_point(fmod_pos(head_at, g.perimeter), &g, &hp);
    cui_draw_circle(ui, (cui_vec2){ rect.x + g.hsx + hp.x, rect.y + g.hsy + hp.y },
                    line * 0.75f, cui_alpha(head, b->alpha));
}

void cui_beam_draw(cui_ctx *ui, const cui_beam *b, cui_rect rect, cui_color accent) {
    cui_beam_draw_ex(ui, b, rect, accent, NULL);
}

/* Largest prefix of `value` that fits in `room` points, ellipsised. Binary
 * search: measuring the text at every candidate length, as the naive version
 * does, costs O(n) text shapes per frame on a long URL.
 * The caller has already measured the value and knows it overflows. */
int cui_beam_utf8_prefix(const char *value, int bytes) {
    /* value[bytes] is the byte after the cut; a continuation byte there means
     * the cut splits a codepoint, so back off to its lead byte. */
    while (bytes > 0 && (((unsigned char)value[bytes]) & 0xC0) == 0x80) bytes--;
    return bytes;
}

static void fit_value(cui_ctx *ui, float size, const char *value, float room,
                      char *out, size_t out_size) {
    int len = (int)strlen(value);
    float budget = room - size * 0.75f;      /* the ellipsis */
    char probe[256];
    int hi = len < (int)sizeof probe - 1 ? len : (int)sizeof probe - 1;
    int lo = 1, best = 0;
    while (lo <= hi) {
        int mid = lo + (hi - lo) / 2;
        snprintf(probe, sizeof probe, "%.*s", mid, value);
        if (cui_measure_text(ui, CUI_FONT_MONO, size, probe, -1).width <= budget) {
            best = mid;
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    best = cui_beam_utf8_prefix(value, best);
    if ((size_t)best > out_size - 5) best = (int)out_size - 5;
    snprintf(out, out_size, "%.*s\xE2\x80\xA6", best, value);
}

static void chip_paint(cui_ctx *ui, cui_rect rect, void *user) {
    cui_beam_chip *chip = (cui_beam_chip *)user;
    if (!chip) return;
    float size = chip->text_size > 0.0f ? chip->text_size : 12.0f;
    /* The surface and the comet share one radius: the chip's own if set,
     * else the style's, else a capsule. */
    float radius = chip->corner_radius > 0.0f ? chip->corner_radius
                 : (chip->style && chip->style->corner_radius >= 0.0f
                    ? chip->style->corner_radius : rect.h * 0.5f);

    cui_color fill = chip->fill;
    if (fill.a == 0) fill = cui_color_of(ui, CUI_COLOR_SURFACE_MUTED);
    cui_color border = chip->border;
    if (border.a == 0) border = cui_alpha(cui_color_of(ui, CUI_COLOR_BORDER_SUBTLE), 0.9f);

    cui_corners rad = CUI_CORNERS(radius);
    cui_draw_rect(ui, rect, rad, fill);
    cui_draw_rect_border(ui, rect, rad, (cui_color){ 0, 0, 0, 0 }, border, 1.0f);

    if (chip->beam) {
        cui_beam_frame(chip->beam, chip->beam->active, cui_time(ui));
        if (chip->beam->alpha > 0.001f) {
            cui_color accent = chip->accent;
            if (accent.a == 0) accent = cui_color_of(ui, CUI_COLOR_ACCENT);
            cui_beam_style st = chip->style ? *chip->style : cui_beam_style_default();
            st.corner_radius = radius;
            cui_beam_draw_ex(ui, chip->beam, rect, accent, &st);
        }
    }

    float x = rect.x + 14.0f;
    float top = rect.y + (rect.h - 17.0f) * 0.5f;
    if (chip->label && chip->label[0]) {
        cui_text_metrics m = cui_measure_text(ui, CUI_FONT_BODY, size, chip->label, -1);
        cui_draw_text(ui, CUI_FONT_BODY, size, (cui_vec2){ x, top },
                      cui_color_of(ui, CUI_COLOR_TEXT_SECONDARY), chip->label, -1);
        x += m.width + 10.0f;
    }
    const char *value = chip->value ? chip->value : "";
    float room = rect.x + rect.w - 14.0f - x;
    /* Function scope, not the if's: CUI reads the text pointer after the
     * block that produced it has ended (ASan: stack-use-after-scope). */
    char fitted[256];
    if (room > 24.0f && cui_measure_text(ui, CUI_FONT_MONO, size, value, -1).width > room) {
        fit_value(ui, size, value, room, fitted, sizeof fitted);
        value = fitted;
    }
    cui_draw_text(ui, CUI_FONT_MONO, size, (cui_vec2){ x, top },
                  cui_color_of(ui, CUI_COLOR_FOREGROUND), value, -1);
}

cui_canvas_result cui_beam_chip_draw(cui_ctx *ui, const char *id, float height,
                                     const cui_beam_chip *chip) {
    cui_canvas_result none;
    memset(&none, 0, sizeof none);
    if (!ui || !chip) return none;
    return cui_canvas(ui, id, CUI_FILL, CUI_PX(height), chip_paint, chip, sizeof *chip);
}
