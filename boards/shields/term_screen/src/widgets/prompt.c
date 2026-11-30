/* W1 prompt (SPEC §7.1): `corne ~ ❯ status█`. Static for PLAN 2.4. */
#include <term_screen/palette.h>

#include "common.h"
#include "fonts.h"
#include "widgets.h"

void ts_prompt_init(lv_obj_t *screen) {
    lv_obj_t *text = ts_text(screen, 20, 13, &meslo_14);

    ts_run(text, "corne ", TS_PINK);
    ts_run(text, "~", TS_BLUE);
    ts_run(text, " ", TS_TEXT);
    ts_run(text, TS_GLYPH_PROMPT, TS_GREEN);
    ts_run(text, " status", TS_TEXT);
    ts_run(text, TS_GLYPH_CURSOR, TS_ROSEWATER);
    ts_text_refresh(text);
}
