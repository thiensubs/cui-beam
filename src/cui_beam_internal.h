/* Border geometry, exposed to the tests only. Not installed. */
#ifndef CUI_BEAM_INTERNAL_H
#define CUI_BEAM_INTERNAL_H

#include <cui/cui.h>

typedef struct cui_beam_geom {
    float hsx, hsy;      /* half extents */
    float radius;        /* resolved corner radius */
    float ihx, ihy;      /* half extents of the straight part */
    float perimeter;     /* total length of the border, points */
} cui_beam_geom;

/* Resolves `radius` (<0 = capsule) against `rect` and measures the border. */
void cui_beam_geometry(cui_beam_geom *g, cui_rect rect, float radius);

/* Point at `s` points along the border, relative to the rect's centre. */
void cui_beam_point(float s, const cui_beam_geom *g, cui_vec2 *out);

/* Largest codepoint boundary at or before `bytes`: never cuts a UTF-8
 * sequence in half. Exposed for the tests. */
int cui_beam_utf8_prefix(const char *value, int bytes);

#endif /* CUI_BEAM_INTERNAL_H */
