/* SPDX-License-Identifier: MPL-2.0 */
/* CHOPPAH BOY: the FX page: the master chain's slots, their settings and the chain drawn. (Part of main.c's
 * unity build.) */

/* -------------------------------------------------- the slots the views edit --- */
/* The FX views edit a slot of the chain (the FX page: 0..3) or a black key's effect on the ARP page . The ARP page's state lives here, for the views (arp.c
 * plays it) */
static uint16_t pfx_held, pfx_latched;   /* bit i: black key i held (pressed on ARP); latched (SEL + the key) */
static uint8_t pfx_sel, pfx_part;        /* the key the ARP page shows (K1-K4 edit it), its part (MAIN MORE MOD) */
static uint8_t pfx_vox[NPFX];            /* each key's voice in the engine + 1 (0: none) */
static uint8_t pfx_owner[BRK_PAD_V];     /* each voice's key + 1 (0: free) */
static uint32_t pfx_age[BRK_PAD_V];      /* when it was given (a fifth key takes the oldest) */
static uint32_t pfx_on(void) { return (uint32_t)(pfx_held | pfx_latched); }
static uint32_t fxk(void) { return ui.page == PG_ARP ? BRK_FX_SLOTS + pfx_sel % NPFX : ui.fx_focus % BRK_FX_SLOTS; }
static brk_fxslot_t *usl(uint32_t k) { return k < BRK_FX_SLOTS ? chs(k) : pfx_at(k - BRK_FX_SLOTS); }
static brk_fxx_t *uxx(uint32_t k) { return k < BRK_FX_SLOTS ? chx(k) : pfxx_at(k - BRK_FX_SLOTS); }
static uint8_t *fx_pg(void) { return ui.page == PG_ARP ? &pfx_part : &ui.fx_page; }
#define FXPG (*fx_pg())                  /* the shown slot's part: the FX page's, or the ARP page's own */
/* each effect's settings, as the foot names them (K1-K3; K4 is MIX) */
static const char *const FXP_NAME[BRK_NFXT][3] = {
    {"", "", ""}, {"CUTOFF", "RESO", "MODE"}, {"BITS", "RATE", "DRIVE"}, {"GAIN", "TONE", "LEVEL"},
    {"AMOUNT", "ATTACK", "RELEASE"}, {"RATE", "DEPTH", "FEEDBK"}, {"FREQ", "SPREAD", ""}, {"RATE", "DEPTH", "PAN"},
    {"SIZE", "TONE", "PRE"}, {"TIME", "FEEDBK", "TONE"}, {"LOW", "MID", "HIGH"}, {"DRIVE", "WARMTH", "WOW"},
    {"LOW", "MID", "HIGH"}, {"DRIVE", "KNEE", "CEILING"}, {"THRESH", "KEY", "RANGE"}};
/* ------------------------------------------------------- MB COMP's detail --- */
/* an MB COMP focused has six parts: AMOUNT (the slot's own knobs: each band's amount, MIX), each band's
 * THRESH RATIO ATTACK RELEASE, GAIN (each band's level after it, SOLO) and X-OVER (the splits, KNEE, OUTPUT). FX
 * again steps them, then on to the next slot; SELECT still picks the slot (and starts at AMOUNT) */
enum { MBP_AMOUNT, MBP_LOW, MBP_MID, MBP_HIGH, MBP_GAIN, MBP_XOVER, NMBP };
static const char *const MBP_NAME[NMBP] = {"AMOUNT", "LOW", "MID", "HIGH", "GAIN", "X-OVER"};
static const char *const MBP_TAB[NMBP] = {"AMT", "LOW", "MID", "HIGH", "GAIN", "XOVER"};
static const char *const MB_BAND_NAME[MB_BANDS] = {"LOW", "MID", "HIGH"};
static const char *const MBK_BAND[4] = {"THRESH", "RATIO", "ATTACK", "RELEASE"};
static const char *const MBK_GAIN[4] = {"LOW", "MID", "HIGH", "SOLO"};
static const char *const MBK_XOVER[4] = {"LOW X", "HIGH X", "KNEE", "OUTPUT"};
/* each knob's step a detent: 1 dB of threshold, a ratio, 0.5 dB of gain, knee and output */
static const float MB_STEP[NMBP][4] = {{0.0f, 0.0f, 0.0f, 0.0f},
                                       {1.0f / 48.0f, 1.0f / 14.0f, 0.02f, 0.02f},
                                       {1.0f / 48.0f, 1.0f / 14.0f, 0.02f, 0.02f},
                                       {1.0f / 48.0f, 1.0f / 14.0f, 0.02f, 0.02f},
                                       {1.0f / 48.0f, 1.0f / 48.0f, 1.0f / 48.0f, 0.0f},
                                       {0.02f, 0.02f, 1.0f / 24.0f, 1.0f / 48.0f}};
