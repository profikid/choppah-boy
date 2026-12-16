/* SPDX-License-Identifier: MPL-2.0 */
/* CHOPPAH BOY: the instrument's panel (part of main.c's unity build): its keys, buttons and knobs by name, the pages,
 * what the pages remember, and the text helpers of the values. The shell (input.c, midi.c) says which keys and buttons
 * are down and how far the knobs turned; controls.c acts on them; view.c draws what is here.
 *
 * The behaviour of the pages is CHOPPAH's (Laurens Profittlich), as 0.5 had it, made BOY's own over the SDK's contexts. */
#include <choppah/engine/brk_context.h>
#include <choppah/engine/brk_fx.h>
#include <choppah/engine/brk_split.h>
#include <choppah/engine/adpcm.h>

/* the buttons, the knobs, and the 27 keys: 16 white, 11 black, left to right */
enum { B_FX, B_SEL, B_ENV, B_LFO, B_EDIT, B_GLO, B_HOME, B_SAVE, B_ARP, B_SEQ, B_PLAY, B_REC, B_OCTDN, B_OCTUP, NB };
enum { EN_SELECT, EN_ALGO, EN_PRESET, EN_K1, EN_K2, EN_K3, EN_K4, NE };
static const uint8_t WHITE_K[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
static const uint8_t BLACK_K[11] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};
static uint32_t held_keys, held_btn;     /* down now, a bit each (input.c) */
static int enc_acc[NE];                  /* the knobs' steps since they were last read */
static uint32_t master = 2048u;          /* the volume, 0..4096 */

static brk_engine_context_t *eng;        /* the SDK's engine and its effects (sound.c) */
static brk_fx_context_t *eng_fx;
static uint32_t now_ms(void) { return SDL_GetTicks(); }
static int32_t clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

#define brk_exp2f brk_exp2f_c            /* (the engine's shared copies) */
#define brk_log2f brk_log2f_c

/* the pages */
enum { PG_HOME, PG_GEN, PG_FX, PG_GLOBAL, PG_EDIT, PG_MIX, PG_SEQ, PG_LOOP, PG_TAP, PG_ARP, PG_SPLIT, NPAGES };
static const char *const PAD_NAME[BRK_NPADS] = {"R8", "R16", "R32", "REV", "GLT", "HLF", "STP", "GAT", "RND",
                                                "FLT", "DUB"};
#define TAPS 8u                          /* tap tempo: the last eight taps (seven intervals) average */
static struct {
    uint32_t keys, btn;                  /* as controls.c last saw them */
    uint8_t page, fx_focus;              /* fx_focus: the chain's slot the FX page tunes */
    char msg[2][24];                     /* what the last control did, in words */
    uint32_t taps[TAPS], ntaps, tap_last;   /* the taps' times, how many in this run, the last one (TAP's flash) */
    uint32_t tap_t;                      /* SEL went down then: a tap if it comes up alone */
    uint8_t tap_pend, tap_combo;         /* SEL down as a tap; something else touched while it was held */
    uint32_t oct_t, oct_rep;             /* OCT- / OCT+ held: repeats that speed up */
    int8_t pad_focus, key_focus;         /* the pad, the white key held last: K1-K4 tune it; -1 none */
    uint8_t key_layer;                   /* K1-K4 on a key held: 0 its loop, 1 its slice's effect (FX flips) */
    uint8_t key_turned;                  /* a knob turned while it is held */
    uint32_t key_since, pad_since;       /* when they were pressed */
    int16_t shown;                       /* what the knobs tune: -1 the page, 0..10 a pad, 100 + k white key k */
    uint8_t gpage;                       /* GLOBAL's part (GP_*) */
    uint8_t mpage;                       /* MIXER's part: 0 LEVELS, 1 ROUTE, 2 GROOVE */
    uint8_t rt_row;                      /* ROUTE's row: BREAK 0, LOOPS 2, SHOTS 3, MASTER 4 */
    uint8_t seq_lane, seq_step;          /* SEQ: the lane (SL_*) and the 16th (0..31) it edits */
    uint8_t rec;                         /* REC armed */
    uint8_t home_hold, home_combo;       /* HOME held on its page (up alone: its other part); PLAY pressed meanwhile */
    uint8_t fx_hold, fx_turned;          /* FX held on the FX page (up alone: the next slot); a knob turned meanwhile */
    uint8_t fx_page;                     /* the focused slot's part: MAIN, MORE, MOD (an MB COMP: MBP_*) */
    uint8_t fx_chain;                    /* the FX page's cursor on CHAIN (K1-K4: the slots' mixes) */
    uint32_t reset_t;                    /* SYSTEM's RESET ALL: when it was first turned (it asks twice) */
} ui = {.pad_focus = -1, .key_focus = -1, .shown = -1};
static void toast(const char *fmt, ...);
static void say(const char *a, const char *b)   /* what a control did (the tests read it) */
{
    char t[2][24];                       /* (a or b may be what was said last) */
    snprintf(t[0], sizeof t[0], "%s", a ? a : "");
    snprintf(t[1], sizeof t[1], "%s", b ? b : "");
    memcpy(ui.msg, t, sizeof t);
}
static void say_warn(const char *a, const char *b)   /* something you have to know: on the screen too */
{
    say(a, b);
    toast("%s%s%s", a, b && b[0] ? ": " : "", b ? b : "");
}
/* (defined further on) */
static void changed(void);               /* a setting moved: the engine hears it, SAVE has something to keep */
static void page_say(void);
static void dub_push(void);
static void break_ask(uint32_t i);
static void break_turn(int32_t d);
static void pattern_go(int32_t want);
static void pattern_pick(int32_t d);
static uint32_t crc32_of(const uint8_t *p, uint32_t n);
static uint32_t ticks24(void);
static void rc_load(void);
static void rc_midi_moves(int after);
static void rc_key_vel(int s, int down, uint32_t vel);
static void rc_role(uint32_t r);
static void midi_fx_cc(uint32_t i, uint32_t v);
static const char *base_param_name(uint32_t slot, int i);
static void undo_mark_fx(uint32_t what, uint32_t slot);
static void ab_invalidate(void);
static void seq_value(int i, char *t);
static uint32_t ed_focus_mask(void);
static void reset_all(void);
static void rc_end(void);
static void knob_value(int i, char *t);

