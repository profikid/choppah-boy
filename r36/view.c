/* SPDX-License-Identifier: MPL-2.0 */
/* CHOPPAH R36: the screen (part of main.c's unity build): what the instrument holds, drawn sharp at the panel's own
 * resolution:
 *
 *   the transport    play / stop, the break, the pattern, the tempo, the two bars' beats
 *   the pages        HOME FX ARP SEQ EDIT TAP MIXER GLOBAL, always there (SELECT held: each shows its button)
 *   the parts        the page's parts (PERFORM SPLIT GENERATOR LOOP, CHAIN and the slots, ...) and where you are
 *   the page         its own picture (HOME: the waveform, the 16 slices, the 11 pads)
 *   K1-K4            each knob's name and value (foot_knob: instrument/controls.c),
 *                    greyed when off, and the stick that turns it
 *   the cheat sheet  what every button does in the layer held now
 *
 * Laid out for 720x720; other sizes scale (sizes in "u", 1/720 of the shorter side). */

/* the layout: SQUARE (and 4:3, portrait) the 720x720 one stretched; WIDE (3:2 and wider) the page on the left at the
 * full height, the cheat sheet a column on the right; TINY (under 300 px) the page at a glance (the waveform
 * and the slices, the four knobs large), the cheat sheet over it while a layer is held. L_W x L_H: the page's room (at 0, 0); L_DH the design's
 * height (720, or 516 without the cheat sheet under the page) */
enum { LM_SQUARE, LM_WIDE, LM_TINY };
static int L_W = 720, L_H = 720, L_DH = 720, L_MODE;
#define UX(v) ((int)((v) * (float)L_W / 720.f))
#define UY(v) ((int)((v) * (float)L_H / (float)L_DH))
static float vw_u(void) { return fminf(L_W / 720.f, L_H / (float)L_DH); }
static void lay_full(void) { L_W = g_w, L_H = g_h, L_DH = 720; }
static void lay_page(void)
{
    lay_full();
    L_MODE = g_w < 300 || g_h < 300 ? LM_TINY : g_w * 2 >= g_h * 3 - 2 ? LM_WIDE : LM_SQUARE;
    if (L_MODE == LM_WIDE) {
        int side = g_w * (g_h < 400 ? 33 : 27) / 100;   /* (small screens: the words need the room) */
        if (side > g_h * 2 / 3)
            side = g_h * 2 / 3;
        L_W = g_w - side;
        L_DH = 516;
    }
}
static int FS(int px) { return fsize((int)(px * vw_u() + 0.5f)); }

/* ------------------------------------------------------------------------------------------------ the glyphs --- */
/* a pad button, drawn small: the face buttons round, the D-pad an arrow, the sticks a ring, the rest a pill */
enum { G_A, G_B, G_X, G_Y, G_L1, G_R1, G_L2, G_R2, G_L3, G_R3, G_SELECT, G_START, G_UP, G_DOWN, G_LEFT, G_RIGHT, G_LS, G_RS };
static int r_glyph(int x, int y, int g, int h, int on)
{
    static const char *const N[] = {"A", "B", "X", "Y", "L1", "R1", "L2", "R2", "L3", "R3", "SELECT", "START"};
    col_t bg = on ? COL_HI : mixc(COL_BLOCK, COL_WHITE, 0.18f), fg = on ? COL_BG : COL_WHITE;
    int si = fsize(h * 66 / 100);
    if (g <= G_Y) {
        fill_disc(x + h / 2, y + h / 2, h / 2, bg);
        text(1, si, x + h / 2 + 1, y + (h - font_of(1, si)->h) / 2, N[g], fg, 1);
        return h;
    }
    if (g >= G_UP && g <= G_RIGHT) {
        float cx = x + h / 2.f, cy = y + h / 2.f, r = h * 0.27f;
        fill_round(x, y, h, h, h / 5, bg);
        if (g == G_UP)
            fill_tri(cx, cy - r, cx - r, cy + r * .75f, cx + r, cy + r * .75f, fg);
        else if (g == G_DOWN)
            fill_tri(cx, cy + r, cx - r, cy - r * .75f, cx + r, cy - r * .75f, fg);
        else if (g == G_LEFT)
            fill_tri(cx - r, cy, cx + r * .75f, cy - r, cx + r * .75f, cy + r, fg);
        else
            fill_tri(cx + r, cy, cx - r * .75f, cy - r, cx - r * .75f, cy + r, fg);
        return h;
    }
    if (g == G_LS || g == G_RS) {
        int si = g == G_LS ? 0 : 2, travel = h / 2 - h / 5;
        int dx = (int)(stick_ui[si] * travel), dy = (int)(stick_ui[si + 1] * travel);
        r_ring(x + h / 2, y + h / 2, h / 2, h / 7 > 1 ? h / 7 : 1, bg);
        fill_disc(x + h / 2 + dx, y + h / 2 - dy, h / 5,
                  fabsf(stick_ui[si]) + fabsf(stick_ui[si + 1]) > 0.02f ? COL_HI : COL_WHITE);
        return h;
    }
    {
        int ts = fsize(h * 56 / 100), w = txt_w(1, ts, N[g]) + h / 2 + 2;
        fill_round(x, y, w, h, h / 2, bg);
        text(1, ts, x + w / 2, y + (h - font_of(1, ts)->h) / 2, N[g], fg, 1);
        return w;
    }
}
static int glyph_of_p(int p)             /* P_* to G_* (the same order) */
{
    return p;
}

/* ------------------------------------------------------------------------------------------- what CHOPPAH has --- */
static brk_status_t vw_st;
static const brk_break_t *vw_b;
enum { VP_HOME, VP_FX, VP_ARP, VP_SEQ, VP_EDIT, VP_TAP, VP_MIXER, VP_GLOBAL, NVP };
static const char *const VP_NAME[NVP] = {"HOME", "FX", "ARP", "SEQ", "EDIT", "TAP", "MIXER", "GLOBAL"};
static const uint8_t VP_BTN[NVP] = {B_HOME, B_FX, B_ARP, B_SEQ, B_EDIT, B_ENV, B_LFO, B_GLO};
static int vw_page(void)
{
    switch (ui.page) {
    case PG_FX: return VP_FX;
    case PG_ARP: return VP_ARP;
    case PG_SEQ: return VP_SEQ;
    case PG_EDIT: return VP_EDIT;
    case PG_TAP: return VP_TAP;
    case PG_MIX: return VP_MIXER;
    case PG_GLOBAL: return VP_GLOBAL;
    }
    return VP_HOME;
}
/* the button in the SELECT layer that opens button b (the pages row shows it) */
static int vw_btn_glyph(int b)
{
    int p;
    for (p = 0; p < NP; p++)
        if (map[LY_SELECT][p].k == AK_BTN && map[LY_SELECT][p].a == b && !map[LY_SELECT][p].sel)
            return glyph_of_p(p);
    return -1;
}

/* ------------------------------------------------------------------------------------------------- the header --- */
static void vw_header(void)
{
    int h = UY(56), si, x, i, beat;
    char t[32];
    const char *name = vw_b ? break_name(set.brk) : "";
    fill(0, 0, L_W, h, COL_BG);
    if (playing_now())
        fill_tri(UX(16), UY(14), UX(16), UY(42), UX(40), UY(28), COL_HI);
    else
        fill(UX(17), UY(16), UX(22), UY(22), COL_GRAY);
    si = FS(36);
    x = UX(54);
    x += text(1, si, x, (h - font_of(1, si)->h) / 2, name, COL_WHITE, 0) + UX(14);
    snprintf(t, sizeof t, "P%u", (unsigned)set.pattern + 1u);
    text(0, FS(22), x, (h - font_of(0, FS(22))->h) / 2 + UY(3), t, COL_GRAY, 0);
    if (ui.rec || rc.on) {      /* recording: a red dot next to the pattern */
        fill_disc(x + txt_w(0, FS(22), t) + UX(16), h / 2 + UY(2), UY(7), COL_WARN);
    }
    snprintf(t, sizeof t, "%u.%u", set.tempo_x10 / 10u, set.tempo_x10 % 10u);
    text(1, FS(30), UX(430), (h - font_of(1, FS(30))->h) / 2, t, COL_WHITE, 2);
    text(0, FS(16), UX(436), (h - font_of(0, FS(16))->h) / 2 + UY(3), "BPM", COL_GRAY, 0);
    beat = vw_st.step >= 0 ? (vw_st.step / 4) % 8 : -1;   /* the two bars' beats: where the loop is */
    for (i = 0; i < 8; i++) {
        int bx = UX(486 + i * 27 + (i > 3 ? 8 : 0));
        fill(bx, UY(20), UX(22), UY(18), i == beat && playing_now() ? COL_HI : i < beat && playing_now() ? COL_DIM : COL_BLOCK);
    }
    if (SDL_GetTicks() < g_vol_t) {      /* the volume, as it moves */
        int v = (int)(master * 100u / 4096u);
        fill(UX(470), UY(6), UX(244), UY(44), COL_BG);
        text(1, FS(18), UX(480), UY(16), "VOL", COL_HI, 0);
        fill(UX(530), UY(26), UX(130), UY(5), COL_DIM);
        fill(UX(530), UY(26), UX(130) * v / 100, UY(5), COL_HI);
        snprintf(t, sizeof t, "%d%%", v);
        text(1, FS(18), UX(708), UY(16), t, COL_WHITE, 2);
    }
}

/* the eight pages, always shown; SELECT held: each with the button that opens it */
static void vw_pages(int held_select)
{
    int i, y = UY(60), h = UY(36), on = vw_page();
    float w = L_W / 8.f;
    for (i = 0; i < NVP; i++) {
        int x0 = (int)(i * w), x1 = (int)((i + 1) * w), g = vw_btn_glyph(VP_BTN[i]), sel = i == on && ui_mode == 0;
        fill(x0 + UX(2), y, x1 - x0 - UX(4), h, sel ? COL_HI : COL_BLOCK);
        if (held_select && g >= 0) {
            int gh = UY(22), gw = r_glyph(x0 + UX(6), y + (h - gh) / 2, g, gh, sel);
            text_fit(1, FS(17), x0 + UX(10) + gw, y + (h - font_of(1, FS(17))->h) / 2, x1 - x0 - gw - UX(14),
                     VP_NAME[i], sel ? COL_BG : COL_WHITE, 0);
        } else
            text_fit(1, FS(19), (x0 + x1) / 2, y + (h - font_of(1, FS(19))->h) / 2, x1 - x0 - UX(6), VP_NAME[i],
                     sel ? COL_BG : COL_GRAY, 1);
    }
}

/* the page's parts as tabs, the one open lit; and where you are, at the right */
static int vw_tab(int x, const char *s, int on)
{
    int si = FS(19), w = txt_w(1, si, s) + UX(22), y = UY(104), h = UY(26);
    if (x + w > L_W - UX(8))
        return x;
    fill(x, y, w, h, on ? mixc(COL_BG, COL_HI, 0.3f) : COL_BG);
    frame(x, y, w, h, 1, on ? COL_HI : COL_LINE);
    text(1, si, x + w / 2, y + (h - font_of(1, si)->h) / 2, s, on ? COL_HI : COL_GRAY, 1);
    return x + w + UX(6);
}
static void vw_parts(void)
{
    char crumb[48] = "", t[24];
    int x = UX(12), i;
    switch (ui.page) {
    case PG_HOME:
    case PG_SPLIT:
    case PG_GEN:
    case PG_LOOP:
        x = vw_tab(x, "PERFORM", ui.page == PG_HOME);
        x = vw_tab(x, ui.page == PG_SPLIT && sp_part ? "SPLIT B" : "SPLIT", ui.page == PG_SPLIT);
        x = vw_tab(x, "GENERATOR", ui.page == PG_GEN);
        x = vw_tab(x, "LOOP", ui.page == PG_LOOP);
        snprintf(crumb, sizeof crumb, "BREAK %u", (unsigned)set.brk + 1u);
        break;
    case PG_FX:
        x = vw_tab(x, "CHAIN", ui.fx_chain);
        if (!ui.fx_chain) {
            uint32_t ty = (*chs(ui.fx_focus % BRK_FX_SLOTS)).type, np = fx_open(ui.fx_focus % BRK_FX_SLOTS) ? fx_npages(ty) : 1u;
            for (i = 0; i < (int)np; i++)
                x = vw_tab(x, ty == FXT_MBCOMP ? MBP_TAB[i % NMBP] : XP_NAME[i % NXP], (uint32_t)i == FXPG);
            snprintf(crumb, sizeof crumb, "SLOT %u / %u", (unsigned)(ui.fx_focus % BRK_FX_SLOTS) + 1u, (unsigned)BRK_FX_SLOTS);
        } else
            snprintf(crumb, sizeof crumb, "THE MIXES OF ALL SIX");
        break;
    case PG_MIX:
        x = vw_tab(x, "LEVELS", ui.mpage == 0u);
        x = vw_tab(x, "ROUTE", ui.mpage == 1u);
        x = vw_tab(x, "GROOVE", ui.mpage == 2u);
        if (ui.mpage == 1u)
            snprintf(crumb, sizeof crumb, "%s:  L2 + STICKS EDIT THE ROW", RT_NAME[ui.rt_row % RT_ROWS]);
        break;
    case PG_GLOBAL:
        for (i = 0; i < (int)GPARTS; i++)
            x = vw_tab(x, GPART[G_ORDER[i]], ui.gpage == G_ORDER[i]);
        break;
    case PG_SEQ:
        for (i = 0; i < SL_SHOTS; i++)
            x = vw_tab(x, SEQL[i], i == ui.seq_lane);
        break;
    case PG_EDIT:
        for (i = 0; i < ED_NLVL; i++)
            x = vw_tab(x, ED_LVL[i], i == ed.lvl);
        break;
    case PG_TAP:
        x = vw_tab(x, "TAP TEMPO", 1);
        snprintf(crumb, sizeof crumb, "%s", ext_active() ? "EXTERNAL CLOCK" : "");
        break;
    case PG_ARP:
        snprintf(t, sizeof t, "PAD %u", (unsigned)pfx_sel + 1u);
        x = vw_tab(x, t, 1);
        snprintf(crumb, sizeof crumb, "%s %s", BRK_FXT_NAME[usl(fxk())->type % BRK_NFXT], FXPG ? fx_part_name() : "MAIN");
        break;
    }
    (void)x;
    if (crumb[0])
        text(0, FS(18), L_W - UX(12), UY(104) + (UY(26) - font_of(0, FS(18))->h) / 2, crumb, COL_GRAY, 2);
}