static int mb_detail(uint32_t slot)      /* the focused MB COMP past AMOUNT: K1-K4 edit its detail */
{
    return slot == fxk() && usl(slot)->type == FXT_MBCOMP &&
           FXPG != MBP_AMOUNT && FXPG < NMBP;
}
static const char *mb_knob_name(int i)
{
    return FXPG == MBP_GAIN ? MBK_GAIN[i & 3] : FXPG == MBP_XOVER ? MBK_XOVER[i & 3] : MBK_BAND[i & 3];
}
static float *mb_knob_val(brk_mbc_t *m, int i)   /* the setting knob i turns (0: SOLO, not a float) */
{
    uint32_t b = (uint32_t)(FXPG - MBP_LOW) % MB_BANDS;
    i &= 3;
    if (FXPG == MBP_GAIN)
        return i < 3 ? &m->gain[i] : 0;
    if (FXPG == MBP_XOVER)
        return i == 0 ? &m->xlo : i == 1 ? &m->xhi : i == 2 ? &m->knee : &m->out;
    return i == 0 ? &m->thr[b] : i == 1 ? &m->ratio[b] : i == 2 ? &m->att[b] : &m->rel[b];
}
static void db_text(float db, char *t)   /* "+3.5DB", "-30.0DB", "0 DB" */
{
    t[0] = 0;
    if (db > -0.05f && db < 0.05f)
        text_cat(t, "0 DB");
    else
        signed_tenths(db, "DB", t);
}
static void ms_text(float ms, char *t)   /* "0.4MS", "150MS" */
{
    t[0] = 0;
    if (ms < 9.95f)
        tenths_text((int32_t)(ms * 10.0f + 0.5f), t);
    else
        int_text((int32_t)(ms + 0.5f), t);
    text_cat(t, "MS");
}
static void ratio_text(float r, char *t) /* "OFF", "2.5:1", "8:1", "LIMIT" */
{
    int32_t r10 = (int32_t)(r * 10.0f + 0.5f);
    t[0] = 0;
    if (r >= 999.0f)
        text_cat(t, "LIMIT");
    else if (r10 <= 10)
        text_cat(t, "OFF");
    else {
        if (r10 % 10)
            tenths_text(r10, t);
        else
            int_text(r10 / 10, t);
        text_cat(t, ":1");
    }
}
static void mb_value(int i, char *t)
{
    brk_mbc_t *m = chm(ui.fx_focus % BRK_FX_SLOTS);
    float *v;
    i &= 3;
    t[0] = 0;
    if (FXPG == MBP_GAIN && i == 3) {
        text_cat(t, m->solo && m->solo <= MB_BANDS ? MB_BAND_NAME[m->solo - 1u] : "OFF");
        return;
    }
    v = mb_knob_val(m, i);
    if (FXPG == MBP_GAIN)
        db_text(brk_mb_db24(*v), t);
    else if (FXPG == MBP_XOVER) {
        if (i == 0)
            hz_text(brk_mb_xlo_hz(*v), t);
        else if (i == 1)
            hz_text(brk_mb_xhi_hz(*v), t);
        else if (i == 2) {               /* (a width: no sign) */
            if (*v < 0.01f)
                text_cat(t, "HARD");
            else {
                tenths_text((int32_t)(brk_mb_knee_db(*v) * 10.0f + 0.5f), t);
                text_cat(t, "DB");
            }
        } else
            db_text(brk_mb_db24(*v), t);
    } else if (i == 0)
        db_text(brk_mb_thr_db(*v), t);
    else if (i == 1)
        ratio_text(brk_mb_ratio(*v), t);
    else
        ms_text(i == 2 ? brk_mb_att_ms(*v) : brk_mb_rel_ms(*v), t);
}
static void mb_knob_turn(int i, int32_t d)
{
    brk_mbc_t *m = chm(ui.fx_focus % BRK_FX_SLOTS);
    char t[16], n[24];
    i &= 3;
    if (FXPG == MBP_GAIN && i == 3)
        m->solo = (uint8_t)clamp((int32_t)m->solo + (d > 0 ? 1 : -1), 0, MB_BANDS);
    else {
        float *v = mb_knob_val(m, i);
        *v = knob_f(*v, d, MB_STEP[FXPG % NMBP][i], 0.0f, 1.0f);
    }
    mb_value(i, t);
    n[0] = 0;
    if (FXPG >= MBP_LOW && FXPG <= MBP_HIGH) {   /* "LOW RATIO" */
        text_cat(n, MB_BAND_NAME[FXPG - MBP_LOW]);
        text_cat(n, " ");
    } else if (FXPG == MBP_GAIN && i < 3)
        text_cat(n, "GAIN ");
    text_cat(n, mb_knob_name(i));
    say(n, t);
    changed();
}
/* ------------------------------------------- the other effects' MORE and MOD --- */
/* every other effect has three parts: MAIN (its settings, as always), MORE (brk_fxx_t x[0..3]: XK) and
 * MOD (x[4..7]: a modulator on one of its settings). SELECT walks them, then on to the next slot (A-49c) */
