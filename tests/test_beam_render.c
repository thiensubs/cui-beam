/* test_beam_render.c — the comet as CUI actually emits it, headless.
 *
 * Hashes the vertex stream rather than the pixels: the rasteriser is CUI's,
 * so if two builds emit the same vertices they draw the same picture.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <cui/cui.h>
#include <cui/cui_render.h>
#include <cui/cui_beam.h>

#if defined(_WIN32)
#define setenv(k, v, o) _putenv_s(k, v)
#endif

static int failures;
#define CHECK(cond) do { if (!(cond)) { \
    printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

typedef struct probe {
    const cui_beam *beam;
    cui_beam_style style;
} probe;

static void paint(cui_ctx *ui, cui_rect rect, void *user) {
    probe *p = user;
    cui_beam_draw_ex(ui, p->beam, rect, CUI_RGB(0x4f8cff), &p->style);
}

typedef struct shot {
    uint64_t hash;
    int vertices;
} shot;

static uint64_t fnv(const void *data, size_t bytes) {
    const unsigned char *p = data;
    uint64_t h = 1469598103934665603ull;
    for (size_t i = 0; i < bytes; i++) {
        h ^= p[i];
        h *= 1099511628211ull;
    }
    return h;
}

static shot render(cui_ctx *ui, const cui_beam *b, const cui_beam_style *style, float dt) {
    probe p = { .beam = b, .style = style ? *style : cui_beam_style_default() };
    cui_begin_frame(ui, dt);
    cui_canvas(ui, "probe", CUI_FILL, CUI_FILL, paint, &p, sizeof p);
    cui_end_frame(ui);
    const cui_draw_data *dd = cui_get_draw_data(ui);
    shot s = { 0, dd->vertex_count };
    if (dd->vertex_count > 0)
        s.hash = fnv(dd->vertices, (size_t)dd->vertex_count * sizeof(cui_vertex));
    return s;
}

int main(void) {
    setenv("CUI_BEAM_REDUCED_MOTION", "0", 1);
    cui_sw_renderer *sw = cui_sw_create();
    cui_ctx *ui = cui_create(&(cui_ctx_desc){ .renderer = cui_sw_iface(sw), .theme = CUI_THEME_DARK });
    cui_set_viewport(ui, 480, 80, 1.0f);

    cui_beam b;
    cui_beam_init(&b);
    b.alpha = 1.0f;
    b.active = true;

    shot off = render(ui, &b, NULL, 0.0f);       /* alpha still 0 before a frame */
    b.alpha = 0.0f;
    off = render(ui, &b, NULL, 0.0f);
    CHECK(off.vertices == 0);                    /* invisible beam draws nothing */

    b.alpha = 1.0f;
    b.phase = 0.25;
    shot a = render(ui, &b, NULL, 0.0f);
    CHECK(a.vertices > 0);
    shot a2 = render(ui, &b, NULL, 0.0f);
    CHECK(a.hash == a2.hash);                    /* deterministic */

    b.phase = 0.55;
    shot c = render(ui, &b, NULL, 0.0f);
    CHECK(c.hash != a.hash);                     /* the comet moved */
    CHECK(c.vertices == a.vertices);             /* same number of segments */

    b.phase = 0.25;
    cui_beam_style crisp = cui_beam_style_default();
    crisp.glow_passes = 0;
    shot no_glow = render(ui, &b, &crisp, 0.0f);
    CHECK(no_glow.vertices < a.vertices);        /* fewer passes, fewer vertices */

    cui_beam_style thin = cui_beam_style_default();
    thin.line_width = 1.0f;
    shot thinner = render(ui, &b, &thin, 0.0f);
    CHECK(thinner.hash != a.hash);               /* the stroke width is honoured */

    /* a chip paints its surface, its text and its comet in one canvas */
    cui_beam_chip chip = { .label = "DeepSeek", .value = "POST /v1/tools/tts", .beam = &b };
    cui_begin_frame(ui, 0.0f);
    cui_beam_chip_draw(ui, "chip", 26, &chip);
    cui_end_frame(ui);
    CHECK(cui_get_draw_data(ui)->vertex_count > 0);

    /* a long value must not crash the ellipsis fitting */
    char long_value[512];
    memset(long_value, 'x', sizeof long_value - 1);
    long_value[sizeof long_value - 1] = 0;
    chip.value = long_value;
    cui_begin_frame(ui, 0.0f);
    cui_beam_chip_draw(ui, "chip", 26, &chip);
    cui_end_frame(ui);
    CHECK(cui_get_draw_data(ui)->vertex_count > 0);

    cui_destroy(ui);
    cui_sw_destroy(sw);
    if (failures) {
        printf("%d checks failed\n", failures);
        return 1;
    }
    printf("cui-beam render: all checks passed\n");
    return 0;
}