/* ----------------------------------------------------------------------------------------------- the page: HOME --- */
static int16_t vw_pk[2048];              /* the break's peaks, one a column of the waveform (built when it changes) */
static int vw_pk_w;
static const int16_t *vw_pk_pcm;
static uint32_t vw_pk_len;
static void vw_peaks(int w)
{
    int x;
    if (!vw_b || !vw_b->pcm || !vw_b->len)
        return;
    if (w > 2048)
        w = 2048;
    if (vw_pk_pcm == vw_b->pcm && vw_pk_len == vw_b->len && vw_pk_w == w)
        return;
    vw_pk_pcm = vw_b->pcm, vw_pk_len = vw_b->len, vw_pk_w = w;
    for (x = 0; x < w; x++) {
        uint32_t a = (uint32_t)((uint64_t)vw_b->len * (uint32_t)x / (uint32_t)w), z = (uint32_t)((uint64_t)vw_b->len * (uint32_t)(x + 1) / (uint32_t)w), i;
        int m = 0;
        for (i = a; i < z; i++) {
            int v = abs(vw_b->pcm[i]);
            if (v > m)
                m = v;
        }
        vw_pk[x] = (int16_t)(m > 32767 ? 32767 : m);
    }
}
static int vw_bank(void)                 /* which slices the buttons play now: 0 1-8, 1 9-16, -1 the pads */
{
    int l = layer_now();
    return l == LY_HI ? 1 : l == LY_PADS || l == LY_PADS2 ? -1 : 0;
}
static void vw_home(void)
{
    int x0 = UX(8), w = L_W - UX(16), y0 = UY(140), y1 = UY(268), cy = (y0 + y1) / 2, x, s, n;
    int sounding = vw_st.slice, bank = vw_bank();
    if (!vw_b || !vw_b->len)
        return;
    n = (int)(vw_b->nslices < 16u ? vw_b->nslices : 16u);
    vw_peaks(w);
    /* a held key's loop: its window, behind */
    if (vw_st.key >= 0 && vw_st.key_w > 0.f) {
        int a = x0 + (int)(vw_st.key_lo * w / vw_b->len), b = (int)(vw_st.key_w * w / vw_b->len);
        fill(a, y0, b > 2 ? b : 2, y1 - y0, mixc(COL_BG, COL_HI, 0.18f));
    }
    for (x = 0; x < w; x++) {            /* the waveform: what sounds amber, the rest grey */
        uint32_t at = (uint32_t)((uint64_t)vw_b->len * (uint32_t)x / (uint32_t)w);
        int k, on = 0, h = vw_pk[x] * (y1 - y0) / 2 / 32768;
        for (k = 0; k < (int)vw_b->nslices && k < 32; k++)
            if (at >= vw_b->slice[k] && at < vw_b->slice[k + 1])
                break;
        on = k == sounding && playing_now();
        if (h < 1)
            h = 1;
        fill(x0 + x, cy - h, 1, 2 * h, on ? COL_HI : COL_GRAY);
    }
    for (s = 0; s <= n; s++) {           /* the slices' starts */
        uint32_t at = s < (int)vw_b->nslices ? vw_b->slice[s] : vw_b->len;
        fill(x0 + (int)((uint64_t)at * (uint32_t)w / vw_b->len), y0, 1, y1 - y0, COL_LINE);
    }
    if (playing_now() && vw_st.pos >= 0.f) {   /* the playhead */
        int px = x0 + (int)(vw_st.pos * w / vw_b->len);
        fill(px - UX(1), y0 - UY(4), UX(2) > 1 ? UX(2) : 2, y1 - y0 + UY(8), COL_WHITE);
    }
    /* the 16 slices: number, the Slice Map's roles (K S H P), sounding lit, the bank the buttons play underlined */
    {
        float bw = (float)w / 16.f;
        int by = UY(274), bh = UY(44);
        for (s = 0; s < 16; s++) {
            int bx = x0 + (int)(s * bw), bwi = (int)bw - UX(2), r, nr = 0, have = s < n;
            int on = have && s == sounding && playing_now();
            int held = have && vw_st.key == s;
            char t[8];
            fill(bx + 1, by, bwi, bh, on ? COL_HI : COL_BLOCK);
            if (held)
                frame(bx + 1, by, bwi, bh, UX(2) > 1 ? UX(2) : 2, COL_WHITE);
            if (have)
                for (r = 0; r < N_ROLES; r++)
                    if (roles_now[s] >> r & 1u) {
                        t[0] = "KSHP"[r], t[1] = 0;
                        text(1, FS(17), bx + UX(6) + nr++ * UX(11), by + UY(3), t,
                             on ? COL_BG : r == ROLE_KICK ? COL_WHITE : r == ROLE_SNARE ? COL_AMB : COL_GRAY, 0);
                    }
            snprintf(t, sizeof t, "%d", s + 1);
            text(1, FS(17), bx + bwi - UX(4), by + bh - font_of(1, FS(17))->h - UY(1), t,
                 on ? COL_BG : !have ? COL_LINE : (bank == (s >= 8)) ? COL_WHITE : COL_DIM, 2);
        }
        fill(x0 + (bank == 1 ? w / 2 : 0), by + bh + UY(3), w / 2, UY(3), bank >= 0 ? COL_HI : COL_LINE);
        text(1, FS(14), x0 + UX(4), by + bh + UY(8), "SLICES 1-8", bank == 0 ? COL_GRAY : COL_DIM, 0);
        text(1, FS(14), x0 + w / 2 + UX(4), by + bh + UY(8), "SLICES 9-16  (HOLD R1)", bank == 1 ? COL_GRAY : COL_DIM, 0);
    }
    /* the 11 pads: what plays lit */
    {
        float pw = (float)w / 11.f;
        int py = UY(344), ph = UY(40), i, l = layer_now();
        for (i = 0; i < 11; i++) {
            int px = x0 + (int)(i * pw), on = (int)(vw_st.pads >> i & 1u), shown = ui.shown == i;
            fill(px + 1, py, (int)pw - UX(2), ph, on ? COL_HI : COL_BLOCK);
            if (shown)
                frame(px + 1, py, (int)pw - UX(2), ph, UX(2) > 1 ? UX(2) : 2, COL_WHITE);
            text_fit(1, FS(19), px + (int)pw / 2, py + (ph - font_of(1, FS(19))->h) / 2, (int)pw - UX(6), PAD_NAME[i],
                     on ? COL_BG : (l == LY_PADS && i < 8) || (l == LY_PADS2 && i >= 8) ? COL_WHITE : COL_GRAY, 1);
        }
        fill(x0 + (l == LY_PADS2 ? (int)(8 * pw) : 0), py + ph + UY(3), l == LY_PADS2 ? (int)(3 * pw) : (int)(8 * pw), UY(3),
             l == LY_PADS || l == LY_PADS2 ? COL_HI : COL_LINE);
        text(1, FS(14), x0 + UX(4), py + ph + UY(8), "PADS 1-8  (HOLD L1)   9-11  (HOLD L1 + R1)",
             l == LY_PADS || l == LY_PADS2 ? COL_GRAY : COL_DIM, 0);
    }
}

/* ------------------------------------------------------------------------------------------------- the page: FX --- */
/* the chain: six slots in signal order, the focused one lit; under it the focused slot's every bank (MAIN, MORE, MOD;
 * an MB COMP's six parts) with all four values, the one the sticks turn now lit. The banks' values are CHOPPAH's
 * own (foot_knob with the part switched for a moment and put back) */
static void vw_cell(int x, int y, int w, int h, const char *name, const char *val, int lit, int dim)
{
    fill(x, y, w, h, lit ? mixc(COL_BG, COL_HI, 0.22f) : mixc(COL_BG, COL_BLOCK, 0.6f));
    text_fit(1, FS(14), x + UX(8), y + UY(4), w - UX(12), name, lit ? COL_HI : COL_DIM, 0);
    text_fit(1, FS(h > UY(40) ? 22 : 18), x + UX(8), y + h - font_of(1, FS(h > UY(40) ? 22 : 18))->h - UY(3), w - UX(12),
             val[0] ? val : "-", dim ? COL_DIM : lit ? COL_WHITE : COL_GRAY, 0);
}
static void vw_fx(void)
{
    int x0 = UX(8), w = L_W - UX(16), y = UY(140), bh = UY(78), k, i;
    float sw = (w - UX(10) * 5) / 6.f;
    uint32_t f = ui.fx_focus % BRK_FX_SLOTS;
    char t[24];
    for (k = 0; k < (int)BRK_FX_SLOTS; k++) {
        const brk_fxslot_t *sl = chs((uint32_t)k);
        int bx = x0 + (int)(k * (sw + UX(10))), empty = sl->type == FXT_EMPTY, on = (int)fx_open((uint32_t)k);
        int foc = !ui.fx_chain && (uint32_t)k == f;
        fill(bx, y, (int)sw, bh, foc ? mixc(COL_BG, COL_HI, 0.3f) : COL_BLOCK);
        if (foc || ui.fx_chain)
            frame(bx, y, (int)sw, bh, UX(2) > 1 ? UX(2) : 2, foc ? COL_HI : COL_AMB);
        snprintf(t, sizeof t, "%d", k + 1);
        text(1, FS(15), bx + UX(8), y + UY(5), t, COL_GRAY, 0);
        text(1, FS(13), bx + (int)sw - UX(8), y + UY(6), empty ? "" : on ? "ON" : "BYPASS", on ? COL_HI : COL_DIM, 2);
        text_fit(1, FS(20), bx + (int)sw / 2, y + UY(26), (int)sw - UX(8), empty ? "EMPTY" : BRK_FXT_NAME[sl->type % BRK_NFXT],
                 empty ? COL_DIM : on ? COL_WHITE : COL_GRAY, 1);
        if (!empty) {
            mix_text((uint32_t)k, t);
            fill(bx + UX(8), y + bh - UY(12), (int)sw - UX(16), UY(4), COL_LINE);
            if (sl->type != FXT_EQ)
                fill(bx + UX(8), y + bh - UY(12), (int)(((int)sw - UX(16)) * brk_clampf(sl->mix, 0.f, 1.f)), UY(4),
                     on ? COL_HI : COL_DIM);
            text(0, FS(13), bx + (int)sw / 2, y + bh - UY(30), t, on ? COL_GRAY : COL_DIM, 1);
        }
        if (k < (int)BRK_FX_SLOTS - 1)
            fill_tri(bx + sw + UX(2), y + bh / 2 - UY(5), bx + sw + UX(2), y + bh / 2 + UY(5), bx + sw + UX(8), y + bh / 2, COL_GRAY);
    }
    y += bh + UY(12);
    if (ui.fx_chain) {                   /* CHAIN: what the knobs do here */
        text(1, FS(22), x0 + UX(4), y + UY(8), "CHAIN", COL_HI, 0);
        text(0, FS(17), x0 + UX(4), y + UY(44), "K1-K4: THE MIXES OF SLOTS 1-4   SEL + K1 / K2: SLOTS 5 AND 6", COL_GRAY, 0);
        text(0, FS(17), x0 + UX(4), y + UY(72), "NEXT ITEM: INTO SLOT 1   PRESETS ON A SLOT: ITS EFFECT", COL_GRAY, 0);
        return;
    }
    if (ui.shown >= 0 || (*chs(f)).type == FXT_EMPTY) {   /* a key held (its own knobs), or nothing in the slot */
        text(1, FS(22), x0 + UX(4), y + UY(8), (*chs(f)).type == FXT_EMPTY ? "EMPTY SLOT" : BRK_FXT_NAME[(*chs(f)).type % BRK_NFXT], COL_HI, 0);
        if ((*chs(f)).type == FXT_EMPTY)
            text(0, FS(17), x0 + UX(4), y + UY(44), "HOLD START + LEFT / RIGHT (PRESETS) TO PUT AN EFFECT HERE", COL_GRAY, 0);
        return;
    }
    {   /* every bank, the one the knobs turn lit */
        uint32_t ty = (*chs(f)).type, np = fx_open(f) ? fx_npages(ty) : 1u, p, was = ui.fx_page;
        int avail = UY(404) - y, rh = (int)(avail / (int)np) - UY(4), lw = UX(86);
        if (rh > UY(58))
            rh = UY(58);
        for (p = 0; p < np; p++) {
            int ry = y + (int)p * (rh + UY(4)), lit = p == was;
            ui.fx_page = (uint8_t)p;
            fill(x0, ry, lw - UX(6), rh, lit ? COL_HI : COL_BLOCK);
            text_fit(1, FS(16), x0 + (lw - UX(6)) / 2, ry + (rh - font_of(1, FS(16))->h) / 2, lw - UX(10),
                     ty == FXT_MBCOMP ? MBP_TAB[p % NMBP] : XP_NAME[p % NXP], lit ? COL_BG : COL_GRAY, 1);
            for (i = 0; i < 4; i++) {
                char v[24] = "";
                const char *nm = foot_knob((uint32_t)i, v);
                int cx = x0 + lw + i * ((w - lw) / 4);
                vw_cell(cx, ry, (w - lw) / 4 - UX(6), rh, nm && nm[0] ? nm : "-", nm && nm[0] ? v : "", lit,
                        !usl(f)->on);
            }
        }
        ui.fx_page = (uint8_t)was;
        if (!usl(f)->on)
            text(1, FS(16), x0 + UX(4), UY(404) - font_of(1, FS(16))->h, "BYPASSED:  HOLD START + B TO SWITCH IT ON", COL_AMB, 0);
    }
}