enum { XP_MAIN, XP_MORE, XP_MOD, NXP };
static const char *const XP_NAME[NXP] = {"MAIN", "MORE", "MOD"};
enum { XU_PCT, XU_HZ, XU_DB, XU_CH, XU_MS, XU_DEG, XU_Q, XU_HZF, XU_MSL };
/* each effect's MORE knobs, one after another (XK_AT: where each effect's start; the next one's start ends it): a
 * name, its unit, the choices' count, OFF at an end (1: at 0, 2: at 1), then its range (lo, hi) or its choices */
typedef struct {
    const char *name;
    uint8_t unit, n, off;
    union { float r[2]; const char *const *ch; } u;
} xk_t;
static const char *const CH_SLOPE[2] = {"12 DB", "24 DB"}, *const CH_DSHAPE[4] = {"SOFT", "TUBE", "HARD", "FOLD"};
static const char *const CH_RATIO[8] = {"1.5:1", "2:1", "3:1", "4:1", "6:1", "8:1", "12:1", "20:1"};
static const char *const CH_WAVE[3] = {"SINE", "TRI", "SQUARE"}, *const CH_RMODE[2] = {"RING", "AM"};
static const char *const CH_TSHAPE[4] = {"SINE", "TRI", "SQUARE", "SAW"};
static const char *const CH_BGTRIG[BG_TRIGS] = {"LEVEL", "DUCK", "STEP", "SLICE"};
static const char *const CH_BGSCOPE[BG_SCOPES] = {"ALL", "BAND", "BELOW", "ABOVE"};
static const xk_t XK[] = {
    {"DRIVE", XU_PCT, 0, 0, {{0}}},
    {"SLOPE", XU_CH, 2, 0, {.ch = CH_SLOPE}},
    {"SPREAD", XU_PCT, 0, 0, {{0}}},
    {"TONE", XU_HZ, 0, 2, {.r = {1000.0f, 20000.0f}}},
    {"DITHER", XU_PCT, 0, 0, {{0}}},
    {"SHAPE", XU_CH, 4, 0, {.ch = CH_DSHAPE}},
    {"BIAS", XU_PCT, 0, 0, {{0}}},
    {"LOW CUT", XU_HZ, 0, 1, {.r = {20.0f, 800.0f}}},
    {"RATIO", XU_CH, 8, 0, {.ch = CH_RATIO}},
    {"MAKE-UP", XU_DB, 0, 0, {.r = {0.0f, 12.0f}}},
    {"SC HPF", XU_HZ, 0, 1, {.r = {20.0f, 300.0f}}},
    {"DELAY", XU_MS, 0, 0, {.r = {0.2f, 2.7f}}},
    {"SPREAD", XU_DEG, 0, 0, {.r = {0.0f, 180.0f}}},
    {"SYNC", XU_CH, BRK_FLSYNCS, 0, {.ch = BRK_FLSYNC_NAME}},
    {"WAVE", XU_CH, 3, 0, {.ch = CH_WAVE}},
    {"MODE", XU_CH, 2, 0, {.ch = CH_RMODE}},
    {"SHAPE", XU_CH, 4, 0, {.ch = CH_TSHAPE}},
    {"SMOOTH", XU_PCT, 0, 0, {{0}}},
    {"WIDTH", XU_PCT, 0, 0, {{0}}},
    {"LOW CUT", XU_HZ, 0, 1, {.r = {20.0f, 600.0f}}},
    {"MOD", XU_PCT, 0, 0, {{0}}},
    {"DIFFUSE", XU_PCT, 0, 0, {{0}}},
    {"WIDTH", XU_PCT, 0, 0, {{0}}},
    {"LOW CUT", XU_HZ, 0, 1, {.r = {20.0f, 1000.0f}}},
    {"DUCK", XU_PCT, 0, 0, {{0}}},
    {"LOW F", XU_HZ, 0, 0, {.r = {40.0f, 400.0f}}},
    {"MID Q", XU_Q, 0, 0, {.r = {0.3f, 4.0f}}},
    {"HIGH F", XU_HZ, 0, 0, {.r = {2000.0f, 16000.0f}}},
    {"LEVEL", XU_DB, 0, 0, {.r = {-12.0f, 12.0f}}},
    {"FLUTTER", XU_PCT, 0, 0, {{0}}},
    {"WOW RATE", XU_HZF, 0, 0, {.r = {0.1f, 3.0f}}},
    {"HISS", XU_PCT, 0, 0, {{0}}},
    {"BIAS", XU_PCT, 0, 0, {{0}}},
    {"OUTPUT", XU_DB, 0, 0, {.r = {-12.0f, 0.0f}}},
    {"ATTACK", XU_MSL, 0, 0, {.r = {0.1f, 30.0f}}},
    {"RELEASE", XU_MSL, 0, 0, {.r = {5.0f, 1000.0f}}},
    {"TRIGGER", XU_CH, BG_TRIGS, 0, {.ch = CH_BGTRIG}},
    {"GATES", XU_CH, BG_SCOPES, 0, {.ch = CH_BGSCOPE}},
};
static const uint8_t XK_AT[BRK_NFXT + 1] = {0, 0, 3, 5, 8, 11, 14, 16, 18, 22, 25, 29, 32, 32, 34, 38};
static const xk_t *xk(uint32_t ty, int i)   /* effect ty's MORE knob i, 0 for none */
{
    uint32_t a = XK_AT[ty % BRK_NFXT] + (uint32_t)(i & 3);
    return a < XK_AT[ty % BRK_NFXT + 1u] ? &XK[a] : 0;
}
/* MOD's knobs: RATE, DEPTH, TARGET (K4 stays the slot's MIX; PRESETS turns the SHAPE: PRD A-49c) */
static const char *const MODK[3] = {"RATE", "DEPTH", "TARGET"};
static uint32_t x_idx(int i)             /* knob i's extra on MORE (x[0..3]) or MOD (RATE, DEPTH, TARGET) */
{
    i &= 3;
    return FXPG != XP_MOD ? (uint32_t)i : i == 2 ? FXX_TARGET : FXX_RATE + (uint32_t)i;
}
/* K4 on MORE or MOD: the slot's MIX (as on MAIN), but for the two effects with a fourth MORE setting (REVERB
 * DIFFUSE, EQ LEVEL) on MORE */