static int slices_page(void) { return ui.page != PG_SEQ && ui.page != PG_TAP; }
static int pads_page(void) { return ui.page != PG_ARP; }   /* the black keys are the pads (not ARP's) */
static int home_page(void) { return ui.page == PG_HOME || ui.page == PG_GEN || ui.page == PG_SPLIT || ui.page == PG_LOOP; }
/* Edit recovery declarations: implementations live in seq.c, which is included after FX and the shared pages. */
enum { UNDO_RANDOM = 1, UNDO_CLEAR = 2, UNDO_LANE = 16, UNDO_STEP = 32,
       UNDO_FX_EDIT = 49, UNDO_LANE_TOGGLE = 64 };
enum { SNAP_PATTERN = 1, SNAP_FX = 5 };
static void text_cat(char *d, const char *s)
{
    while (*d)
        d++;
    while (*s)
        *d++ = *s++;
    *d = 0;
}
static uint32_t text_len(const char *t)
{
    uint32_t n = 0;
    while (t[n])
        n++;
    return n;
}
static void int_text(int32_t v, char *b)
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do
        t[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) && n < 11);
    if (v < 0)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
}
static void tenths_text(int32_t v, char *b)   /* 1700 -> "170.0" */
{
    char t[12];
    int_text(v / 10, b);
    t[0] = '.';
    t[1] = (char)('0' + (v < 0 ? -v : v) % 10);
    t[2] = 0;
    text_cat(b, t);
}
static void say_int(const char *what, int32_t v, const char *unit)
{
    char t[24];
    int_text(v, t);
    text_cat(t, unit);
    say(what, t);
}
static float knob_f(float v, int32_t d, float step, float lo, float hi)
{
    v += (float)d * step;
    return v < lo ? lo : v > hi ? hi : v;
}
/* ------------------------------------------------------------- the FX chain --- */

static void hz_text(float hz, char *t)   /* 340 -> "340HZ", 1234 -> "1.2K" */
{
    t[0] = 0;
    if (hz >= 1000.0f) {
        tenths_text((int32_t)(hz / 100.0f + 0.5f), t);
        text_cat(t, "K");
    } else {
        int_text((int32_t)(hz + 0.5f), t);
        text_cat(t, "HZ");
    }
}
static void hundredths_text(float v, char *t)   /* 0.25 -> "0.25" (0..99.99) */
{
    int32_t c = (int32_t)(v * 100.0f + 0.5f);
    char d[4];
    int_text(c / 100, t);
    text_cat(t, ".");
    d[0] = (char)('0' + c / 10 % 10);
    d[1] = (char)('0' + c % 10);
    d[2] = 0;
    text_cat(t, d);
}
static void pct_text(float v, char *t)   /* 0.42 -> "42%" */
{
    int_text((int32_t)(v * 100.0f + (v < 0.0f ? -0.5f : 0.5f)), t);
    text_cat(t, "%");
}
static void signed_tenths(float v, const char *unit, char *t)   /* -1.5 -> "-1.5ST" */
{
    int32_t x = (int32_t)(v * 10.0f + (v < 0.0f ? -0.5f : 0.5f));
    t[0] = x > 0 ? '+' : 0;
    t[1] = 0;
    tenths_text(x, t + (x > 0));
    if (x < 0 && x > -10) {              /* tenths_text drops the sign of -0.x */
        t[0] = '-';
        tenths_text(-x, t + 1);
    }
    text_cat(t, unit);
}
static void times_text(float v, char *t) /* 0.5 -> "x0.50" */
{
    int32_t x = (int32_t)(v * 100.0f + 0.5f);
    char d[8];
    t[0] = 'x';
    int_text(x / 100, t + 1);
    text_cat(t, ".");
    d[0] = (char)('0' + x / 10 % 10);
    d[1] = (char)('0' + x % 10);
    d[2] = 0;
    text_cat(t, d);
}