/* ---------------------------------------------------------------------------------------------- the page: MIXER --- */
/* the whole signal at once: BREAK, LOOPS, SHOTS and MASTER as rows, each with its fader and route (IN AT the slot, WET
 * through the chain, SEND to the delay and reverb, the DJ filter); what the knobs turn lit: LEVELS the faders' column,
 * ROUTE its row, GROOVE the swing */
static void vw_mix(void)
{
    static const char *const HS[5] = {"LEVEL", "IN AT", "WET", "SEND", "DJ"};
    static const char *const HM[5] = {"FX", "", "PADS", "CLICK", "OUT"};
    int x0 = UX(8), w = L_W - UX(16), y = UY(140), rh = UY(44), nw = UX(110), cw = (w - nw) / 5, r, i;
    uint8_t was = ui.rt_row;
    char t[24];
    for (i = 0; i < 5; i++)
        text(1, FS(14), x0 + nw + i * cw + UX(8), y, HS[i], ui.mpage == 0u && i == 0 ? COL_HI : COL_DIM, 0);
    y += UY(20);
    for (r = 0; r < 4; r++) {
        uint32_t row = r < 3 ? RT_VIS[r] : RT_MASTER;
        int ry = y + r * (rh + UY(4)), lit = ui.mpage == 1u && was == row;
        fill(x0, ry, nw - UX(6), rh, lit ? COL_HI : COL_BLOCK);
        text(1, FS(18), x0 + UX(10), ry + (rh - font_of(1, FS(18))->h) / 2, RT_NAME[row], lit ? COL_BG : COL_WHITE, 0);
        ui.rt_row = (uint8_t)row;
        for (i = 0; i < 5; i++) {
            int cx = x0 + nw + i * cw, frac = -1, hot = lit || (ui.mpage == 0u && i == 0 && row != RT_MASTER);
            t[0] = 0;
            if (i == 1) {                /* IN AT: the slot the source goes into the chain at */
                if (row == RT_MASTER)
                    snprintf(t, sizeof t, "AFTER 6");
                else
                    snprintf(t, sizeof t, "SLOT %u", (unsigned)set.rt_at[row] + 1u);
            } else {
                rt_value(i == 0 ? 0 : i - 1, t);
                if (row != RT_MASTER)
                    frac = i == 0 ? *rt_level(row) : i == 2 ? set.rt_wet[row] : i == 3 ? set.rt_send[row] : -1;
                else
                    frac = i == 0 ? (int)(set.fx.wet * 100.f) : i == 2 ? set.pads_level : i == 3 ? set.click : -1;
            }
            if (row == RT_MASTER && i == 1)
                t[0] = 0;
            fill(cx, ry, cw - UX(6), rh, hot ? mixc(COL_BG, COL_HI, 0.2f) : mixc(COL_BG, COL_BLOCK, 0.6f));
            if (row == RT_MASTER && HM[i][0])
                text(1, FS(12), cx + UX(6), ry + UY(3), HM[i], COL_DIM, 0);
            text_fit(1, FS(19), cx + UX(8), ry + rh - font_of(1, FS(19))->h - UY(8), cw - UX(14), t, hot ? COL_WHITE : COL_GRAY, 0);
            if (frac >= 0) {
                fill(cx + UX(6), ry + rh - UY(6), cw - UX(18), UY(3), COL_LINE);
                fill(cx + UX(6), ry + rh - UY(6), (cw - UX(18)) * (frac > 100 ? 100 : frac) / 100, UY(3), hot ? COL_HI : COL_DIM);
            }
        }
    }
    ui.rt_row = was;
    {   /* GROOVE: the swing, 50 % straight .. 75 % */
        int gy = y + 4 * (rh + UY(4)) + UY(6), gw = w - nw, lit = ui.mpage == 2u, sw = (int)set.swing;
        fill(x0, gy, nw - UX(6), UY(30), lit ? COL_HI : COL_BLOCK);
        text(1, FS(16), x0 + UX(10), gy + (UY(30) - font_of(1, FS(16))->h) / 2, "GROOVE", lit ? COL_BG : COL_WHITE, 0);
        fill(x0 + nw, gy + UY(13), gw - UX(90), UY(4), COL_LINE);
        fill(x0 + nw, gy + UY(13), (gw - UX(90)) * (sw < 50 ? 0 : sw > 75 ? 25 : sw - 50) / 25, UY(4), lit ? COL_HI : COL_DIM);
        snprintf(t, sizeof t, "SWING %d%%", sw);
        text(1, FS(16), x0 + w, gy + (UY(30) - font_of(1, FS(16))->h) / 2, t, lit ? COL_WHITE : COL_GRAY, 2);
    }
}

/* ------------------------------------------------------------------------------------------------ the page: TAP --- */
/* the tempo, big; the two bars' beats; the taps of this run (any white key, or START + Y anywhere) */
static void vw_tap(void)
{
    static uint32_t tap_seen, flash_t;
    int y = UY(140), i, beat = vw_st.step >= 0 ? (vw_st.step / 4) % 8 : -1, n = (int)(ui.ntaps < TAPS ? ui.ntaps : TAPS);
    char t[40];
    if (ui.tap_last != tap_seen)
        tap_seen = ui.tap_last, flash_t = SDL_GetTicks();
    if (SDL_GetTicks() - flash_t < 120u)
        fill(UX(8), y, L_W - UX(16), UY(150), mixc(COL_BG, COL_HI, 0.25f));
    snprintf(t, sizeof t, "%u.%u", set.tempo_x10 / 10u, set.tempo_x10 % 10u);
    text(1, FS(76), L_W / 2, y + UY(14), t, ext_active() ? COL_GRAY : COL_WHITE, 1);
    text(1, FS(18), L_W / 2, y + UY(104), ext_active() ? "BPM  -  THE EXTERNAL CLOCK HAS THE TEMPO" : "BPM", COL_GRAY, 1);
    y += UY(160);
    for (i = 0; i < 8; i++) {
        int bx = UX(8) + i * ((L_W - UX(16)) / 8) + (i > 3 ? UX(6) : 0), bw = (L_W - UX(16)) / 8 - UX(8);
        fill(bx, y, bw, UY(44), i == beat && playing_now() ? COL_HI : COL_BLOCK);
        snprintf(t, sizeof t, "%d", i % 4 + 1);
        text(1, FS(18), bx + bw / 2, y + (UY(44) - font_of(1, FS(18))->h) / 2, t, i == beat && playing_now() ? COL_BG : COL_GRAY, 1);
    }
    y += UY(56);
    snprintf(t, sizeof t, n ? "TAPS IN THIS RUN: %d" : "TAP ANY SLICE BUTTON IN TIME", n);
    text(1, FS(17), UX(12), y, t, n ? COL_HI : COL_GRAY, 0);
    for (i = 0; i < n; i++)
        fill_disc(L_W - UX(20) - i * UX(22), y + UY(9), UY(7), COL_HI);
}

/* ---------------------------------------------------------------------------------------- the knobs' banks --- */
/* every bank of what the knobs edit, one row each (the part variable switched to read it, then put back: the main
 * thread holds the instrument here), the bank the knobs turn now lit */
static void vw_banks(int y, int ybot, uint8_t *part, uint32_t np, const char *const *names, int dim)
{
    int x0 = UX(8), w = L_W - UX(16), lw = UX(86), avail = ybot - y, rh, i;
    uint32_t p, was = *part;
    if (!np)
        return;
    rh = avail / (int)np - UY(4);
    if (rh > UY(58))
        rh = UY(58);
    for (p = 0; p < np; p++) {
        int ry = y + (int)p * (rh + UY(4)), lit = p == was;
        *part = (uint8_t)p;
        fill(x0, ry, lw - UX(6), rh, lit ? COL_HI : COL_BLOCK);
        text_fit(1, FS(16), x0 + (lw - UX(6)) / 2, ry + (rh - font_of(1, FS(16))->h) / 2, lw - UX(10), names[p],
                 lit ? COL_BG : COL_GRAY, 1);
        for (i = 0; i < 4; i++) {
            char v[24] = "";
            const char *nm = foot_knob((uint32_t)i, v);
            int cx = x0 + lw + i * ((w - lw) / 4);
            vw_cell(cx, ry, (w - lw) / 4 - UX(6), rh, nm && nm[0] ? nm : "-", nm && nm[0] ? v : "", lit, dim);
        }
    }
    *part = (uint8_t)was;
}

/* --------------------------------------------------------------------------------------------- the page: GLOBAL --- */
/* every part at once with its values, the part the knobs turn lit */
static void vw_global(void)
{
    int x0 = UX(8), w = L_W - UX(16), y = UY(140), lw = UX(120), rh = UY(48), i, k;
    uint8_t was = ui.gpage;
    for (k = 0; k < (int)GPARTS; k++) {
        uint32_t g = G_ORDER[k];
        int ry = y + k * (rh + UY(6)), lit = g == was;
        fill(x0, ry, lw - UX(6), rh, lit ? COL_HI : COL_BLOCK);
        text(1, FS(18), x0 + UX(8), ry + (rh - font_of(1, FS(18))->h) / 2, GPART[g], lit ? COL_BG : COL_WHITE, 0);
        ui.gpage = (uint8_t)g;
        for (i = 0; i < 4; i++) {
            char v[24] = "";
            const char *nm = foot_knob((uint32_t)i, v);
            int cx = x0 + lw + i * ((w - lw) / 4);
            vw_cell(cx, ry, (w - lw) / 4 - UX(6), rh, nm && nm[0] ? nm : "-", nm && nm[0] ? v : "", lit, 0);
        }
    }
    ui.gpage = was;
}

/* ------------------------------------------------------------------------------------------------ the page: SEQ --- */
/* the pattern at once: its hits over the two bars (the slice each 16th plays; dots: pads, layer, moves under it) and
 * the three drum lanes, the lane the keys edit lit, the 16th playing white, the step chosen framed */