static int x_mixk(int i)
{
    return (i & 3) == 3 && (FXPG == XP_MOD || !xk(usl(fxk())->type, 3));
}
static uint32_t fx_npages(uint32_t t) { return t == FXT_EMPTY ? 1u : t == FXT_MBCOMP ? NMBP : NXP; }
static brk_fxx_t *fxx_of(uint32_t k)     /* slot k's extras, its effect's defaults if they were another's */
{
    brk_fxx_t *x = uxx(k);
    if (x->type != usl(k)->type)
        brk_fxx_defaults(x, usl(k)->type);
    return x;
}
static int x_detail(uint32_t slot)       /* the focused slot (not an MB COMP) on MORE or MOD */
{
    uint32_t t = usl(slot)->type;
    return slot == fxk() && t != FXT_MBCOMP && t != FXT_EMPTY && FXPG && FXPG < NXP;
}
static const char *fx_part_name(void)    /* the focused slot's part past its first, for the tabs ("" on the first) */
{
    uint32_t t = usl(fxk())->type;
    return !FXPG ? "" : t == FXT_MBCOMP ? MBP_NAME[FXPG % NMBP] : XP_NAME[FXPG % NXP];
}
static const char *x_name(int i)
{
    const xk_t *k = xk(usl(fxk())->type, i);
    return FXPG == XP_MOD ? (i & 3) < 3 ? MODK[i & 3] : "" : k ? k->name : "";
}
static void x_value(int i, char *t)
{
    uint32_t ty = usl(fxk())->type % BRK_NFXT;
    const brk_fxx_t *x = fxx_of(fxk());
    const xk_t *k = xk(ty, i);
    float v = x->x[x_idx(i)], f, lo, hi;
    t[0] = 0;
    if (FXPG == XP_MOD) {
        i &= 3;
        if (i == 0)
            text_cat(t, BRK_MOD_DIV_NAME[brk_idx(v, BRK_MOD_DIVS)]);
        else if (i == 2)
            text_cat(t, base_param_name(fxk(), (int)brk_idx(v, 4u)));
        else if (v > 0.49f && v < 0.51f)
            text_cat(t, "OFF");
        else {
            if (v > 0.5f)
                text_cat(t, "+");
            pct_text((v - 0.5f) * 2.0f, t + (v > 0.5f));
        }
        return;
    }
    if (!k)
        return;
    if ((k->off == 1u && v < 0.005f) || (k->off == 2u && v > 0.99f)) {
        text_cat(t, "OFF");
        return;
    }
    lo = k->u.r[0];
    hi = k->u.r[1];
    f = lo + (hi - lo) * v;              /* (linear; the log ones below) */
    switch (k->unit) {
    case XU_HZ: hz_text(lo * brk_exp2f(v * brk_log2f(hi / lo)), t); break;
    case XU_HZF: hundredths_text(lo * brk_exp2f(v * brk_log2f(hi / lo)), t); text_cat(t, "HZ"); break;
    case XU_Q: text_cat(t, "Q "); hundredths_text(lo * brk_exp2f(v * brk_log2f(hi / lo)), t + 2); break;
    case XU_DB: db_text(f, t); break;
    case XU_CH: text_cat(t, k->u.ch[brk_idx(v, k->n)]); break;
    case XU_MS: ms_text(f, t); break;
    case XU_MSL: ms_text(lo * brk_exp2f(v * brk_log2f(hi / lo)), t); break;
    case XU_DEG: int_text((int32_t)(f + 0.5f), t); text_cat(t, " DEG"); break;
    default: pct_text(v, t); break;
    }
}
static void x_knob_turn(int i, int32_t d)
{
    uint32_t ty = usl(fxk())->type % BRK_NFXT, j = x_idx(i);
    brk_fxx_t *x = fxx_of(fxk());
    const xk_t *k = xk(ty, i);
    static const uint8_t MODN[4] = {BRK_MOD_DIVS, 0, 4, 0};
    uint32_t n = FXPG == XP_MOD ? MODN[i & 3] : k && k->unit == XU_CH ? k->n : 0u;
    char t[16];
    if (FXPG == XP_MORE && !k)
        return;
    x->x[j] = knob_f(x->x[j], d, n ? 1.0f / (float)(n - 1u) : 0.02f, 0.0f, 1.0f);
    x_value(i, t);
    say(x_name(i), t);
    changed();
}
/* ------------------------------------------- the FX page as one list (A-49c) --- */
/* The FX page is an accordion of the chain's four slots: a slot on is open (its parts: MAIN MORE MOD, an MB COMP's
 * six), a slot bypassed or empty is folded to one line. SELECT walks one list: CHAIN (K1-K4: each slot's MIX),
 * then each slot and, when it is open, its parts; the list stops at its ends. FX again: the next slot */
