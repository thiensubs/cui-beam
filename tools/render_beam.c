/* render_beam.c — the demo scene, headless, to a PNG. No window, no GPU.
 *
 *   cui_beam_render <out.png> [phase] [width] [height]
 *
 * phase is a fraction of a lap (0..1); the comets are drawn at full opacity.
 * One frame per invocation, so a shell loop over phase 0..1 gives an
 * animation: tools/gif.sh does exactly that and assembles docs/beam.gif.
 * Same arguments, same file — handy for diffing two builds of the library.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <cui/cui.h>
#include <cui/cui_render.h>
#include <cui/cui_beam.h>

typedef struct scene {
    cui_beam job;    /* the endpoint row */
    cui_beam url;    /* the base URL row, half a lap behind */
    cui_beam card;   /* a bare comet around a card */
} scene;

typedef struct card_paint {
    cui_beam *beam;
    cui_beam_style style;
} card_paint;

static void card_border(cui_ctx *ui, cui_rect rect, void *user) {
    card_paint *p = user;
    cui_draw_rect(ui, rect, CUI_CORNERS(18), cui_color_of(ui, CUI_COLOR_SURFACE));
    cui_draw_text(ui, CUI_FONT_BODY, 13, (cui_vec2){ rect.x + 16, rect.y + 14 },
                  cui_color_of(ui, CUI_COLOR_TEXT_SECONDARY),
                  "A bare comet on a rounded card, radius 18.", -1);
    cui_beam_draw_ex(ui, p->beam, rect, cui_color_of(ui, CUI_COLOR_ACCENT), &p->style);
}

static void view(cui_ctx *ui, scene *s) {
    cui_column(ui, .width = CUI_FILL, .height = CUI_FILL, .pad = 20, .gap = 12,
               .bg = CUI_COLOR_BACKGROUND) {
        cui_heading(ui, "cui-beam", 3);
        cui_beam_chip tts = { .label = "DeepSeek", .value = "POST /v1/tools/tts", .beam = &s->job };
        cui_beam_chip_draw(ui, "tts", 26, &tts);

        cui_beam_chip asr = { .label = "DeepSeek", .value = "POST /v1/tools/asr (idle)" };
        cui_beam_chip_draw(ui, "asr", 26, &asr);

        cui_beam_chip url = {
            .label = "Base URL",
            .value = "https://api.deepseek.com/v1/tools/tts?a=1&b=2&c=3&d=4",
            .beam = &s->url,
        };
        cui_beam_chip_draw(ui, "url", 26, &url);

        card_paint cp = { .beam = &s->card, .style = cui_beam_style_default() };
        cp.style.corner_radius = 18.0f;
        cui_canvas(ui, "card", CUI_FILL, CUI_PX(56), card_border, &cp, sizeof cp);
    }
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "cui_beam.png";
    float phase = argc > 2 ? (float)atof(argv[2]) : 0.25f;
    float width = argc > 3 ? (float)atof(argv[3]) : 720.0f;
    float height = argc > 4 ? (float)atof(argv[4]) : 300.0f;

    scene s;
    memset(&s, 0, sizeof s);
    cui_beam_init(&s.job);
    cui_beam_init(&s.url);
    cui_beam_init(&s.card);
    s.job.phase = phase;
    s.url.phase = phase + 0.5f;
    s.card.phase = phase + 0.25f;
    s.job.alpha = s.url.alpha = s.card.alpha = 1.0f;

    cui_sw_renderer *sw = cui_sw_create();
    cui_ctx *ui = cui_create(&(cui_ctx_desc){ .renderer = cui_sw_iface(sw), .theme = CUI_THEME_DARK });
    cui_set_viewport(ui, width, height, 1.0f);

    cui_begin_frame(ui, 0.0f);
    view(ui, &s);
    cui_end_frame(ui);

    const cui_draw_data *dd = cui_get_draw_data(ui);
    int w = dd->width_px, h = dd->height_px;
    unsigned char *px = malloc((size_t)w * (size_t)h * 4);
    if (!px) return 1;
    cui_sw_render(sw, dd, px, w, h, w * 4, CUI_SW_RGBA);
    bool ok = cui_write_png(path, px, w, h, w * 4);
    printf("%s %s (%d x %d)\n", ok ? "wrote" : "FAILED", path, w, h);

    free(px);
    cui_destroy(ui);
    cui_sw_destroy(sw);
    return ok ? 0 : 1;
}