static void vw_seq(void)
{
    const pat_t *q = pat_now();
    int x0 = UX(8), w = L_W - UX(16), y = UY(140), lw = UX(86), rh = UY(44), sw = (w - lw) / 16, r, i;
    int32_t now = rp.run ? rc_tick(&vw_st) - (int32_t)rp.t0 : -1;
    char t[24];
    for (r = 0; r < 5; r++) {
        int ry = y + r * (rh + UY(6)) + (r >= 2 ? UY(8) : 0), lit = (int)ui.seq_lane == r;
        fill(x0, ry, lw - UX(6), rh, lit ? COL_HI : COL_BLOCK);
        text_fit(1, FS(16), x0 + (lw - UX(6)) / 2, ry + (rh - font_of(1, FS(16))->h) / 2, lw - UX(10),
                 r < 2 ? (r ? "17-32" : "1-16") : LANE_NAME[r - 2], lit ? COL_BG : COL_WHITE, 1);
        for (i = 0; i < 16; i++) {
            int cx = x0 + lw + i * sw + (i / 4) * 0, cw = sw - UX(4), on, sel;
            col_t c;
            if (r < 2) {                 /* HITS */
                uint32_t k = (uint32_t)(r * 16 + i), m = 0u, j;
                int h = rc_hit_at(set.pattern, k);
                on = now >= 0 && (uint32_t)now / RC_TPS == k;
                sel = lit && k == ui.seq_step;
                c = on ? COL_WHITE : h >= 0 ? (lit ? mixc(COL_BG, COL_HI, 0.35f) : mixc(COL_BG, COL_AMB, 0.3f))
                    : (i & 3) ? COL_BLOCK : COL_LINE;
                fill(cx, ry, cw, rh, c);
                if (sel)
                    frame(cx, ry, cw, rh, UX(2) > 1 ? UX(2) : 2, COL_HI);
                if (h >= 0)
                    snprintf(t, sizeof t, "%u", (unsigned)(rc_ev[q->first + (uint32_t)h].a & 15u) + 1u);
                else
                    snprintf(t, sizeof t, "-");
                text(1, FS(16), cx + cw / 2, ry + UY(6), t, on ? COL_BG : h >= 0 ? COL_WHITE : COL_DIM, 1);
                for (j = 0; j < q->n; j += rc_len(&rc_ev[q->first + j])) {
                    const rc_ev_t *e = &rc_ev[q->first + j];
                    if (e->t / RC_TPS != k || e->op == RC_KEY_DN || e->op == RC_KEY_UP || e->op == RC_CONT ||
                        (!e->t && (q->flags & PF_TAKE)))
                        continue;
                    m |= e->op >= RC_SET8 ? 4u : e->op == RC_PAD_DN || e->op == RC_PFX ? 1u : 2u;
                }
                if (m & 1u)
                    fill(cx + UX(3), ry + rh - UY(8), UX(6), UY(4), on ? COL_BG : COL_WARN);
                if (m & 2u)
                    fill(cx + UX(11), ry + rh - UY(8), UX(6), UY(4), on ? COL_BG : COL_WHITE);
                if (m & 4u)
                    fill(cx + UX(19), ry + rh - UY(8), UX(6), UY(4), on ? COL_BG : COL_GRAY);
            } else {                     /* a drum lane: the role's slice on these 16ths */
                int hit = q->lane[r - 2] >> i & 1u;
                on = vw_st.playing && vw_st.bar16 == (int8_t)i;
                c = on ? COL_WHITE : hit ? (lit ? COL_HI : COL_AMB) : (i & 3) ? COL_BLOCK : COL_LINE;
                fill(cx, ry, cw, rh, c);
                if (on && hit)
                    fill(cx + UX(4), ry + UY(4), cw - UX(8), rh - UY(8), COL_AMB);
            }
        }
    }
    y += 5 * (rh + UY(6)) + UY(8);
    if (pat_next >= 0)
        snprintf(t, sizeof t, "NEXT: P%d", (int)pat_next + 1);
    else
        t[0] = 0;
    text(1, FS(15), x0, y, rc.on || ui.rec ? "RECORDING" : rp.on ? "PLAYS THE PATTERN" : "", rc.on ? COL_WARN : COL_HI, 0);
    text(1, FS(15), x0 + w, y, t, COL_AMB, 2);
    text(0, FS(13), x0 + w / 2, y, "DOTS:  PADS  LAYER  MOVES", COL_DIM, 1);
}

/* ------------------------------------------------------------------------------------------------ the page: ARP --- */
/* the 11 black keys, each with its effect, the one shown framed, the ones sounding lit; under them every bank of the
 * shown one's knobs */
static void vw_arp(void)
{
    int x0 = UX(8), w = L_W - UX(16), y = UY(140), kw = (w - UX(4) * 10) / 11, kh = UY(54), i;
    uint32_t lit = pfx_on(), ty = pfx_at(pfx_sel)->type, np = fx_npages(ty), p;
    const char *nm[8];
    char t[8];
    for (i = 0; i < (int)NPFX; i++) {
        int bx = x0 + i * (kw + UX(4)), on = lit >> i & 1u, sh = (uint32_t)i == pfx_sel;
        fill(bx, y, kw, kh, on ? COL_HI : COL_BLOCK);
        if (sh)
            frame(bx, y, kw, kh, UX(2) > 1 ? UX(2) : 2, COL_WHITE);
        snprintf(t, sizeof t, "%d", i + 1);
        text(1, FS(12), bx + UX(5), y + UY(3), t, on ? COL_BG : COL_DIM, 0);
        text_fit(1, FS(17), bx + kw / 2, y + kh - font_of(1, FS(17))->h - UY(5), kw - UX(4), pfx_short((uint32_t)i),
                 on ? COL_BG : sh ? COL_WHITE : COL_GRAY, 1);
    }
    y += kh + UY(14);
    for (p = 0; p < np && p < 8u; p++)
        nm[p] = XP_NAME[p % NXP];
    vw_banks(y, UY(404), &pfx_part, np < 8u ? np : 8u, nm, 0);
}

/* ----------------------------------------------------------------------------------------------- the page: EDIT --- */
/* the level's 16 items at once (SESSION: the patterns, PATTERN: its bars, BAR: its 16ths), the one framed lit, how many
 * events in each; EVENT: the bar's lanes, each thing played where it falls; REC: how a take is recorded */
static void vw_ed_rec(void)
{
    static const char *const WHAT[4] = {"WHAT IS RECORDED: THE BUTTONS, MIDI, OR BOTH", "NEW TAKE, ADDED TO WHAT PLAYS, OR OVER IT",
                                        "THE LANES THAT RECORD (FOCUS: THE ONE SHOWN HERE)", "CLICKS BEFORE IT STARTS"};
    int x0 = UX(8), w = L_W - UX(16), y = UY(140), rh = UY(44), i;
    for (i = 0; i < 4; i++) {
        char v[24] = "";
        ed_rec_value(i, v);
        fill(x0, y, w, rh, i & 1 ? mixc(COL_BG, COL_BLOCK, 0.5f) : COL_BLOCK);
        text(1, FS(17), x0 + UX(12), y + (rh - font_of(1, FS(17))->h) / 2, ED_REC_K[i], COL_HI, 0);
        text(1, FS(20), x0 + UX(130), y + (rh - font_of(1, FS(20))->h) / 2, v, COL_WHITE, 0);
        text_fit(0, FS(15), x0 + UX(240), y + (rh - font_of(0, FS(15))->h) / 2, w - UX(250), WHAT[i], COL_GRAY, 0);
        y += rh + UY(6);
    }
    text(1, FS(18), x0, y + UY(6), rc.on ? "RECORDING" : ui.rec ? "ARMED: PLAY STARTS IT" : "PRESS REC, THEN PLAY",
         rc.on ? COL_WARN : COL_HI, 0);
    text(0, FS(15), x0 + w, y + UY(8), "SELECT WALKS ON TO THE PATTERNS", COL_GRAY, 2);
}
static void vw_ed_event(void)
{
    int x0 = UX(8), w = L_W - UX(16), y = UY(140), lw = UX(86), gw = w - lw, rh = UY(38), l, i;
    int32_t b0 = (int32_t)ed.bar * (int32_t)ED_BAR_T;
    uint32_t k;
    char t[24];
    for (l = EF_HITS; l < EF_N; l++) {
        int ry = y + (l - EF_HITS) * (rh + UY(5)), foc = ed.focus == EF_ALL || ed.focus == l;
        fill(x0, ry, lw - UX(6), rh, ed.focus == l ? COL_HI : COL_BLOCK);
        text(1, FS(16), x0 + (lw - UX(6)) / 2, ry + (rh - font_of(1, FS(16))->h) / 2, ED_LANE[l],
             ed.focus == l ? COL_BG : foc ? COL_WHITE : COL_DIM, 1);
        for (i = 0; i < 16; i++)
            fill(x0 + lw + i * gw / 16, ry, gw / 16 - UX(2), rh, i == ed.step ? COL_LINE : mixc(COL_BG, COL_BLOCK, i & 4 ? 0.5f : 0.9f));
    }
    for (k = 0; k < pats.p[ed.pat].n; k += rc_len(ed_at(ed.pat, k))) {
        const rc_ev_t *e = ed_at(ed.pat, k);
        int sel = (int)k == ed.ev, up, ln = (int)ed_lane(e), ry, ex, ew = UX(6);
        if ((int32_t)e->t < b0 || (int32_t)e->t >= b0 + (int32_t)ED_BAR_T || !ed_shown(ed.pat, e))
            continue;
        ry = y + (ln - EF_HITS) * (rh + UY(5));
        ex = x0 + lw + (int)(((int32_t)e->t - b0) * gw / (int32_t)ED_BAR_T);
        if ((up = ed_up(ed.pat, k)) >= 0)          /* held: as long as it is */
            ew = (int)(((int32_t)ed_at(ed.pat, (uint32_t)up)->t - (int32_t)e->t) * gw / (int32_t)ED_BAR_T);
        ew = ew < UX(6) ? UX(6) : ex + ew > x0 + w ? x0 + w - ex : ew;
        fill(ex, ry + UY(4), ew, rh - UY(8), sel ? COL_HI : mixc(COL_BG, COL_AMB, 0.55f));
        if (ln == EF_HITS && e->op == RC_KEY_DN && ew > UX(16)) {
            snprintf(t, sizeof t, "%u", (e->a & 15u) + 1u);
            text(1, FS(14), ex + UX(4), ry + (rh - font_of(1, FS(14))->h) / 2, t, sel ? COL_BG : COL_WHITE, 0);
        }
    }
    frame(x0 + lw + ed.step * gw / 16 - UX(2), y - UY(2), gw / 16 + UX(2), 4 * (rh + UY(5)) - UY(1), UX(2) > 1 ? UX(2) : 2, COL_WHITE);
    y += 4 * (rh + UY(5)) + UY(8);
    if (ed_ev_ok())
        ed_name(t, ed_at(ed.pat, (uint32_t)ed.ev));
    else
        snprintf(t, sizeof t, "NOTHING HERE");
    text(1, FS(27), x0, y, t, ed_ev_ok() ? COL_HI : COL_GRAY, 0);
    snprintf(t, sizeof t, "P%u  BAR %u  16TH %u", ed.pat + 1u, ed.bar + 1u, ed.step + 1u);
    text(1, FS(18), x0 + w, y + UY(4), t, COL_WHITE, 2);
    snprintf(t, sizeof t, "%u / %u", pats.nev, RC_SLOTS);
    text(0, FS(15), x0 + w, y + UY(38), t, COL_GRAY, 2);
    text(0, FS(15), x0, y + UY(38), ed_ev_ok() ? "SELECT: THE NEXT ONE   SEL + K4: DELETE, COPY" : "K1: A HIT HERE", COL_GRAY, 0);
}
static col_t hw_event_col(const rc_ev_t *e)
{
    if (e->op == RC_PAD_DN || e->op == RC_PFX)
        return COL_AMB;
    if (e->op == RC_KEY_DN)
        return (e->a & 15u) % 3u == 0u ? COL_HI : (e->a & 15u) % 3u == 1u ? COL_AMB : COL_GRAY;
    return COL_DIM;
}
static float hw_pat_base(uint32_t p)
{
    /* The beta reserves one RC_BARS_MAX slot per pattern. Using recorded length
     * here compresses the session and makes the camera disagree with playback. */
    return (float)(p % NPAT) * (float)RC_BARS_MAX;
}
static float hw_focus_bar(void)
{
    uint32_t current = playing_now() ? set.pattern % NPAT : ed.pat % NPAT;
    float pos = hw_pat_base(current), local = 0.f;
    if (playing_now()) {
        int32_t tick = rc_tick(&vw_st);
        /* rc_tick/rp.t0 are the recorder's transport clock. Unlike bar/bar16, this
         * remains monotonic when the engine loops or the recorder advances patterns. */
        if (rp.run && tick >= (int32_t)rp.t0)
            local = ((float)(tick - (int32_t)rp.t0) / (float)RC_TPS) / 16.f;
        else if (vw_st.steps)
            local = ((float)(vw_st.steps - 1u) + vw_st.phase) / 16.f;
        pos += local;
    } else {
        pos += ed.bar + (float)ed.step / 16.f;
    }
    return pos;
}
/* Highway transport state.  The camera follows the recorder's session clock,
 * not the amount of content currently visible.  That distinction is what makes
 * the beta road move continuously while a pattern loops. */