static uint32_t fx_open(uint32_t k)      /* chain slot k on (and an effect in it): open */
{
    const brk_fxslot_t *sl = chs(k);
    return sl->on && sl->type != FXT_EMPTY;
}
static uint32_t chain_k(uint32_t i)      /* CHAIN's knob i: slot i; SEL held, K1 and K2 are slots 5 and 6 (A-49i) */
{
    return ui.btn & 1u << B_SEL && i < BRK_FX_SLOTS - BRK_FX_SAVED ? BRK_FX_SAVED + i : i & 3u;
}
static uint32_t fx_nstops(uint32_t k) { return fx_open(k) ? fx_npages((*chs(k)).type) : 1u; }
static void fx_walk(int32_t d)           /* SELECT on the FX page: d stops along the list */
{
    int32_t n = d < 0 ? -d : d;
    while (n--) {
        if (ui.fx_chain) {
            if (d < 0)
                break;
            ui.fx_chain = 0u;
            ui.fx_focus = 0u;
            ui.fx_page = 0u;
        } else if (d > 0) {
            if (ui.fx_page + 1u < fx_nstops(ui.fx_focus))
                ui.fx_page++;
            else if ((ui.fx_focus % BRK_FX_SLOTS) < BRK_FX_SLOTS - 1u) {
                ui.fx_focus = (uint8_t)((ui.fx_focus % BRK_FX_SLOTS) + 1u);
                ui.fx_page = 0u;
            } else
                break;
        } else if (ui.fx_page)
            ui.fx_page--;
        else if (ui.fx_focus % BRK_FX_SLOTS) {
            ui.fx_focus = (uint8_t)((ui.fx_focus % BRK_FX_SLOTS) - 1u);
            ui.fx_page = (uint8_t)(fx_nstops(ui.fx_focus) - 1u);
        } else
            ui.fx_chain = 1u;
    }
    page_say();
}
static void fx_next_slot(void)           /* FX again on the FX page: the next slot (from CHAIN the first), its head */
{
    ui.fx_focus = (uint8_t)(ui.fx_chain ? 0u : (ui.fx_focus + 1u) % BRK_FX_SLOTS);
    ui.fx_chain = 0u;
    ui.fx_page = 0u;
    page_say();
}
static const char *fx_param_name(uint32_t slot, int i)
{
    if (mb_detail(slot))
        return mb_knob_name(i);
    if (x_detail(slot) && !x_mixk(i))
        return x_name(i);
    return base_param_name(slot, i);
}
static uint32_t bg_trig(uint32_t slot)   /* a BAND GATE's trigger (BG_*) */
{
    return brk_idx(fxx_of(slot)->x[2], BG_TRIGS);
}
static const char *base_param_name(uint32_t slot, int i)   /* its MAIN part's */
{
    const brk_fxslot_t *sl = usl(slot);
    if (sl->type == FXT_BGATE && i == 0 && bg_trig(slot) >= BG_STEP)   /* (STEP: its pattern; SLICE: the role) */
        return bg_trig(slot) == BG_STEP ? "PATTERN" : "ROLE";
    if (i == 3)
        return sl->type == FXT_EMPTY ? "" : sl->type == FXT_DELAY ? "SEND" : sl->type == FXT_EQ ? "FREQ" : "MIX";
    return FXP_NAME[sl->type < BRK_NFXT ? sl->type : 0][i & 3];
}
static void fx_value(uint32_t slot, int i, char *t)
{
    const brk_fxslot_t *sl = usl(slot);
    float v = i == 3 ? sl->mix : sl->p[i & 3];
    t[0] = 0;
    if (mb_detail(slot)) {
        mb_value(i, t);
        return;
    }
    if (x_detail(slot) && !x_mixk(i)) {
        x_value(i, t);
        return;
    }
    if (sl->type == FXT_EMPTY || !fx_param_name(slot, i)[0])
        return;
    if (i == 3) {
        if (sl->type == FXT_EQ)          /* the EQ's K4: the mid's frequency */
            hz_text(200.0f * brk_exp2f(v * 4.64f), t);
        else
            pct_text(v, t);
        return;
    }
    switch (sl->type * 4 + i) {
    case FXT_EQ * 4 + 0:
    case FXT_EQ * 4 + 1:
    case FXT_EQ * 4 + 2: {               /* -12 .. +12 dB, flat in the middle */
        float db = (v - 0.5f) * 24.0f;
        if (db > -0.25f && db < 0.25f)
            text_cat(t, "0 DB");
        else
            signed_tenths(db, "DB", t);
        return;
    }
    case FXT_TAPE * 4 + 0: int_text((int32_t)(v * 24.0f + 0.5f), t); text_cat(t, " DB"); return;
    case FXT_CLIP * 4 + 0: text_cat(t, "+"); int_text((int32_t)(v * 24.0f + 0.5f), t + 1); text_cat(t, " DB"); return;
    case FXT_CLIP * 4 + 1: text_cat(t, v < 0.34f ? "SOFT " : v < 0.67f ? "MID " : "HARD ");
        {
            char d[8];
            pct_text(v, d);
            text_cat(t, d);
        }
        return;
    case FXT_CLIP * 4 + 2:
        if (v < 0.005f)
            text_cat(t, "0 DB");
        else
            signed_tenths(-v * 12.0f, "DB", t);
        return;
    case FXT_MBCOMP * 4 + 0:
    case FXT_MBCOMP * 4 + 1:
    case FXT_MBCOMP * 4 + 2: {           /* its amount as the band's ratio */
        int32_t r10 = (int32_t)((1.0f + 7.0f * v) * 10.0f + 0.5f);
        if (r10 <= 10)
            text_cat(t, "OFF");
        else {
            tenths_text(r10, t);
            text_cat(t, ":1");
        }
        return;
    }
    case FXT_BGATE * 4 + 0:
        if (bg_trig(slot) == BG_STEP)
            text_cat(t, BRK_BG_PAT_NAME[brk_idx(v, BRK_BG_PATS)]);
        else if (bg_trig(slot) == BG_SLICE)
            text_cat(t, BRK_BG_ROLE_NAME[brk_idx(v, BRK_BG_ROLES)]);
        else
            db_text((float)(int32_t)(brk_bg_thr_db(v) - 0.5f), t);
        return;
    case FXT_BGATE * 4 + 1: hz_text(brk_bg_key_hz(v), t); return;
    case FXT_BGATE * 4 + 2: db_text((float)(int32_t)(brk_bg_range_db(v) - 0.5f), t); return;
    case FXT_FILTER * 4 + 0: hz_text(30.0f * brk_exp2f(v * 9.06f), t); return;
    case FXT_FILTER * 4 + 2: text_cat(t, v < 0.33f ? "LP" : v < 0.67f ? "BP" : "HP"); return;
    case FXT_CRUNCH * 4 + 0: int_text((int32_t)(16.0f - 14.0f * v + 0.5f), t); text_cat(t, " BIT"); return;
    case FXT_CRUNCH * 4 + 1: hz_text(44100.0f * brk_exp2f(-v * 5.46f), t); return;
    case FXT_DRIVE * 4 + 0: times_text(1.0f + 29.0f * v * v, t); return;
    case FXT_PUNCH * 4 + 1: tenths_text((int32_t)((0.1f + 29.9f * v * v) * 10.0f + 0.5f), t); text_cat(t, "MS"); return;
    case FXT_PUNCH * 4 + 2: int_text((int32_t)(20.0f + 480.0f * v + 0.5f), t); text_cat(t, "MS"); return;
    case FXT_FLANGER * 4 + 0: hundredths_text(0.02f * brk_exp2f(v * 9.0f), t); text_cat(t, "HZ"); return;
    case FXT_FLANGER * 4 + 2: {
        int32_t x = (int32_t)((2.0f * v - 1.0f) * 90.0f + (v < 0.5f ? -0.5f : 0.5f));
        t[0] = x > 0 ? '+' : x < 0 ? '-' : 0;
        t[1] = 0;
        int_text(x < 0 ? -x : x, t + (x != 0));
        text_cat(t, "%");
        return;
    }
    case FXT_RING * 4 + 0: hz_text(20.0f * brk_exp2f(v * 6.64f), t); return;
    case FXT_REVERB * 4 + 1: text_cat(t, v < 0.34f ? "BRIGHT " : v < 0.67f ? "WARM " : "DARK ");
        {
            char d[8];
            pct_text(v, d);
            text_cat(t, d);
        }
        return;
    case FXT_REVERB * 4 + 2: int_text((int32_t)(v * 60.0f + 0.5f), t); text_cat(t, "MS"); return;
    case FXT_DELAY * 4 + 0: {
        uint32_t d = (uint32_t)(v * (float)(BRK_DLY_DIVS - 1u) + 0.5f);
        text_cat(t, BRK_DLY_DIV_NAME[d < BRK_DLY_DIVS ? d : 0u]);
        return;
    }
    case FXT_DELAY * 4 + 1: pct_text(v * 0.95f, t); return;
    case FXT_TREMOLO * 4 + 0: {
        uint32_t d = (uint32_t)(v * (float)(BRK_TREM_DIVS - 1u) + 0.5f);
        text_cat(t, BRK_TREM_DIV_NAME[d < BRK_TREM_DIVS ? d : 0u]);
        return;
    }
    default:
        pct_text(v, t);
        return;
    }
}
static void fx_knob_turn(uint32_t slot, int i, int32_t d)
{
    brk_fxslot_t *sl = usl(slot);
    char t[16];
    float step = 0.02f;
    if (i >= 0 && i <= 3 && mb_detail(slot)) {
        if (slot < BRK_FX_SLOTS) undo_mark_fx(UNDO_FX_EDIT, slot);
        mb_knob_turn(i, d);
        return;
    }
    if (i >= 0 && i <= 3 && x_detail(slot) && !x_mixk(i)) {
        if (slot < BRK_FX_SLOTS) undo_mark_fx(UNDO_FX_EDIT, slot);
        x_knob_turn(i, d);
        return;
    }
    if (sl->type == FXT_EMPTY || i < 0 || i > 3 || !fx_param_name(slot, i)[0])
        return;
    if (slot < BRK_FX_SLOTS) undo_mark_fx(UNDO_FX_EDIT, slot);
    if (i == 3)
        sl->mix = knob_f(sl->mix, d, 0.02f, 0.0f, 1.0f);
    else {
        if (sl->type == FXT_FILTER && i == 2)
            step = 0.5f;                 /* LP, BP, HP */
        else if (sl->type == FXT_TREMOLO && i == 0)
            step = 1.0f / (float)(BRK_TREM_DIVS - 1u);
        else if (sl->type == FXT_DELAY && i == 0)
            step = 1.0f / (float)(BRK_DLY_DIVS - 1u);
        else if (sl->type == FXT_BGATE && i != 1)   /* 1 dB; or the next pattern, the next role */
            step = i == 0 && bg_trig(slot) == BG_STEP ? 1.0f / (float)(BRK_BG_PATS - 1u)
                   : i == 0 && bg_trig(slot) == BG_SLICE ? 1.0f / (float)(BRK_BG_ROLES - 1u) : 1.0f / 60.0f;
        sl->p[i] = knob_f(sl->p[i], d, step, 0.0f, 1.0f);
    }
    fx_value(slot, i, t);
    say(fx_param_name(slot, i), t);
    changed();
}
/* CC 24..39 (102..109: 16 + ...) in: chain slot i / 4's setting i % 4 (SET 1..3, MIX) to v / 127; applied and shown at
 * the next frame */
