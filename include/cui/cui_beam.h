/*
 * cui_beam — a comet that runs along a rounded border, for CUI.
 *
 * The idea comes from ismnoiet/border-beam-ios (MIT): the border is
 * parameterised by distance along the edge rather than by angle around the
 * centre, so the comet stays perpendicular to the edge it travels and the
 * corners come out round. CUI has no blur, so the glow is a stack of wide,
 * faint polylines under one crisp one — the same read at a fraction of the
 * work. CUI also has no z-order: draw calls only reach the screen from a
 * canvas paint callback, so this library ships the widget as well as the
 * line: `cui_beam_chip` is the rounded row with a label, a value and the
 * comet on its own border.
 *
 * The beam means "this endpoint is working right now": a job running, a
 * server answering, a request in flight.
 *
 *     static cui_beam beam;                  // wherever your app state lives
 *
 *     void view (cui_ctx *ui, app *a) {
 *         cui_beam_frame(&a->beam, a->job_running, cui_time(ui));
 *         cui_beam_chip chip = {
 *             .label = "DeepSeek", .value = "POST /v1/tools/tts",
 *             .beam  = &a->beam,
 *         };
 *         cui_beam_chip_draw(ui, "endpoint", 26, &chip);
 *     }
 *
 * While the comet is visible the library asks CUI for the next frame, so an
 * event-driven host animates without extra code. Reduce Motion pins it to a
 * still frame instead of moving it.
 */
#ifndef CUI_BEAM_H
#define CUI_BEAM_H

#include <stdbool.h>

#include <cui/cui.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CUI_BEAM_VERSION_MAJOR 1
#define CUI_BEAM_VERSION_MINOR 0
#define CUI_BEAM_VERSION_PATCH 0

#ifndef CUI_BEAM_API
#define CUI_BEAM_API
#endif

/* The ticking state. One per beam, kept in whatever owns the view; it is
 * plain data, so a struct copy, a `memset` or a static zero is fine. */
typedef struct cui_beam {
    double phase;        /* 0..1, position along the border; the comet's head */
    double last_t;       /* clock of the previous step, seconds; 0 = not started */
    double lap_seconds;  /* one lap at speed 1; 0 gives 2.4 */
    float alpha;         /* 0..1, eased towards `active` */
    bool active;         /* set every frame by the view: is the job running */
    bool reduce_motion;  /* filled in by cui_beam_frame */
} cui_beam;

/* Look of the comet. A zeroed struct is valid: zero fields take the default,
 * except `corner_radius`, where a negative value means "capsule". Start from
 * cui_beam_style_default() when in doubt. */
typedef struct cui_beam_style {
    float line_width;     /* the crisp stroke, points; 0 = 2 */
    float corner_radius;  /* <0: capsule; >=0: that radius, clamped to half the short side */
    float comet_points;   /* comet length target in points, so a long border does not
                             get a comet that spans a whole edge; 0 = 320 */
    float comet_min;      /* comet length floor as a fraction of the lap; 0 = 0.18 */
    float comet_max;      /* comet length ceiling, fraction of the lap; 0 = 0.5 */
    int   glow_passes;    /* 0..3 wide-to-narrow faint passes under the crisp line;
                             the widths fall 3.0, 1.7, 1.0 times the line; <0 = 3 */
    float glow_scale;     /* widest glow in line widths; 0 = 3 */
} cui_beam_style;

CUI_BEAM_API cui_beam_style cui_beam_style_default(void);

/* Zeroes the state and parks the head at a quarter lap, so a still frame
 * (Reduce Motion) has the comet on an edge rather than on a corner. */
CUI_BEAM_API void cui_beam_init(cui_beam *b);

/* Monotonic seconds. Same clock as cui_time() but usable without a context. */
CUI_BEAM_API double cui_beam_now(void);

/* The system's Reduce Motion preference: CFPreferences on macOS,
 * SPI_GETCLIENTAREAANIMATION on Windows, and on Linux nothing — set the
 * environment variable CUI_BEAM_REDUCED_MOTION=1 yourself there. The
 * variable overrides the system answer on every platform. */
CUI_BEAM_API bool cui_beam_reduce_motion(void);

/* Advances the comet and the fade. Call once per frame; `now` from
 * cui_time(ui) or cui_beam_now(). A stalled run loop does not leap: the
 * step is capped at 0.1 s. */
CUI_BEAM_API void cui_beam_frame(cui_beam *b, bool active, double now);

/* Draws the comet on the border of `rect`, clipped by the owning canvas.
 * Call from a canvas paint callback — CUI drops draw calls made anywhere
 * else. `accent` may be a literal color or a theme token such as
 * CUI_COLOR_ACCENT; the head tint and the glow derive from it. */
CUI_BEAM_API void cui_beam_draw(cui_ctx *ui, const cui_beam *b, cui_rect rect,
                                cui_color accent);
CUI_BEAM_API void cui_beam_draw_ex(cui_ctx *ui, const cui_beam *b, cui_rect rect,
                                   cui_color accent, const cui_beam_style *style);

/* A rounded row that carries the comet on its own border: "DeepSeek
 * POST /v1/tools/tts", "Base URL https://api.deepseek.com". `label` may be
 * NULL, `value` is drawn in mono and cut with an ellipsis when it does not
 * fit, `beam` may be NULL for a plain row. The comet and the surface share
 * one corner radius: the chip's if set, else the style's, else a capsule.
 *
 * The struct is copied into CUI's frame memory at submit, but the strings are
 * not: they must stay valid until cui_end_frame. Use cui_frame_alloc for
 * anything built per frame. */
typedef struct cui_beam_chip {
    const char *label;
    const char *value;
    cui_beam *beam;
    cui_color accent;         /* alpha 0: the theme accent */
    cui_color fill;           /* alpha 0: the theme's muted surface */
    cui_color border;         /* alpha 0: the theme's subtle border */
    float text_size;          /* 0: 12 */
    float corner_radius;      /* <=0: capsule; >0: that radius */
    const cui_beam_style *style;  /* NULL: cui_beam_style_default() */
} cui_beam_chip;

/* `height` in points; 26 is the designed size. The row is a plain canvas:
 * not focusable and no keyboard activation of its own. The returned result
 * carries the rect, hover and click, for callers that want click-to-copy. */
CUI_BEAM_API cui_canvas_result cui_beam_chip_draw(cui_ctx *ui, const char *id, float height,
                                                  const cui_beam_chip *chip);

#ifdef __cplusplus
}
#endif

#endif /* CUI_BEAM_H */