static struct {
    uint32_t tick;
    float t, off, n;
    uint8_t ready;
} hw_rt;
static float hw_view_kf(float window)
{
    return brk_clampf((7.f - brk_log2f_c(window)) * (1.f / 4.4f), 0.f, 1.f);
}
static void hw_runtime(void)
{
    uint32_t now = SDL_GetTicks();
    float aim = hw_focus_bar(), target = 128.f / (float)(1u << ed.highway_zoom);
    float dt = hw_rt.tick ? (now - hw_rt.tick) / 1000.f : 0.f;
    float d;
    if (dt > .1f)
        dt = .1f;
    hw_rt.tick = now;
    if (!hw_rt.ready || !playing_now()) {
        hw_rt.t = aim;
        hw_rt.off = 0.f;
        hw_rt.ready = 1u;
    } else {
        d = aim - hw_rt.t;
        /* A pattern boundary is a real session jump.  Inside a pattern the
         * reference uses a short critically damped correction. */
        if (fabsf(d) > 4.f)
            hw_rt.t = aim;
        else
            hw_rt.t += d * brk_clampf(dt * 18.f, 0.f, 1.f);
    }
    hw_rt.n += (target - hw_rt.n) * brk_clampf(dt * 12.f, 0.f, 1.f);
    if (hw_rt.n < 1.f)
        hw_rt.n = target;
}
static float hw_window_start(uint32_t total, uint32_t window)
{
    float extent = total > 128u ? (float)total : 128.f;
    float view_k = hw_view_kf((float)window);
    float n = hw_rt.n > 0.f ? hw_rt.n : (float)window;
    float start = hw_rt.t + hw_rt.off - n * .09f;
    float min_start = -n * .09f * view_k;
    float max_start = extent - n * (1.f - .91f * view_k);
    if (start < min_start)
        start = min_start;
    if (start > max_start)
        start = max_start;
    return start;
}
static float hw_view_scale(float u, float depth)
{
    if (u < -.08f)
        u = -.08f;
    return 1.f / (1.f + u * depth);
}
static float hw_view_y(float u, float top, float bottom, float depth)
{
    float s = hw_view_scale(u, depth);
    return bottom - (bottom - top) * u * (1.f + depth) * s;
}
static float hw_event_x(int lane, float cx, float lane_width, float u, float depth)
{
    /* FM-1 numbers the road edges -8..+8.  The old -7.5 offset made the
     * full-screen road visibly drift right and put the compact panel off-centre. */
    return cx + ((float)lane - 8.f) * lane_width * hw_view_scale(u, depth);
}
static void hw_waveform(int slice, int x, int y, int w, int h)
{
    int i;
    uint32_t a, z;
    if (!vw_b || !vw_b->pcm || slice < 0 || (uint32_t)slice >= vw_b->nslices || w < 3 || h < 3)
        return;
    a = vw_b->slice[slice], z = vw_b->slice[slice + 1];
    for (i = 1; i < w - 1; i++) {
        uint32_t lo = a + (uint32_t)(((uint64_t)(z - a) * (uint32_t)i) / (uint32_t)w);
        uint32_t hi = a + (uint32_t)(((uint64_t)(z - a) * (uint32_t)(i + 1)) / (uint32_t)w);
        uint32_t j;
        int peak = 0;
        for (j = lo; j < hi && j < z; j += (hi - lo) > 2u ? (hi - lo) / 2u : 1u)
            if (abs(vw_b->pcm[j]) > peak)
                peak = abs(vw_b->pcm[j]);
        peak = peak * h / 65536;
        if (peak < 1)
            peak = 1;
        fill(x + i, y + h / 2 - peak, 1, peak * 2, COL_WHITE);
    }
}
static void hw_reaction(int cx, int top, int bottom, int lane_width)
{
    int kick = playing_now() && vw_st.slice >= 0 && (roles_now[vw_st.slice] >> ROLE_KICK & 1u);
    int snare = playing_now() && vw_st.slice >= 0 && (roles_now[vw_st.slice] >> ROLE_SNARE & 1u);
    if (kick) {
        fill(cx - lane_width * 2, bottom - UY(8), lane_width * 4, UY(4), COL_WHITE);
        fill(cx - lane_width, bottom - UY(14), lane_width * 2, UY(3), COL_HI);
    }
    if (snare) {
        fill(UX(8), top + UY(10), UX(5), bottom - top - UY(20), COL_AMB);
        fill(L_W - UX(13), top + UY(10), UX(5), bottom - top - UY(20), COL_AMB);
    }
}
static void __attribute__((unused)) vw_highway_legacy(void)
{
    uint32_t total = NPAT * RC_BARS_MAX, p, k, window, shown = 0u;
    float start;
    int horizon = L_H * 24 / 100, bottom = L_H * 94 / 100, cx = L_W / 2, topw = L_W * 18 / 100, botw = L_W * 94 / 100;
    char t[64];
    window = 128u >> ed.highway_zoom;
    if (window < 1u)
        window = 1u;
    start = hw_window_start(total, window);

    fill(0, 0, L_W, L_H, COL_BG);
    text(1, FS(30), UX(18), UY(16), "HIGHWAY", COL_HI, 0);
    snprintf(t, sizeof t, "%u BARS", (unsigned)window);
    text(1, FS(18), L_W - UX(18), UY(24), t, COL_GRAY, 2);
    text(0, FS(14), UX(18), UY(48), "THE SESSION AS A ROAD", COL_DIM, 0);
    {
        int lane;
        for (lane = 0; lane <= 16; lane++) {
            float top_x = cx + ((float)lane - 8.f) * topw / 8.f;
            float bot_x = cx + ((float)lane - 8.f) * botw / 8.f;
            int x0 = (int)top_x, x1 = (int)bot_x;
            SDL_SetRenderDrawColor(g_ren, COL_LINE.r, COL_LINE.g, COL_LINE.b, 255);
            SDL_RenderDrawLine(g_ren, x0, horizon, x1, bottom);
        }
        uint32_t first = (uint32_t)ceilf(start * 16.f), last = (uint32_t)ceilf((start + window) * 16.f);
        for (k = first; k <= last; k++) {
            float f = 1.f - ((float)k / 16.f - start) / (float)window, y;
            int left, right;
            if (f < 0.f)
                f = 0.f;
            if (f > 1.f)
                f = 1.f;
            y = horizon + f * (bottom - horizon);
            left = cx - (int)(topw / 2.f + (botw - topw) * f / 2.f);
            right = cx + (int)(topw / 2.f + (botw - topw) * f / 2.f);
            if (k % 16u == 0u) {
                fill(left, (int)y, right - left, UY(2) > 1 ? UY(2) : 2, COL_DIM);
            } else if (k % 4u == 0u) {
                fill(left, (int)y, right - left, 1, COL_LINE);
            }
        }
    }
    for (p = 0; p < NPAT; p++) {
        const pat_t *q = &pats.p[p];
        uint32_t po = (uint32_t)hw_pat_base(p);
        if (!q->n)
            continue;
        for (k = 0; k < q->n; k += rc_len(ed_at(p, k))) {
            const rc_ev_t *e = ed_at(p, k);
            float at, to, f, ft, y, y2, width, ytop, ybottom;
            int lane, x, x2, up;
            col_t c;
            if (e->op != RC_KEY_DN && e->op != RC_PAD_DN && e->op != RC_PFX && e->op < RC_SET8)
                continue;
            at = ((float)po + (float)e->t / (float)ED_BAR_T) - (float)start;
            up = ed_up(p, k);
            to = up >= 0 ? ((float)po + (float)ed_at(p, (uint32_t)up)->t / (float)ED_BAR_T) - (float)start
                         : at + 1.f / 16.f;
            if (to < 0.f || at > (float)window)
                continue;
            f = 1.f - at / (float)window;
            ft = 1.f - to / (float)window;
            if (f < 0.f)
                f = 0.f;
            if (f > 1.f)
                f = 1.f;
            if (ft < 0.f)
                ft = 0.f;
            if (ft > 1.f)
                ft = 1.f;
            y = horizon + f * (bottom - horizon);
            y2 = horizon + ft * (bottom - horizon);
            lane = e->op == RC_PAD_DN || e->op == RC_PFX ? 16 : e->a & 15u;
            width = ((float)topw + (float)(botw - topw) * f) * .88f / 16.f;
            x = cx + (int)(((float)lane - 7.5f) * (topw / 2.f + (botw - topw) * f / 2.f) / 8.f);
            x2 = cx + (int)(((float)lane - 7.5f) * (topw / 2.f + (botw - topw) * ft / 2.f) / 8.f);
            c = hw_event_col(e);
            ytop = y < y2 ? y : y2;
            ybottom = y > y2 ? y : y2;
            fill(x - (int)(width / 2.f), (int)ytop, (int)width, (int)(ybottom - ytop + UY(5)), c);
            if (e->op == RC_KEY_DN) {
                snprintf(t, sizeof t, "%u", (unsigned)(e->a & 15u) + 1u);
                text(1, FS(13), x, (int)y + UY(3), t, COL_BG, 1);
            }
            if (e->op == RC_PAD_DN || e->op == RC_PFX)
                text_fit(1, FS(12), x2, (int)y + UY(3), (int)width, e->op == RC_PFX ? "FX" : "PAD", COL_BG, 1);
            shown++;
        }
    }
    if (playing_now()) {
        float f = 1.f - (hw_focus_bar() - start) / (float)window;
        if (f >= 0.f && f <= 1.f)
            fill(cx - UX(2), horizon + (int)(f * (bottom - horizon)), UX(4), UY(9), COL_WHITE);
    }
    if (!shown)
        text(1, FS(22), cx, (horizon + bottom) / 2, "PLAY OR RECORD TO FILL THE ROAD", COL_GRAY, 1);
    text(0, FS(14), UX(18), L_H - UY(18), "SELECT: ZOOM   SEL + SELECT: WALK   EDIT: SESSION", COL_GRAY, 0);
}
static void vw_edit(void)
{
    int x0 = UX(8), w = L_W - UX(16), y = UY(140), cw = (w - UX(6) * 7) / 8, ch = UY(56), i;
    uint32_t f;
    char t[24];
    if (ed.lvl == ED_EVENT) {
        vw_ed_event();
        return;
    }
    if (ed.lvl == ED_SESSION && ed.recit) {
        vw_ed_rec();
        return;
    }
    f = ed.lvl == ED_SESSION ? ed.pat : ed.lvl == ED_PATTERN ? ed.bar : ed.step;
    for (i = 0; i < 16; i++) {
        int cx = x0 + (i % 8) * (cw + UX(6)), cy = y + (i / 8) * (ch + UY(8)), have, sel = (uint32_t)i == f;
        uint32_t n = 0u;
        if (ed.lvl == ED_SESSION) {
            have = pats.p[i].bars != 0u;
            snprintf(t, sizeof t, "P%d", i + 1);
        } else if (ed.lvl == ED_PATTERN) {
            int32_t a = (int32_t)((uint32_t)i * ED_BAR_T);
            have = (uint32_t)i < pat_bars(ed.pat);
            n = have ? ed_count(ed.pat, a, a + (int32_t)ED_BAR_T, 0) : 0u;
            snprintf(t, sizeof t, "BAR %d", i + 1);
        } else {
            int32_t a = (int32_t)(((uint32_t)ed.bar * 16u + (uint32_t)i) * RC_TPS);
            n = ed_count(ed.pat, a, a + (int32_t)RC_TPS, 0);
            have = n != 0u;
            snprintf(t, sizeof t, "%d", i + 1);
        }
        fill(cx, cy, cw, ch, sel ? COL_HI : have ? COL_BLOCK : mixc(COL_BG, COL_BLOCK, 0.4f));
        text(1, FS(16), cx + UX(8), cy + UY(5), t, sel ? COL_BG : have ? COL_WHITE : COL_DIM, 0);
        if (ed.lvl == ED_SESSION && have)
            snprintf(t, sizeof t, "%u BARS", (unsigned)pats.p[i].bars);
        else if (n)
            snprintf(t, sizeof t, "%u EV", (unsigned)n);
        else
            t[0] = 0;
        text(0, FS(14), cx + UX(8), cy + ch - font_of(0, FS(14))->h - UY(5), t, sel ? COL_BG : COL_GRAY, 0);
    }
    y += 2 * (ch + UY(8)) + UY(8);
    snprintf(t, sizeof t, "P%u", (unsigned)ed.pat + 1u);
    text(1, FS(18), x0, y, ed.lvl == ED_SESSION ? "THE SESSION" : t, COL_HI, 0);
    if (ed.lvl == ED_BAR) {
        snprintf(t, sizeof t, "BAR %u", (unsigned)ed.bar + 1u);
        text(1, FS(18), x0 + UX(60), y, t, COL_HI, 0);
    }
    text(0, FS(15), x0 + w, y + UY(2), "SHOWING: ", COL_DIM, 2);
    text(1, FS(15), x0 + w, y + UY(24), ED_LANE[ed.focus % EF_N], COL_GRAY, 2);
    text(0, FS(15), x0, y + UY(30), rc.on || ui.rec ? "RECORDING: THE KEYS PLAY" : "THE KEYS JUMP, SELECT WALKS", COL_GRAY, 0);
}