static uint8_t fx_cc_at;                 /* 1 + the last one come in (0: none since the frame) */
static void midi_fx_cc(uint32_t i, uint32_t v)
{
    brk_fxslot_t *sl = chs(i / 4u);
    float f = (float)v * (1.0f / 127.0f);
    if (sl->type == FXT_EMPTY)
        return;
    undo_mark_fx(UNDO_FX_EDIT, i / 4u);
    if (i % 4u == 3u)
        sl->mix = f;
    else
        sl->p[i % 4u] = f;
    fx_cc_at = (uint8_t)(i + 1u);
}
static void fx_cc_frame(void)            /* (input, every pass: the CCs come in since the last one) */
{
    char t[16];
    uint32_t i = fx_cc_at - 1u;
    if (!fx_cc_at)
        return;
    fx_cc_at = 0u;
    pct_text(i % 4u == 3u ? chs(i / 4u)->mix : chs(i / 4u)->p[i % 4u], t);
    say(base_param_name(i / 4u, (int)(i % 4u)), t);
    changed();
}
/* PRESETS on the FX page: the focused slot's effect, through the library (EMPTY first), with its own starting
 * settings, on at once */
static void fx_type_turn(int32_t d)
{
    uint32_t k = fxk(), pad = k >= BRK_FX_SLOTS;
    brk_fxslot_t *sl = usl(k);
    int32_t t = clamp((int32_t)sl->type + (d > 0 ? 1 : -1), 0, BRK_NFXT - 1);
    char n[16];
    if (x_detail(k) && FXPG == XP_MOD) { /* MOD: PRESETS turns its SHAPE */
        brk_fxx_t *x = fxx_of(k);
        uint32_t s = brk_idx(x->x[FXX_SHAPE], BRK_MOD_SHAPES);
        s = (uint32_t)clamp((int32_t)s + (d > 0 ? 1 : -1), 0, BRK_MOD_SHAPES - 1);
        if (!pad) undo_mark_fx(UNDO_FX_EDIT, k);
        x->x[FXX_SHAPE] = (float)s * (1.0f / (float)(BRK_MOD_SHAPES - 1u));
        say("SHAPE", BRK_MOD_SHAPE_NAME[s]);
        changed();
        return;
    }
    if (ui.page == PG_FX && ui.fx_chain) {   /* CHAIN: SELECT into a slot first */
        say("FX", "CHAIN");
        return;
    }
    if (pad && t == FXT_MBCOMP)          /* (MB COMP is the chain's alone) */
        t = clamp(t + (d > 0 ? 1 : -1), 0, BRK_NFXT - 1);
    if ((uint32_t)t == sl->type)
        return;
    if (!pad) undo_mark_fx(UNDO_FX_EDIT, k);
    brk_fx_slot_defaults(sl, (int)t);
    sl->on = (uint8_t)(t != FXT_EMPTY);
    if (t == FXT_MBCOMP)                 /* an MB COMP put in: its detail from the start, at its AMOUNT */
        brk_mbc_defaults(chm(k));
    brk_fxx_defaults(uxx(k), (int)t);    /* its extras: the new effect's */
    FXPG = 0u;
    n[0] = 0;
    text_cat(n, pad ? "PAD " : "SLOT ");
    int_text((int32_t)(pad ? k - BRK_FX_SLOTS : k) + 1, n + (pad ? 4 : 5));
    say(n, BRK_FXT_NAME[t]);
    changed();
}
/* FX held + SELECT on the FX page: the focused slot moves along the chain (sel 0: the next or previous slot) */
static void fx_algo(int32_t d, uint32_t sel)
{
    uint32_t a = ui.fx_focus % BRK_FX_SLOTS, b = (a + (d > 0 ? 1u : BRK_FX_SLOTS - 1u)) % BRK_FX_SLOTS;
    char n[8];
    if (sel && ui.fx_chain)
        return;                          /* (CHAIN: no slot to move) */
    if (sel) {
        brk_fxslot_t tmp = (*chs(a));
        brk_mbc_t tm = (*chm(a));
        if ((d > 0 && a == BRK_FX_SLOTS - 1u) || (d < 0 && a == 0u))
            return;                      /* (the ends stay the ends) */
        ab_invalidate();               /* moving slots changes the A/B target; do not restore into the wrong slot */
        (*chs(a)) = (*chs(b));
        (*chs(b)) = tmp;
        (*chm(a)) = (*chm(b));         /* (an MB COMP's detail goes with it, and the extras) */
        (*chm(b)) = tm;
        {
            brk_fxx_t tx = (*chx(a));
            (*chx(a)) = (*chx(b));
            (*chx(b)) = tx;
        }
        changed();
    } else
        FXPG = 0u;                 /* another slot: from its first part */
    ui.fx_focus = (uint8_t)b;
    int_text((int32_t)b + 1, n);
    if (sel)
        say("MOVED TO", n);
    else
        page_say();
}
static int delay_slot(void)              /* the chain's DELAY in use (the first one on), -1 none */
{
    uint32_t k;
    for (k = 0; k < BRK_FX_SLOTS; k++)
        if ((*chs(k)).type == FXT_DELAY && (*chs(k)).on)
            return (int)k;
    return -1;
}
static const char *const PAD_TO_NAME[PAD_TO_N] = {"MIX", "LAYER", "BREAK"};   /* an effect pad's TARGET */
static const char *const SLOT_NUM[BRK_FX_SLOTS] = {"1", "2", "3", "4", "5", "6"};   /* (the FX page's chain, the tabs: main.c) */
static void mix_text(uint32_t k, char *t)   /* chain slot k's K4 on its line: its MIX (DELAY: its SEND; EQ: the mid's
                                             * frequency, an EQ has no dry) */
{
    const brk_fxslot_t *sl = chs(k);
    t[0] = 0;
    if (sl->type == FXT_EQ)
        hz_text(200.0f * brk_exp2f(sl->mix * 4.64f), t);
    else if (sl->type != FXT_EMPTY)
        pct_text(sl->mix, t);
}
