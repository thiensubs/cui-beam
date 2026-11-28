/* beam_demo.c — the smallest app that shows every shape the library has:
 * a chip with a job running, an idle chip, a chip whose value does not fit,
 * and a bare comet around a card. Space toggles the jobs.
 */
#include <stdbool.h>

#include <cui/cui.h>
#include <cui/cui_app.h>
#include <cui/cui_beam.h>

typedef struct demo {
    cui_beam job;      /* the endpoint rows */
    cui_beam card;     /* a comet around a whole card */
    bool running;
} demo;

typedef struct card_paint {
    cui_beam *beam;
    cui_beam_style style;
} card_paint;

static void card_border(cui_ctx *ui, cui_rect rect, void *user) {
    card_paint *p = user;
    cui_draw_rect(ui, rect, CUI_CORNERS(18), cui_color_of(ui, CUI_COLOR_SURFACE));
    cui_draw_text(ui, CUI_FONT_BODY, 13, (cui_vec2){ rect.x + 16, rect.y + 16 },
                  cui_color_of(ui, CUI_COLOR_TEXT_SECONDARY),
                  "A bare comet on a rounded card, radius 18, no chip.", -1);
    cui_beam_frame(p->beam, p->beam->active, cui_time(ui));
    cui_beam_draw_ex(ui, p->beam, rect, cui_color_of(ui, CUI_COLOR_ACCENT), &p->style);
}

int main(void) {
    demo d;
    cui_beam_init(&d.job);
    cui_beam_init(&d.card);

    cui_app *app = cui_app_create(&(cui_app_desc){
        .title = "cui-beam", .width = 860, .height = 560,
        .min_width = 640, .min_height = 420,
        .continuous = true, .accent = CUI_ACCENT_BLUE,
        .app_id = "org.cui.beam.demo",
    });
    if (!app) return 1;

    while (cui_app_frame(app)) {
        cui_ctx *ui = cui_app_ui(app);
        if (cui_shortcut(ui, 0, CUI_KEY_SPACE)) d.running = !d.running;

        d.job.active = d.running;
        d.card.active = d.running;

        cui_column(ui, .width = CUI_FILL, .height = CUI_FILL, .pad = 24, .gap = 16) {
            cui_heading(ui, "cui-beam", 3);
            cui_secondary(ui, "A comet that says the endpoint is working. Space starts and stops the jobs.");

            cui_beam_chip tts = { .label = "DeepSeek", .value = "POST /v1/tools/tts", .beam = &d.job };
            cui_beam_chip_draw(ui, "tts", 26, &tts);

            cui_beam_chip asr = { .label = "DeepSeek", .value = "POST /v1/tools/asr" };
            cui_beam_chip_draw(ui, "asr", 26, &asr);

            cui_beam_chip url = {
                .label = "Base URL",
                .value = "https://api.deepseek.com/v1/tools/tts?this=is&a=very&long=value&that=does&not=fit",
                .beam = &d.job,
            };
            cui_beam_chip_draw(ui, "url", 26, &url);

            card_paint cp = { .beam = &d.card, .style = cui_beam_style_default() };
            cp.style.corner_radius = 18.0f;
            cui_canvas(ui, "card", CUI_FILL, CUI_PX(72), card_border, &cp, sizeof cp);

            if (cui_button(ui, d.running ? "Stop the jobs" : "Run the jobs")) d.running = !d.running;
            cui_secondary(ui, "Reduce Motion (macOS Accessibility, Windows animation settings, "
                              "or CUI_BEAM_REDUCED_MOTION=1) pins the comet to a still frame.");
        }
    }
    cui_app_destroy(app);
    return 0;
}