/* --------------------------------------------------------------------------------------------------- K1-K4 --- */
static const char *vw_modifier_hint(int ly)
{
    return ly == LY_HI ? "HOLD R1: SLICES 9-16" : ly == LY_PADS ? "HOLD L1: PADS 1-8" :
           ly == LY_PADS2 ? "HOLD L1 + R1: PADS 9-11" : NULL;
}
static void vw_play_sticks(void)
{
    int y = UY(412), h = UY(92), stick_w = UX(142), r = UY(27), cy = y + UY(47), i;
    const int cx[2] = {stick_w / 4, stick_w * 3 / 4};
    const char *const title[2] = {"LEFT STICK", "RIGHT STICK"};
    const char *const axes[2] = {"K1 / K2", "K3 / K4"};
    const char *const ST[4] = {"L STICK X", "L STICK Y", "R STICK X", "R STICK Y"};
    fill(0, y, L_W, h, mixc(COL_BG, COL_BLOCK, 0.5f));
    for (i = 0; i < 2; i++) {
        int si = i * 2, dx = (int)(stick_ui[si] * (r * 3 / 5)), dy = (int)(stick_ui[si + 1] * (r * 3 / 5));
        text(1, FS(12), cx[i], y + UY(5), title[i], COL_DIM, 1);
        r_ring(cx[i], cy, r, UY(4) > 2 ? UY(4) : 2, COL_HI);
        fill_disc(cx[i] + dx, cy - dy, UY(11),
                  fabsf(stick_ui[si]) + fabsf(stick_ui[si + 1]) > 0.02f ? COL_HI : COL_WHITE);
        text(1, FS(12), cx[i], y + h - UY(6) - font_of(1, FS(12))->h, axes[i], COL_GRAY, 1);
    }
    for (i = 0; i < 4; i++) {
        int x0 = stick_w + i * (L_W - stick_w) / 4 + UX(2), cw = (L_W - stick_w) / 4 - UX(4), st;
        char t[24];
        const char *name = foot_knob((uint32_t)i, t);
        st = foot_knob_state((uint32_t)i, t, 0);
        fill(x0, y, cw, h, mixc(COL_BG, COL_BLOCK, 0.5f));
        text(1, FS(12), x0 + UX(8), y + UY(7), (const char *[]){"K1", "K2", "K3", "K4"}[i], COL_DIM, 0);
        text_fit(1, FS(12), x0 + UX(31), y + UY(7), cw - UX(38), name && name[0] ? name : "-",
                 st == FOOT_ACTIVE ? COL_HI : COL_DIM, 0);
        text_fit(1, FS(11), x0 + cw - UX(8), y + UY(7), cw - UX(38),
                 layer_now() == LY_SELECT && i < 2 && map_stick_master ? "L STICK: VOLUME" : ST[i], COL_HI, 2);
        text(1, FS(25), x0 + UX(8), y + UY(35), t[0] ? t : "-",
             st == FOOT_ACTIVE ? COL_WHITE : st == FOOT_BYPASS ? COL_GRAY : COL_DIM, 0);
    }
}
static void vw_knobs(void)
{
    static const char *const ST[4] = {"L STICK X", "L STICK Y", "R STICK X", "R STICK Y"};
    int y = UY(412), h = UY(92), i;
    float w = L_W / 4.f;
    char t[24], ctx[32] = "";
    if (layer_now() == LY_PLAY) {          /* PLAY's panel is the two sticks; buttons stay in the compact footer */
        vw_play_sticks();
        return;
    }
    if (ui.shown >= 100)                 /* a white key held: its loop, or (FX) its slice's effect */
        snprintf(ctx, sizeof ctx, "SLICE %d %s", ui.shown - 99, ui.key_layer ? "EFFECT" : "LOOP");
    else if (ui.shown >= 0)
        snprintf(ctx, sizeof ctx, "PAD %s", PAD_NAME[ui.shown % BRK_NPADS]);
    for (i = 0; i < 4; i++) {
        int x0 = (int)(i * w) + UX(3), cw = (int)w - UX(6), unavailable, st, vs = FS(32);
        const char *name;
        col_t nc, vc;
        t[0] = 0;
        name = foot_knob((uint32_t)i, t);
        unavailable = ui.shown < 0 && ((ui.page == PG_LOOP && !(set.brk < n_user && set.brk < BANK_SLOTS)) ||
                                       (ui.page == PG_TAP && i < 3 && ext_active()));
        int narrow = cw < UX(37) + txt_w(1, FS(17), "FILTER") + txt_w(1, FS(15), ST[i]) + UX(24);
        fill(x0, y, cw, h, mixc(COL_BG, COL_BLOCK, 0.5f));
        text(1, FS(15), x0 + UX(11), y + UY(10), (const char *[]){"K1", "K2", "K3", "K4"}[i], COL_DIM, 0);
        if (narrow)
            ;                            /* (no room for the stick: the cheat sheet says it) */
        else if (layer_now() == LY_SELECT && i < 2 && map_stick_master)
            text(1, FS(15), x0 + cw - UX(11), y + UY(10), "L STICK: VOLUME", COL_HI, 2);
        else
            text(1, FS(15), x0 + cw - UX(11), y + UY(10), ST[i], COL_DIM, 2);
        if (!name || !name[0]) {
            text(1, FS(17), x0 + UX(37), y + UY(10), "-", COL_LINE, 0);
            continue;
        }
        st = foot_knob_state((uint32_t)i, t, unavailable);
        nc = st == FOOT_ACTIVE ? COL_HI : st == FOOT_UNAVAILABLE ? COL_WARN : COL_DIM;
        vc = st == FOOT_ACTIVE ? COL_WHITE : st == FOOT_BYPASS ? COL_GRAY : st == FOOT_UNAVAILABLE ? COL_WARN : COL_DIM;
        text_fit(1, FS(17), x0 + UX(11) + txt_w(1, FS(15), "K1") + UX(8), y + UY(10),
                 cw - UX(30) - txt_w(1, FS(15), "K1") - (narrow ? 0 : txt_w(1, FS(15), ST[i])), name, nc, 0);
        if (st == FOOT_UNAVAILABLE)
            snprintf(t, sizeof t, "%s", ui.page == PG_TAP ? "EXT CLOCK" : "PACK ONLY");
        while (vs > 0 && txt_w(1, vs, t) > cw - UX(22))
            vs--;
        text(1, vs, x0 + UX(11), y + UY(36), t[0] ? t : "-", vc, 0);
        if (st == FOOT_BYPASS || st == FOOT_OFF)   /* (not by colour alone: a word too) */
            text(1, FS(13), x0 + cw - UX(11), y + h - font_of(1, FS(13))->h - UY(6), st == FOOT_BYPASS ? "BYPASSED" : "OFF",
                 COL_DIM, 2);
    }
    if (ctx[0]) {                        /* what the knobs tune now, when it isn't the page */
        int tw = txt_w(1, FS(15), ctx) + UX(16);
        fill((L_W - tw) / 2, y - UY(9), tw, UY(18), COL_HI);
        text(1, FS(15), L_W / 2, y - UY(9) + (UY(18) - font_of(1, FS(15))->h) / 2, ctx, COL_BG, 1);
    }
}

static void __attribute__((unused)) vw_highway_panel_legacy(void)
{
    uint32_t total = NPAT * RC_BARS_MAX, p, k, window, shown = 0u;
    float start;
    int x0 = UX(8), y0 = UY(516), w = L_W - UX(16), h = UY(144);
    int horizon = y0 + h * 24 / 100, bottom = y0 + h * 94 / 100, cx = x0 + w / 2;
    int topw = w * 18 / 100, botw = w * 94 / 100;
    char t[48];
    window = 128u >> ed.highway_zoom;
    if (window < 1u)
        window = 1u;
    start = hw_window_start(total, window);

    fill(x0, y0, w, h, COL_BG);
    text_fit(1, FS(16), x0 + UX(8), y0 + UY(5), w - UX(16),
             vw_modifier_hint(layer_now()) ? vw_modifier_hint(layer_now()) : "HIGHWAY", COL_HI, 0);
    snprintf(t, sizeof t, "%u BARS", (unsigned)window);
    text(1, FS(12), x0 + w - UX(8), y0 + UY(8), t, COL_GRAY, 2);
    {
        int lane;
        for (lane = 0; lane <= 16; lane++) {
            int xa = cx + (int)(((float)lane - 8.f) * topw / 8.f);
            int xb = cx + (int)(((float)lane - 8.f) * botw / 8.f);
            SDL_SetRenderDrawColor(g_ren, COL_LINE.r, COL_LINE.g, COL_LINE.b, 255);
            SDL_RenderDrawLine(g_ren, xa, horizon, xb, bottom);
        }
        uint32_t first = (uint32_t)ceilf(start * 16.f), last = (uint32_t)ceilf((start + window) * 16.f);
        for (k = first; k <= last; k++) {
            float f = 1.f - ((float)k / 16.f - start) / (float)window, yy;
            int left, right;
            if (f < 0.f)
                f = 0.f;
            if (f > 1.f)
                f = 1.f;
            yy = horizon + f * (bottom - horizon);
            left = cx - (int)(topw / 2.f + (botw - topw) * f / 2.f);
            right = cx + (int)(topw / 2.f + (botw - topw) * f / 2.f);
            if (k % 16u == 0u)
                fill(left, (int)yy, right - left, 1, COL_DIM);
            else if (k % 4u == 0u)
                fill(left, (int)yy, right - left, 1, COL_LINE);
        }
    }
    for (p = 0; p < NPAT; p++) {
        const pat_t *q = &pats.p[p];
        uint32_t po = (uint32_t)hw_pat_base(p);
        if (!q->n)
            continue;
        for (k = 0; k < q->n; k += rc_len(ed_at(p, k))) {
            const rc_ev_t *e = ed_at(p, k);
            float at, to, f, ft, yy, yy2, width, ytop, ybottom;
            int lane, xx, up;
            if (e->op != RC_KEY_DN && e->op != RC_PAD_DN && e->op != RC_PFX && e->op < RC_SET8)
                continue;
            at = ((float)po + (float)e->t / (float)ED_BAR_T) - (float)start;
            up = ed_up(p, k);
            to = up >= 0 ? ((float)po + (float)ed_at(p, (uint32_t)up)->t / (float)ED_BAR_T) - (float)start
                         : at + 1.f / 16.f;
            if (to < 0.f || at > (float)window)
                continue;
            f = 1.f - at / (float)window;
            ft = 1.f - to / (float)window;
            if (f < 0.f)
                f = 0.f;
            if (f > 1.f)
                f = 1.f;
            if (ft < 0.f)
                ft = 0.f;
            if (ft > 1.f)
                ft = 1.f;
            yy = horizon + f * (bottom - horizon);
            yy2 = horizon + ft * (bottom - horizon);
            lane = e->op == RC_PAD_DN || e->op == RC_PFX ? 16 : e->a & 15u;
            width = ((float)topw + (float)(botw - topw) * f) * .88f / 16.f;
            xx = cx + (int)(((float)lane - 7.5f) * (topw / 2.f + (botw - topw) * f / 2.f) / 8.f);
            ytop = yy < yy2 ? yy : yy2;
            ybottom = yy > yy2 ? yy : yy2;
            fill(xx - (int)(width / 2.f), (int)ytop, (int)width, (int)(ybottom - ytop + 2), hw_event_col(e));
            shown++;
        }
    }
    if (playing_now()) {
        float f = 1.f - (hw_focus_bar() - start) / (float)window;
        if (f >= 0.f && f <= 1.f)
            fill(cx - 1, horizon + (int)(f * (bottom - horizon)), 2, 5, COL_WHITE);
    }
    if (!shown)
        text(1, FS(13), cx, (horizon + bottom) / 2, "PLAY OR RECORD TO FILL THE ROAD", COL_GRAY, 1);
}

/* The FM-1 Highway renderer.  Unlike the first port, every object below uses
 * the same session coordinate and perspective transform: events, grid,
 * playhead, gates, waveform blocks, and automation rails all travel toward
 * the player at the bottom of the road. */
