/* test_beam_logic.c — the clock, the fade, and the border geometry.
 * No window, no GPU, no network. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cui_beam_internal.h"
#include <cui/cui_beam.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#if defined(_WIN32)
#define setenv(k, v, o) _putenv_s(k, v)
#endif

static int failures;

#define CHECK(cond) do { if (!(cond)) { \
    printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

static void step(cui_beam *b, bool active, double *t, double dt) {
    *t += dt;
    cui_beam_frame(b, active, *t);
}

static void test_clock(void) {
    cui_beam b;
    cui_beam_init(&b);
    CHECK(b.phase == 0.25 && b.alpha == 0.0f && !b.active);

    double t = 100.0;
    step(&b, true, &t, 0.0);          /* the first frame only sets the clock */
    for (int i = 0; i < 60; i++) step(&b, true, &t, 1.0 / 60.0);
    CHECK(b.active);
    /* one second at the default 2.4 s lap, from a quarter lap */
    CHECK(fabs(b.phase - (0.25 + 1.0 / 2.4)) < 1e-4);

    /* a stalled run loop steps by at most 0.1 s, never by the whole stall */
    double before = b.phase;
    step(&b, true, &t, 30.0);
    CHECK(fabs(b.phase - before - 0.1 / 2.4) < 1e-4);

    /* idle: the comet holds still and fades out */
    before = b.phase;
    for (int i = 0; i < 120; i++) step(&b, false, &t, 1.0 / 60.0);
    CHECK(b.phase == before);
    CHECK(b.alpha == 0.0f);

    /* fade in */
    cui_beam_init(&b);
    t = 100.0;
    step(&b, true, &t, 0.0);
    for (int i = 0; i < 30; i++) step(&b, true, &t, 1.0 / 60.0);
    CHECK(b.alpha > 0.9f && b.alpha <= 1.0f);

    /* a custom lap is honoured */
    cui_beam_init(&b);
    b.lap_seconds = 1.0;
    t = 100.0;
    step(&b, true, &t, 0.0);
    for (int i = 0; i < 60; i++) step(&b, true, &t, 1.0 / 60.0);
    CHECK(fabs(b.phase - 0.25) < 1e-4);   /* exactly one lap */
}

static void test_reduce_motion(void) {
    setenv("CUI_BEAM_REDUCED_MOTION", "1", 1);
    CHECK(cui_beam_reduce_motion());
    cui_beam b;
    cui_beam_init(&b);
    double t = 0.0;
    step(&b, true, &t, 1.0 / 60.0);
    CHECK(b.reduce_motion);
    CHECK(b.phase == 0.15);
    for (int i = 0; i < 30; i++) step(&b, true, &t, 1.0 / 60.0);
    CHECK(b.phase == 0.15);      /* a still frame, not a moving one */
    setenv("CUI_BEAM_REDUCED_MOTION", "0", 1);
    CHECK(!cui_beam_reduce_motion());
    step(&b, true, &t, 1.0 / 60.0);
    CHECK(!b.reduce_motion);
    CHECK(b.phase > 0.15);
}

static void test_geometry(void) {
    cui_beam_geom g;
    /* capsule: the radius is half the short side */
    cui_beam_geometry(&g, (cui_rect){ 0, 0, 100, 40 }, -1.0f);
    CHECK(g.radius == 20.0f && g.ihx == 30.0f && g.ihy == 0.0f);
    CHECK(fabsf(g.perimeter - (120.0f + (float)(2.0 * M_PI * 20.0))) < 1e-3f);

    /* square corners */
    cui_beam_geometry(&g, (cui_rect){ 0, 0, 100, 40 }, 0.0f);
    CHECK(g.radius == 0.0f && fabsf(g.perimeter - 280.0f) < 1e-3f);

    /* an over-large radius is clamped to the short side */
    cui_beam_geometry(&g, (cui_rect){ 0, 0, 100, 40 }, 500.0f);
    CHECK(g.radius == 20.0f);

    /* the path is continuous: consecutive samples are one step apart, never a
     * jump. This is what breaks when a branch of the border walk is wrong. */
    cui_beam_geometry(&g, (cui_rect){ 0, 0, 320, 26 }, -1.0f);
    int n = 4000;
    float step_len = g.perimeter / (float)n;
    cui_vec2 prev, cur;
    cui_beam_point(0.0f, &g, &prev);
    CHECK(fabsf(prev.x - g.hsx) < 1e-4f && fabsf(prev.y) < 1e-4f);
    for (int i = 1; i <= n; i++) {
        cui_beam_point(step_len * (float)i, &g, &cur);
        float d = hypotf(cur.x - prev.x, cur.y - prev.y);
        if (!(d <= step_len + 1e-3f)) {
            printf("FAIL geometry discontinuity at s=%.3f: step %.5f > %.5f\n",
                   step_len * (float)i, d, step_len);
            failures++;
            break;
        }
        CHECK(fabsf(cur.x) <= g.hsx + 1e-3f && fabsf(cur.y) <= g.hsy + 1e-3f);
        prev = cur;
    }

    /* and the same on a square-cornered rect, where the arcs are zero length */
    cui_beam_geometry(&g, (cui_rect){ 0, 0, 100, 40 }, 0.0f);
    step_len = g.perimeter / (float)n;
    cui_beam_point(0.0f, &g, &prev);
    for (int i = 1; i <= n; i++) {
        cui_beam_point(step_len * (float)i, &g, &cur);
        float d = hypotf(cur.x - prev.x, cur.y - prev.y);
        CHECK(d <= step_len + 1e-3f);
        prev = cur;
    }
}

static void test_utf8(void) {
    CHECK(cui_beam_utf8_prefix("abcd", 2) == 2);
    CHECK(cui_beam_utf8_prefix("abcd", 4) == 4);
    CHECK(cui_beam_utf8_prefix("abcd", 0) == 0);

    /* a + 2-byte ư + b: a cut inside ư backs off to the 'a' */
    const char *two = "a\xC6\xB0" "b";
    CHECK(cui_beam_utf8_prefix(two, 2) == 1);
    CHECK(cui_beam_utf8_prefix(two, 1) == 1);
    CHECK(cui_beam_utf8_prefix(two, 3) == 3);

    /* x + 4-byte emoji + y */
    const char *four = "x\xF0\x9F\x99\x82" "y";
    CHECK(cui_beam_utf8_prefix(four, 2) == 1);
    CHECK(cui_beam_utf8_prefix(four, 4) == 1);
    CHECK(cui_beam_utf8_prefix(four, 5) == 5);

    /* invariant over every possible cut of a Vietnamese string: the cut never
     * lands on a continuation byte, so the prefix is always valid UTF-8 */
    const char *vi = "ch\xC6\xB0\xE1\xBB\x9D \xC4\x91\xC6\xB0\xE1\xBB\x9Dng d\xE1\xBA\xABn";
    int len = (int)strlen(vi);
    for (int i = 0; i <= len; i++) {
        int p = cui_beam_utf8_prefix(vi, i);
        CHECK(p >= 0 && p <= i);
        CHECK(p == 0 || (((unsigned char)vi[p]) & 0xC0) != 0x80);
    }
}

static void test_now(void) {
    double a = cui_beam_now();
    double b = cui_beam_now();
    CHECK(a > 0.0 && b >= a);
}

int main(void) {
    setenv("CUI_BEAM_REDUCED_MOTION", "0", 1);
    test_clock();
    test_reduce_motion();
    test_geometry();
    test_utf8();
    test_now();
    if (failures) {
        printf("%d checks failed\n", failures);
        return 1;
    }
    printf("cui-beam logic: all checks passed\n");
    return 0;
}