static void hw_draw(int panel)
{
    uint32_t total = NPAT * RC_BARS_MAX, p, k, shown = 0u;
    float window, start, view_k, depth, lane_width;
    int x0, y0, w, h, top, bottom, cx, lane;
    char t[64];
    hw_runtime();
    x0 = panel ? UX(8) : 0;
    y0 = panel ? UY(516) : 0;
    w = panel ? L_W - UX(16) : L_W;
    h = panel ? UY(144) : L_H;
    top = y0 + (panel ? h * 24 / 100 : UY(56));
    bottom = y0 + h * 94 / 100;
    cx = x0 + w / 2;
    window = hw_rt.n > 0.f ? hw_rt.n : 128.f;
    start = hw_window_start(total, (uint32_t)(window + .5f));
    view_k = hw_view_kf(window);
    depth = 9.f * view_k;
    lane_width = (w / 240.f) * (10.6f + 6.9f * view_k);
    if (!panel) {
        fill(0, 0, L_W, L_H, COL_BG);
        text(1, FS(30), UX(18), UY(16), "HIGHWAY", COL_HI, 0);
        text(0, FS(14), UX(18), UY(48), "FM-1 SESSION ROAD  |  SELECT: ZOOM  |  SELECT + R2: RETURN", COL_DIM, 0);
    } else {
        fill(x0, y0, w, h, COL_BG);
        text_fit(1, FS(16), x0 + UX(8), y0 + UY(5), w - UX(16),
                 vw_modifier_hint(layer_now()) ? vw_modifier_hint(layer_now()) : "HIGHWAY", COL_HI, 0);
    }
    snprintf(t, sizeof t, "%u BARS", (unsigned)(window + .5f));
    text(1, panel ? FS(12) : FS(18), panel ? x0 + w - UX(8) : L_W - UX(18),
         panel ? y0 + UY(8) : UY(24), t, COL_GRAY, 2);

    /* FM-1 does not draw a 1/16-bar grid at every zoom.  At the full
     * 128-bar view it uses an 8-bar step; drawing the fine grid here turns
     * the road into a solid striped rectangle on the R36 display. */
    {
        int lane_step = window < 1.5f ? 16 : view_k > .5f ? 4 : 2;
        for (lane = 0; lane <= 16; lane += lane_step) {
            int xa = (int)hw_event_x(lane, (float)cx, lane_width, 1.f, depth);
            int xb = (int)hw_event_x(lane, (float)cx, lane_width, 0.f, depth);
            SDL_SetRenderDrawColor(g_ren, COL_LINE.r, COL_LINE.g, COL_LINE.b, 255);
            SDL_RenderDrawLine(g_ren, xa, top, xb, bottom);
        }
    }
    {
        /* The full-screen FM-1 overview still has one-bar ground bands.
         * The previous 8-bar step left a bare spreadsheet-like grid on the
         * 720x720 handheld; reserve the 1/16-bar grid for close zoom only. */
        float grid_step = window > 32.f ? 1.f : window > 8.f ? 1.f : window > 1.5f ? .25f : .0625f;
        int32_t first = (int32_t)floorf(start / grid_step) - 1;
        int32_t last = (int32_t)ceilf((start + window) / grid_step);
        int32_t gg;
        for (gg = first; gg <= last; gg++) {
            float bar = (float)gg * grid_step;
            float u = (bar - start) / window;
            float yy;
            int left, right;
            if (u < 0.f || u > 1.f)
                continue;
            yy = hw_view_y(u, (float)top, (float)bottom, depth);
            left = (int)hw_event_x(0, (float)cx, lane_width, u, depth);
            right = (int)hw_event_x(16, (float)cx, lane_width, u, depth);
            fill(left, (int)yy, right - left, panel ? 1 : UY(2) > 1 ? UY(2) : 2,
                 gg % 4 == 0 ? COL_WHITE : COL_GRAY);
        }
    }

    /* Events are session slots.  Empty future space remains empty; it is not
     * compressed out of the camera. */
    for (p = 0; p < NPAT; p++) {
        const pat_t *q = &pats.p[p];
        float po = hw_pat_base(p);
        if (!q->n)
            continue;
        for (k = 0; k < q->n; k += rc_len(ed_at(p, k))) {
            const rc_ev_t *e = ed_at(p, k);
            int up, lane_i, ex, ew, ey, ey2, rail, slice = -1;
            float at, to, u, ut, s, st, yy, yy2, width;
            col_t c;
            if (e->op != RC_KEY_DN && e->op != RC_PAD_DN && e->op != RC_PFX && e->op < RC_SET8)
                continue;
            at = po + (float)e->t / (float)ED_BAR_T - start;
            up = ed_up(p, k);
            to = up >= 0 ? po + (float)ed_at(p, (uint32_t)up)->t / (float)ED_BAR_T - start : at + 1.f / 16.f;
            if (to < -.08f * window || at > window)
                continue;
            u = brk_clampf(at / window, -.08f, 1.f);
            ut = brk_clampf(to / window, -.08f, 1.f);
            s = hw_view_scale(u, depth);
            st = hw_view_scale(ut, depth);
            yy = hw_view_y(u, (float)top, (float)bottom, depth);
            yy2 = hw_view_y(ut, (float)top, (float)bottom, depth);
            ey = (int)(yy < yy2 ? yy : yy2);
            ey2 = (int)(yy > yy2 ? yy : yy2);
            if (e->op >= RC_SET8) {
                /* Move/automation values are rails, not note blocks.  Keep
                 * two rail families at the edges of the road. */
                rail = e->op & 3u;
                ex = rail < 2 ? x0 + UX(12 + rail * 8) : x0 + w - UX(12 + (rail - 2) * 8);
                SDL_SetRenderDrawColor(g_ren, COL_AMB.r, COL_AMB.g, COL_AMB.b, 255);
                SDL_RenderDrawLine(g_ren, ex, ey, ex, ey2 > ey ? ey2 : ey + 2);
                fill(ex - UX(3), ey - UY(2), UX(7), UY(4), COL_HI);
                shown++;
                continue;
            }
            lane_i = e->op == RC_PAD_DN || e->op == RC_PFX ? 16 : e->a & 15u;
            width = lane_width * s * .82f;
            ex = (int)hw_event_x(lane_i, (float)cx, lane_width, u, depth);
            c = hw_event_col(e);
            ew = (int)(width < 2.f ? 2.f : width);
            fill(ex - ew / 2, ey, ew, ey2 - ey + (panel ? 2 : UY(5)), c);
            if (e->op == RC_KEY_DN) {
                slice = e->a & 15u;
                hw_waveform(slice, ex - ew / 2, ey, ew, ey2 - ey + 1);
            } else {
                frame(ex - ew / 2, ey, ew, ey2 - ey + (panel ? 2 : UY(5)), 1, COL_WHITE);
            }
            if (e->op == RC_PAD_DN || e->op == RC_PFX)
                text_fit(1, panel ? FS(9) : FS(12), ex, ey + UY(3), ew, e->op == RC_PFX ? "FX" : "GATE", COL_BG, 1);
            shown++;
            (void)st;
        }
    }
    /* Held FX gates are visible at the player end, even when their event is
     * outside the current camera slice. */
    for (k = 0; k < BRK_NPADS; k++)
        if (vw_st.pads >> k & 1u) {
            int gx = x0 + UX(16) + (int)((uint32_t)k * (uint32_t)(w - UX(32)) / BRK_NPADS);
            frame(gx, bottom - UY(24), (w - UX(32)) / BRK_NPADS - UX(3), UY(18), 1, COL_HI);
        }
    if (playing_now()) {
        float u = (hw_rt.t + hw_rt.off - start) / window;
        if (u >= -.08f && u <= 1.f) {
            int py = (int)hw_view_y(u, (float)top, (float)bottom, depth);
            int pw = (int)(lane_width * hw_view_scale(u, depth));
            fill(cx - pw, py, pw * 2, panel ? UY(3) : UY(6), COL_WHITE);
        }
    }
    hw_reaction(cx, top, bottom, (int)lane_width);
    if (!shown)
        text(1, panel ? FS(13) : FS(22), cx, (top + bottom) / 2, "PLAY OR RECORD TO FILL THE ROAD", COL_GRAY, 1);
    if (!panel)
        text(0, FS(14), UX(18), L_H - UY(18), "HIGHWAY: SELECT ZOOMS  |  SELECT + R2 TO RETURN TO THE PLAY PANEL", COL_GRAY, 0);
}

/* -------------------------------------------------------------------------------------------------------------- the cheat sheet --- */
typedef struct {
    int g[4], ng;
    char label[40];
} cs_item_t;
static int cs_group(int ly, const int *ps, int n, cs_item_t *it)   /* buttons that play keys in a row: one item */
{
    char a[24], b[24];
    int i;
    int at[4], fam = -1;
    for (i = 0; i < n; i++) {            /* keys of one row, in order (1 2 3 4, not 1 4 3 2) */
        int j, f = -1, x = -1;
        if (map[ly][ps[i]].k != AK_KEY || map[ly][ps[i]].sel)
            return 0;
        for (j = 0; j < 16; j++)
            if (WHITE_K[j] == map[ly][ps[i]].a)
                f = 0, x = j;
        for (j = 0; j < 11; j++)
            if (BLACK_K[j] == map[ly][ps[i]].a)
                f = 1, x = j;
        if (f < 0 || (i && (f != fam || x != at[0] + i)))
            return 0;
        fam = f, at[i] = x;
    }
    act_label(map[ly][ps[0]], a, sizeof a);
    act_label(map[ly][ps[n - 1]], b, sizeof b);
    it->ng = n;
    for (i = 0; i < n; i++)
        it->g[i] = glyph_of_p(ps[i]);
    if (!strcmp(a, b))
        snprintf(it->label, sizeof it->label, "%s", a);
    else if (strchr(a, ' ') && strchr(b, ' ') && strchr(a, ' ') - a == strchr(b, ' ') - b &&
             !strncmp(a, b, (size_t)(strchr(a, ' ') - a)) && strncmp(a, "PAD ", 4))
        snprintf(it->label, sizeof it->label, "%.*s %s-%s", (int)(strchr(a, ' ') - a), a, strchr(a, ' ') + 1,
                 strchr(b, ' ') + 1);
    else
        snprintf(it->label, sizeof it->label, "%s..%s", a + (strncmp(a, "PAD ", 4) ? 0 : 4), b + (strncmp(b, "PAD ", 4) ? 0 : 4));
    return 1;
}
static void cs_one(int ly, int p, cs_item_t *it, int *n)
{
    act_t a = map[ly][p];
    if (a.k == AK_NONE)
        return;
    it[*n].ng = 1, it[*n].g[0] = glyph_of_p(p);
    act_label(a, it[*n].label, sizeof it[*n].label);
    (*n)++;
}
static void vw_cheat(void)
{
    static const int DP[4] = {P_LEFT, P_UP, P_RIGHT, P_DOWN}, FC[4] = {P_Y, P_X, P_A, P_B};
    cs_item_t it[24];
    int ly = layer_now(), n = 0, i, rows, cols, y0 = UY(516), x, y, compact;
    float cw, ch;
    char t[48];
    compact = ly == LY_PLAY || vw_modifier_hint(ly);
    cols = compact ? 5 : 4;
    if (compact)
        y0 = UY(668);
    if (pref_layout == 1 && ly == LY_PLAY)   /* the cheat sheet off: the page gets its room (held layers still show) */
        return;
    memset(it, 0, sizeof it);
    if (!cs_group(ly, DP, 4, &it[n]))
        for (i = 0; i < 4; i++)
            cs_one(ly, DP[i], it, &n);
    else
        n++;
    if (!cs_group(ly, FC, 4, &it[n]))
        for (i = 0; i < 4; i++)
            cs_one(ly, FC[i], it, &n);
    else
        n++;
    if (ly == LY_PLAY || ly == LY_HI || ly == LY_PADS || ly == LY_PADS2) {
        if (ly == LY_PLAY) {
            cs_one(ly, P_R1, it, &n);
            cs_one(ly, P_L1, it, &n);
        }
        cs_one(ly, P_L2, it, &n);
        cs_one(ly, P_R2, it, &n);
    } else {
        cs_one(ly, P_L1, it, &n);
        cs_one(ly, P_R1, it, &n);
        cs_one(ly, P_L2, it, &n);
        cs_one(ly, P_R2, it, &n);
    }
    {   /* L3 / R3: one item when they are the two ways of one knob */
        act_t a = map[ly][P_L3], b = map[ly][P_R3];
        if (a.k == AK_ENC && b.k == AK_ENC && a.a == b.a && a.sel == b.sel && a.d == -b.d) {
            act_label(a, t, sizeof t);
            t[strlen(t) > 2 ? strlen(t) - 2 : 0] = 0;
            it[n].ng = 2, it[n].g[0] = G_L3, it[n].g[1] = G_R3;
            snprintf(it[n].label, sizeof it[n].label, "%s - +", t);
            n++;
        } else {
            cs_one(ly, P_L3, it, &n);
            cs_one(ly, P_R3, it, &n);
        }
    }
    if (ly == LY_SELECT)
        it[n].ng = 1, it[n].g[0] = G_START, snprintf(it[n].label, sizeof it[n].label, "R36 MENU"), n++;
    else if (ly == LY_START)
        it[n].ng = 1, it[n].g[0] = G_SELECT, snprintf(it[n].label, sizeof it[n].label, "R36 MENU"), n++;
    else {
        char a[24], b[24];
        act_label(tap_act[0], a, sizeof a);
        act_label(tap_act[1], b, sizeof b);
        if (tap_act[1].k == AK_ENC && tap_act[1].a == EN_SELECT && tap_act[1].d > 0 && !tap_act[1].sel)
            snprintf(b, sizeof b, "NEXT");
        it[n].ng = 1, it[n].g[0] = G_START, snprintf(it[n].label, sizeof it[n].label, "TAP %s / HOLD NAV", a), n++;
        it[n].ng = 1, it[n].g[0] = G_SELECT, snprintf(it[n].label, sizeof it[n].label, "TAP %s / HOLD PAGES", b), n++;
    }
    if (L_MODE == LM_WIDE) {             /* a column on the right: the layer's name, then an item a row */
        int sx = L_W, sw = g_w - L_W, ty = (int)(g_h * 14 / 720.f), rh, gh, k;
        float su = g_h / 720.f;
        fill(sx, 0, sw, g_h, mixc(COL_BG, COL_BLOCK, 0.3f));
        fill(sx, 0, (int)(3 * su) > 2 ? (int)(3 * su) : 2, g_h, ly == LY_PLAY ? COL_LINE : COL_HI);
        text_fit(1, fsize((int)(17 * su)), sx + (int)(14 * su), ty, sw - (int)(24 * su), LY_TITLE[ly],
                 ly == LY_PLAY ? COL_GRAY : COL_HI, 0);
        ty += (int)(40 * su);
        rh = (g_h - ty - (int)(8 * su)) / (n ? n : 1);
        if (rh > (int)(52 * su))
            rh = (int)(52 * su);
        gh = rh * 6 / 10 > (int)(30 * su) ? (int)(30 * su) : rh * 6 / 10;
        for (i = 0; i < n; i++) {
            int si = fsize(gh * 70 / 100 > 11 ? gh * 70 / 100 : 11);
            y = ty + i * rh + (rh - gh) / 2;
            x = sx + (int)(14 * su);
            for (k = 0; k < it[i].ng; k++)
                x += r_glyph(x, y, it[i].g[k], gh, p_held[it[i].g[k] < NP ? it[i].g[k] : 0] && it[i].g[k] < NP) + (int)(4 * su);
            text_fit(1, si, x + (int)(6 * su), y + (gh - font_of(1, si)->h) / 2, g_w - x - (int)(16 * su), it[i].label,
                     COL_WHITE, 0);
        }
        return;
    }
    if (L_MODE == LM_TINY) {             /* over CHOPPAH's screen while a layer is held: two columns */
        int rh, gh, k, si;
        if (ly == LY_PLAY)
            return;
        fill_a(0, 0, g_w, g_h, COL_BG, 225);
        si = fsize(11);
        text_fit(1, si, 4, 2, g_w - 8, LY_TITLE[ly], COL_HI, 0);
        rh = (g_h - 18) / ((n + 1) / 2 ? (n + 1) / 2 : 1);
        gh = rh - 3 > 16 ? 16 : rh - 3;
        for (i = 0; i < n; i++) {
            x = 3 + (i % 2) * (g_w / 2);
            y = 18 + (i / 2) * rh;
            for (k = 0; k < it[i].ng; k++)
                x += r_glyph(x, y, it[i].g[k], gh, 0) + 1;
            text_fit(1, si, x + 2, y + (gh - font_of(1, si)->h) / 2, (i % 2 + 1) * (g_w / 2) - x - 4, it[i].label,
                     COL_WHITE, 0);
        }
        return;
    }
    /* drawn: the layer's name, then the items in a grid (a last row of two: half the width each) */
    fill(0, y0, L_W, L_H - y0, mixc(COL_BG, COL_BLOCK, 0.3f));
    fill(0, y0, L_W, UY(2) > 1 ? UY(2) : 2, ly == LY_PLAY ? COL_LINE : COL_HI);
    text(1, FS(15), UX(12), y0 + UY(7), LY_TITLE[ly], ly == LY_PLAY ? COL_GRAY : COL_HI, 0);
    rows = (n + cols - 1) / cols;
    cw = L_W / (float)cols;
    ch = (L_H - y0 - UY(28)) / (float)(rows ? rows : 1);
    for (i = 0; i < n; i++) {
        int r = i / cols, c = i % cols, gh = compact ? UY(18) : UY(22), k, last2 = r == rows - 1 && n % cols == 2;
        float cwi = last2 ? cw * 2.f : cw;
        if (last2)
            c = i % cols;
        x = (int)(c * cwi) + UX(10);
        y = y0 + UY(28) + (int)(r * ch) + ((int)ch - gh) / 2;
        for (k = 0; k < it[i].ng; k++)
            x += r_glyph(x, y, it[i].g[k], gh, p_held[it[i].g[k] < NP ? it[i].g[k] : 0] && it[i].g[k] < NP) + UX(3);
        text_fit(1, compact ? FS(14) : FS(17), x + UX(4), y + (gh - font_of(1, compact ? FS(14) : FS(17))->h) / 2,
                 (int)((c + 1) * cwi) - x - UX(8), it[i].label, COL_WHITE, 0);
    }
}

/* the tiny layout: the break, the tempo and the page, the waveform and the 16 slices, the four knobs large */
static void vw_tiny(void)
{
    static const char *const KN[4] = {"K1", "K2", "K3", "K4"};
    int w = g_w, h = g_h, i, x, n = vw_b ? (int)(vw_b->nslices < 16u ? vw_b->nslices : 16u) : 0, s1 = fsize(15), s2 = fsize(11);
    int wy = h * 38 / 240, wh = h * 52 / 240, by = h * 94 / 240, bh = h * 30 / 240, ky = h * 132 / 240, kh = h * 50 / 240;
    char t[32];
    if (playing_now())
        fill_tri(6, 6, 6, 18, 16, 12, COL_HI);
    else
        fill(6, 7, 10, 10, COL_GRAY);
    text_fit(1, s1, 22, 2, w / 2 - 24, vw_b ? break_name(set.brk) : "", COL_WHITE, 0);
    snprintf(t, sizeof t, "P%u  %u.%u", set.pattern + 1u, set.tempo_x10 / 10u, set.tempo_x10 % 10u);
    text(1, s1, w - 4, 2, t, ui.rec || rc.on ? COL_WARN : COL_WHITE, 2);
    snprintf(t, sizeof t, "%s  %s", VP_NAME[vw_page()], ui.page == PG_FX ? (ui.fx_chain ? "CHAIN" : BRK_FXT_NAME[chs(ui.fx_focus % BRK_FX_SLOTS)->type % BRK_NFXT])
             : ui.page == PG_ARP ? BRK_FXT_NAME[pfx_at(pfx_sel)->type % BRK_NFXT] : ui.page == PG_SEQ ? SEQL[ui.seq_lane] : ui.page == PG_EDIT ? ED_LVL[ed.lvl]
             : ui.page == PG_GLOBAL ? GPART[ui.gpage] : ui.page == PG_MIX ? (ui.mpage == 0u ? "LEVELS" : ui.mpage == 1u ? "ROUTE" : "GROOVE")
             : ui.page == PG_SPLIT ? "SPLIT" : ui.page == PG_GEN ? "GENERATOR" : ui.page == PG_LOOP ? "LOOP" : "");
    fill(0, 21, w, 1, COL_LINE);
    text(1, s2, 4, 23, t, COL_HI, 0);
    if (vw_modifier_hint(layer_now()))
        text_fit(1, s2, 4, ky - font_of(1, s2)->h - 2, w - 8, vw_modifier_hint(layer_now()), COL_HI, 0);
    if (n) {
        vw_peaks(w - 8);
        for (x = 0; x < w - 8; x++) {
            uint32_t at = (uint32_t)((uint64_t)vw_b->len * (uint32_t)x / (uint32_t)(w - 8));
            int a = vw_pk[x] * wh / 2 / 32768, on;
            for (i = 0; i < n && !(at >= vw_b->slice[i] && at < vw_b->slice[i + 1]); i++)
                ;
            on = playing_now() && i == vw_st.slice;
            fill(4 + x, wy + wh / 2 - a, 1, 2 * a + 1, on ? COL_HI : COL_GRAY);
        }
        if (playing_now() && vw_st.pos >= 0.f)
            fill(4 + (int)(vw_st.pos * (w - 8) / vw_b->len), wy, 1, wh, COL_WHITE);
    }
    for (i = 0; i < 16; i++) {
        int bx = 4 + (i % 8) * (w - 8) / 8, ry = by + (i / 8) * (bh / 2 + 1), on = i < n && i == vw_st.slice && playing_now();
        fill(bx, ry, (w - 8) / 8 - 2, bh / 2 - 1, on ? COL_HI : vw_st.key == i ? COL_GRAY : COL_BLOCK);
        snprintf(t, sizeof t, "%d", i + 1);
        text(1, s2, bx + (w - 8) / 16, ry + (bh / 2 - font_of(1, s2)->h) / 2, t, on ? COL_BG : i < n ? COL_WHITE : COL_DIM, 1);
    }
    for (i = 0; i < 4; i++) {
        int bx = 4 + (i & 1) * (w - 8) / 2, ry = ky + (i >> 1) * (kh + 2), st;
        const char *nm = foot_knob((uint32_t)i, t);
        st = foot_knob_state((uint32_t)i, t, 0);
        fill(bx, ry, (w - 8) / 2 - 2, kh, COL_BLOCK);
        text_fit(1, s2, bx + 5, ry + 2, w / 2 - 30, nm && nm[0] ? nm : "-", st == FOOT_ACTIVE ? COL_HI : COL_DIM, 0);
        text(1, s2, bx + (w - 8) / 2 - 7, ry + 2, KN[i], COL_DIM, 2);
        text_fit(1, fsize(22), bx + 5, ry + kh - font_of(1, fsize(22))->h, (w - 8) / 2 - 12, nm && nm[0] ? t : "",
                 st == FOOT_ACTIVE ? COL_WHITE : COL_GRAY, 0);
    }
}

/* ------------------------------------------------------------------------------------------------- the frame --- */
static void menu_draw(void);
static void editor_draw(void);
static uint32_t rc_sig(void)                     /* the patterns, recorded and edited */
{
    uint32_t h = pats.nev, i;
    for (i = 0; i < NPAT; i++)
        h = h * 31u + pats.p[i].n + pats.p[i].lane[0] * 3u + pats.p[i].lane[1] * 5u + pats.p[i].lane[2] * 7u + pats.p[i].bars;
    for (i = 0; i < pats.nev; i++)
        h = h * 31u + rc_ev[i].t + ((uint32_t)rc_ev[i].a << 16);
    return h;
}
static uint32_t draw_sig(void)                   /* what the picture depends on: no change, no new frame */
{
    uint32_t h = 2166136261u, i;
    char t[24];
#define MIX(v) (h = (h ^ (uint32_t)(v)) * 16777619u)
    MIX(vw_st.step); MIX(vw_st.bar); MIX(vw_st.bar16); MIX((int)(vw_st.phase * 1000.f)); MIX(vw_st.slice); MIX(vw_st.pads); MIX(vw_st.key); MIX(playing_now());
    MIX(ui.page); MIX(ui.shown); MIX(ui.key_layer); MIX(ui.fx_focus); MIX(ui.fx_chain); MIX(ui.mpage); MIX(ui.gpage);
    MIX(ui.seq_lane); MIX(ui.rt_row); MIX(ui.rec); MIX(set.brk); MIX(set.pattern); MIX(set.tempo_x10);
    MIX(pfx_on()); MIX(held_keys); MIX(held_btn); MIX(p_dirty); MIX(master); MIX(ui_mode);
    MIX(g_w * 7 + g_h); MIX(layer_now()); MIX((uint32_t)(uintptr_t)vw_b);
    for (i = 0; i < NP; i++)
        MIX(p_held[i]);
    for (i = 0; i < 4; i++) {
        const char *nm = foot_knob(i, t);
        MIX((uintptr_t)nm);
        while (nm && *nm) MIX(*nm++);
        for (nm = t; *nm; nm++) MIX(*nm);
    }
    MIX(wo_f != 0); MIX(ui.fx_page); MIX(ui.ntaps); MIX(ui.tap_last); MIX(set.swing);
    MIX(ui.seq_step); MIX(vw_st.bar16); MIX(pfx_sel); MIX(pfx_part);
    for (i = 0; i < 4; i++)
        MIX((int)(stick_ui[i] * 1000.f));
    MIX(ed.lvl); MIX(ed.pat); MIX(ed.bar); MIX(ed.step); MIX(ed.focus); MIX(ed.ev); MIX(ed.recit); MIX(ed.highway); MIX(ed.highway_zoom); MIX(rc_sig()); MIX(rc.on); MIX(rp.on); MIX(rp.run); MIX(pat_next);
    MIX(highway_full);
    if (playing_now())
        MIX((int)(vw_st.pos / 512.f));   /* (the playhead: about 90 moves a second at most) */
    if (highway_full || (ui.page == PG_HOME && (layer_now() == LY_PLAY || vw_modifier_hint(layer_now()))))
        MIX(SDL_GetTicks() / 33u);       /* Highway is a 30 fps state machine, not a 16th-note repaint */
    if (SDL_GetTicks() < g_toast_t || SDL_GetTicks() < g_vol_t)
        MIX(SDL_GetTicks() / 50u);
#undef MIX
    return h;
}
static void ui_init(void)
{
    SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_NONE);
    if (!getenv("CHOPPAH_NOPREVOL") && master == 2048u)
        master = 3600u;                          /* (halfway is quiet on a handheld's speaker) */
}
static int draw_frame(void)                      /* drawn (to present) or not: nothing changed */
{
    static uint32_t last_draw;
    uint32_t sig;
    brk_status_ctx(eng, &vw_st);
    vw_b = brk_get_break_ctx(eng);
    sig = draw_sig();
    if (ui_mode == 0 && sig == draw_sig_last && SDL_GetTicks() - last_draw < 1000u)
        return 0;                                /* nothing new to show */
    draw_sig_last = sig;
    last_draw = SDL_GetTicks();
    p_dirty = 0;
    if (ui_mode == 2) {
        editor_draw();
    } else {
        SDL_SetRenderDrawColor(g_ren, COL_BG.r, COL_BG.g, COL_BG.b, 255);
        SDL_RenderClear(g_ren);
        lay_page();
        if (ui_mode == 1)
            lay_full();
        if (L_MODE == LM_TINY && ui_mode == 0 && !highway_full && !(ui.page == PG_EDIT && ed.highway)) {
            vw_tiny();
            vw_cheat();
        } else if (ui_mode == 1) {
            vw_header();
            menu_draw();
        } else {
            if (highway_full || (ui.page == PG_EDIT && ed.highway)) {
                hw_draw(0);
            } else {
                vw_header();
                vw_pages(layer_now() == LY_SELECT);
                vw_parts();
                switch (vw_page()) {
                case VP_HOME: vw_home(); break;
                case VP_FX: vw_fx(); break;
                case VP_MIXER: vw_mix(); break;
                case VP_TAP: vw_tap(); break;
                case VP_GLOBAL: vw_global(); break;
                case VP_SEQ: vw_seq(); break;
                case VP_ARP: vw_arp(); break;
                case VP_EDIT: vw_edit(); break;
                }
                vw_knobs();
                if (ui.page == PG_HOME && (layer_now() == LY_PLAY || vw_modifier_hint(layer_now())))
                    hw_draw(1);
                vw_cheat();
            }
        }
    }
    lay_full();
    if (SDL_GetTicks() < g_toast_t) {            /* the toast, over everything */
        int si = FS(22), w = txt_w(1, si, g_toast) + UX(40), h = font_of(1, si)->h + UY(16);
        int x = (L_W - w) / 2, y = UY(452);
        fill(x, y, w, h, COL_HI);
        text(1, si, L_W / 2, y + UY(8), g_toast, COL_BG, 1);
    }
    return 1;
}

static void shot_save(const char *path)          /* the test mode's screenshot (BMP) */
{
    SDL_Surface *s;
    draw_sig_last = 0;
    draw_frame();                                /* (drawn fresh; the software renderer reads it back as presented) */
    s = SDL_CreateRGBSurfaceWithFormat(0, g_w, g_h, 32, SDL_PIXELFORMAT_ARGB8888);
    if (s && SDL_RenderReadPixels(g_ren, 0, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch) == 0)
        SDL_SaveBMP(s, path);
    if (s)
        SDL_FreeSurface(s);
    r36_log("shot %s", path);
}
