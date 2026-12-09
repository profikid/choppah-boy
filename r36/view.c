/* SPDX-License-Identifier: MPL-2.0 */
/* CHOPPAH BOY: the screen (part of main.c's unity build). CHOPPAH's engine and its pages' logic run unchanged; this
 * draws what they hold, sharp at the panel's own resolution, instead of the FM-1's 240x240 picture:
 *
 *   the transport    play / stop, the break, the pattern, the tempo, the two bars' beats
 *   the pages        HOME FX ARP SEQ EDIT TAP MIXER GLOBAL, always there (SELECT held: each shows its button)
 *   the parts        the page's parts (PERFORM SPLIT GENERATOR LOOP, CHAIN and the slots, ...) and where you are
 *   the page         its own picture (HOME: the waveform, the 16 slices, the 11 pads)
 *   K1-K4            each knob's name and value as CHOPPAH's foot has them (foot_knob: always the firmware's own),
 *                    greyed when off, and the stick that turns it
 *   the cheat sheet  what every button does in the layer held now
 *
 * Laid out for 720x720; other sizes scale (sizes in "u", 1/720 of the shorter side). */

/* the layout: SQUARE (and 4:3, portrait) the 720x720 one stretched; WIDE (3:2 and wider) the page on the left at the
 * full height, the cheat sheet a column on the right; TINY (under 300 px) CHOPPAH's own 240x240 screen, as the FM-1
 * shows it, the cheat sheet over it while a layer is held. L_W x L_H: the page's room (at 0, 0); L_DH the design's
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
        r_ring(x + h / 2, y + h / 2, h / 2, h / 7 > 1 ? h / 7 : 1, bg);
        fill_disc(x + h / 2, y + h / 2, h / 5, on ? COL_HI : COL_WHITE);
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
/* the button in the SELECT layer that opens FM-1 button b (the pages row shows it) */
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
        if (arp_kind == AK_PACK) {
            x = vw_tab(x, "PACK", 1);
            snprintf(crumb, sizeof crumb, "%s", PK_SECTION[pk_section]);
        } else if (arp_kind == AK_PAD) {
            snprintf(t, sizeof t, "PAD %u", (unsigned)pfx_sel + 1u);
            x = vw_tab(x, t, 1);
            snprintf(crumb, sizeof crumb, "%s %s", BRK_FXT_NAME[usl(fxk())->type % BRK_NFXT], FXPG ? fx_part_name() : "MAIN");
        } else if (arp_kind == AK_OFF) {
            snprintf(t, sizeof t, "KEY %u", (unsigned)arp_key + 1u);
            x = vw_tab(x, t, 1);
        } else {
            snprintf(t, sizeof t, "%c%u", arp_kind == AK_LOOP ? 'L' : 'S',
                     (unsigned)(arp_kind == AK_LOOP ? arp_li : arp_si) + 1u);
            x = vw_tab(x, t, 1);
            x = vw_tab(x, "MAIN", !ly_part);
            x = vw_tab(x, "MORE", ly_part);
            snprintf(crumb, sizeof crumb, "%s", arp_kind == AK_LOOP ? lyL[arp_li].name : lyS[arp_si].name);
        }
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

/* the pages not yet drawn here: CHOPPAH's own picture of the page (its middle: under the tabs, over the foot),
 * smoothly scaled into the page's room. Each page gets its own picture in the next phases. */
static SDL_Texture *vw_fb_tex;
static uint32_t vw_fb_seen = 0xFFFFFFFFu;
static void vw_fallback(void)
{
    static uint32_t px[240 * 148];
    int i, ah = UY(404) - UY(140), aw = L_W - UX(16), w, h;
    SDL_Rect dst;
    if (!vw_fb_tex) {
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
        vw_fb_tex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, 240, 148);
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    }
    if (!vw_fb_tex)
        return;
    if (lcd_changes != vw_fb_seen) {
        vw_fb_seen = lcd_changes;
        for (i = 0; i < 240 * 148; i++) {
            uint16_t v = fb[44 * 240 + i], c = (uint16_t)(v >> 8 | v << 8);
            uint32_t r = (c >> 11 & 31) * 255u / 31u, g = (c >> 5 & 63) * 255u / 63u, b = (c & 31) * 255u / 31u;
            px[i] = 0xFF000000u | r << 16 | g << 8 | b;
        }
        SDL_UpdateTexture(vw_fb_tex, 0, px, 240 * 4);
    }
    h = ah, w = h * 240 / 148;
    if (w > aw)
        w = aw, h = w * 148 / 240;
    dst = (SDL_Rect){(L_W - w) / 2, UY(140) + (ah - h) / 2, w, h};
    SDL_RenderCopy(g_ren, vw_fb_tex, 0, &dst);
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
    char t[24];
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
 * thread holds the FM-1 here), the bank the knobs turn now lit */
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
/* the whole accordion open at once: every part's four values, the part the knobs turn lit; LINK says how it stands */
static void vw_global(void)
{
    static const char *const SEC[GPARTS] = {"CONNECT", "", "", "PLAY", "", "SYSTEM"};
    int x0 = UX(8), w = L_W - UX(16), y = UY(140), lw = UX(120), rh = UY(36), i, k;
    uint8_t was = ui.gpage;
    for (k = 0; k < (int)GPARTS; k++) {
        uint32_t g = G_ORDER[k];
        int ry = y + k * (rh + UY(4)) + (k >= 3 ? UY(6) : 0) + (k >= 5 ? UY(6) : 0), lit = g == was;
        fill(x0, ry, lw - UX(6), rh, lit ? COL_HI : COL_BLOCK);
        if (SEC[k][0])
            text(1, FS(11), x0 + UX(8), ry + UY(2), SEC[k], lit ? COL_BG : COL_DIM, 0);
        text(1, FS(18), x0 + UX(8), ry + rh - font_of(1, FS(18))->h - UY(3), GPART[g], lit ? COL_BG : COL_WHITE, 0);
        ui.gpage = (uint8_t)g;
        if (g == GP_LINK) {              /* LINK: how it stands, not four values */
            char t[48];
            if (link_up())
                snprintf(t, sizeof t, "LINKED: %s", lk.name[0] ? lk.name : "CHOPPAH");
            else if (lk.pending)
                snprintf(t, sizeof t, "REQUEST FROM %s  (SEL APPROVES)", lk.name);
            else if (lk.off)
                snprintf(t, sizeof t, "OFF  -  OPEN IT AND PRESS SEL TO LOOK FOR CHOPPAHS");
            else
                snprintf(t, sizeof t, "LOOKING  -  %u NEARBY", (unsigned)link_found());
            fill(x0 + lw, ry, w - lw, rh, lit ? mixc(COL_BG, COL_HI, 0.22f) : mixc(COL_BG, COL_BLOCK, 0.6f));
            text_fit(1, FS(18), x0 + lw + UX(10), ry + (rh - font_of(1, FS(18))->h) / 2, w - lw - UX(20), t,
                     link_up() ? COL_HI : lit ? COL_WHITE : COL_GRAY, 0);
            continue;
        }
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
/* the 11 black keys (what each plays: a pad's effect, a loop, a shot), the one shown framed, the ones sounding lit;
 * under them every bank of the shown one's knobs */
static void vw_arp(void)
{
    static const char *const LM[2] = {"MAIN", "MORE"};
    int x0 = UX(8), w = L_W - UX(16), y = UY(140), kw = (w - UX(4) * 10) / 11, kh = UY(54), i;
    uint32_t mid, lit = arp_lit(&mid);
    char t[16];
    if (arp_kind == AK_PACK) {           /* the pack's own tab: CHOPPAH's picture */
        vw_fallback();
        return;
    }
    for (i = 0; i < (int)NPFX; i++) {
        uint32_t kk;
        const char *s = key_short((uint32_t)i, t, &kk);
        int bx = x0 + i * (kw + UX(4)), on = lit >> i & 1u, sh = (uint32_t)i == arp_key;
        fill(bx, y, kw, kh, on ? COL_HI : kk == BKK_OFF ? mixc(COL_BG, COL_BLOCK, 0.5f) : COL_BLOCK);
        if (sh)
            frame(bx, y, kw, kh, UX(2) > 1 ? UX(2) : 2, COL_WHITE);
        snprintf(t + 8, 8, "%d", i + 1);
        text(1, FS(12), bx + UX(5), y + UY(3), t + 8, on ? COL_BG : COL_DIM, 0);
        text_fit(1, FS(17), bx + kw / 2, y + kh - font_of(1, FS(17))->h - UY(5), kw - UX(4), s && s[0] ? s : "-",
                 on ? COL_BG : kk == BKK_OFF ? COL_DIM : sh ? COL_WHITE : COL_GRAY, 1);
    }
    y += kh + UY(14);
    if (arp_kind == AK_OFF) {
        text(1, FS(20), x0 + UX(4), y + UY(8), "THIS KEY PLAYS NOTHING IN THIS PACK", COL_GRAY, 0);
        return;
    }
    if (arp_kind == AK_PAD) {
        uint32_t ty = pfx_at(pfx_sel)->type, np = fx_npages(ty), p;
        const char *nm[8];
        for (p = 0; p < np && p < 8u; p++)
            nm[p] = ty == FXT_MBCOMP ? MBP_TAB[p % NMBP] : XP_NAME[p % NXP];
        vw_banks(y, UY(404), &pfx_part, np < 8u ? np : 8u, nm, 0);
    } else
        vw_banks(y, UY(404), &ly_part, 2u, LM, 0);
}

/* ----------------------------------------------------------------------------------------------- the page: EDIT --- */
/* the level's 16 items at once (SESSION: the patterns, PATTERN: its bars, BAR: its 16ths), the one framed lit, how many
 * events in each; EVENT keeps CHOPPAH's own picture (the event's every detail) */
static void vw_edit(void)
{
    int x0 = UX(8), w = L_W - UX(16), y = UY(140), cw = (w - UX(6) * 7) / 8, ch = UY(56), i;
    uint32_t f;
    char t[24];
    if (ed.lvl == ED_EVENT || (ed.lvl == ED_SESSION && ed.recit)) {
        vw_fallback();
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
static void vw_knobs(void)
{
    static const char *const ST[4] = {"L STICK X", "L STICK Y", "R STICK X", "R STICK Y"};
    int y = UY(412), h = UY(92), i;
    float w = L_W / 4.f;
    char t[24], ctx[32] = "";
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

/* ---------------------------------------------------------------------------------------------- the cheat sheet --- */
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
    int ly = layer_now(), n = 0, i, rows, cols = 4, y0 = UY(516), x, y;
    float cw, ch;
    char t[48];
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
    if (ly == LY_SELECT && map_stick_master) {
        it[n].ng = 1, it[n].g[0] = G_LS, snprintf(it[n].label, sizeof it[n].label, "VOLUME"), n++;
        it[n].ng = 1, it[n].g[0] = G_RS, snprintf(it[n].label, sizeof it[n].label, "K3 K4"), n++;
    } else
        it[n].ng = 2, it[n].g[0] = G_LS, it[n].g[1] = G_RS, snprintf(it[n].label, sizeof it[n].label, "K1-K4"), n++;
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
        int r = i / cols, c = i % cols, gh = UY(22), k, last2 = r == rows - 1 && n % cols == 2;
        float cwi = last2 ? cw * 2.f : cw;
        if (last2)
            c = i % cols;
        x = (int)(c * cwi) + UX(10);
        y = y0 + UY(28) + (int)(r * ch) + ((int)ch - gh) / 2;
        for (k = 0; k < it[i].ng; k++)
            x += r_glyph(x, y, it[i].g[k], gh, p_held[it[i].g[k] < NP ? it[i].g[k] : 0] && it[i].g[k] < NP) + UX(3);
        text_fit(1, FS(17), x + UX(4), y + (gh - font_of(1, FS(17))->h) / 2, (int)((c + 1) * cwi) - x - UX(8),
                 it[i].label, COL_WHITE, 0);
    }
}

/* the tiny layout: CHOPPAH's own screen, whole, at a whole multiple (sharp) */
static SDL_Texture *vw_full_tex;
static uint32_t vw_full_seen = 0xFFFFFFFFu;
static void vw_tiny(void)
{
    static uint32_t px[240 * 240];
    int i, k;
    SDL_Rect dst;
    if (!vw_full_tex)
        vw_full_tex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, 240, 240);
    if (!vw_full_tex)
        return;
    if (lcd_changes != vw_full_seen) {
        vw_full_seen = lcd_changes;
        for (i = 0; i < 240 * 240; i++) {
            uint16_t v = fb[i], c = (uint16_t)(v >> 8 | v << 8);
            uint32_t r = (c >> 11 & 31) * 255u / 31u, g = (c >> 5 & 63) * 255u / 63u, b = (c & 31) * 255u / 31u;
            px[i] = 0xFF000000u | r << 16 | g << 8 | b;
        }
        SDL_UpdateTexture(vw_full_tex, 0, px, 240 * 4);
    }
    k = (g_w < g_h ? g_w : g_h) / 240;
    if (k < 1) {                         /* (smaller than the FM-1's screen: scaled down to fit) */
        int m = g_w < g_h ? g_w : g_h;
        dst = (SDL_Rect){(g_w - m) / 2, (g_h - m) / 2, m, m};
    } else
        dst = (SDL_Rect){(g_w - 240 * k) / 2, (g_h - 240 * k) / 2, 240 * k, 240 * k};
    SDL_RenderCopy(g_ren, vw_full_tex, 0, &dst);
}

/* ------------------------------------------------------------------------------------------------- the frame --- */
static void menu_draw(void);
static void editor_draw(void);
static uint32_t draw_sig(void)                   /* what the picture depends on: no change, no new frame */
{
    uint32_t h = 2166136261u, i;
    char t[24];
#define MIX(v) (h = (h ^ (uint32_t)(v)) * 16777619u)
    MIX(vw_st.step); MIX(vw_st.slice); MIX(vw_st.pads); MIX(vw_st.key); MIX(playing_now());
    MIX(ui.page); MIX(ui.shown); MIX(ui.key_layer); MIX(ui.fx_focus); MIX(ui.fx_chain); MIX(ui.mpage); MIX(ui.gpage);
    MIX(ui.seq_lane); MIX(ui.rt_row); MIX(ui.rec); MIX(set.brk); MIX(set.pattern); MIX(set.tempo_x10);
    MIX(lit_keys); MIX(lit_btn); MIX(held_keys); MIX(held_btn); MIX(p_dirty); MIX(master); MIX(ui_mode);
    MIX(g_w * 7 + g_h); MIX(layer_now()); MIX(vw_b);
    for (i = 0; i < NP; i++)
        MIX(p_held[i]);
    for (i = 0; i < 4; i++) {
        const char *nm = foot_knob(i, t);
        MIX(nm);
        while (nm && *nm) MIX(*nm++);
        for (nm = t; *nm; nm++) MIX(*nm);
    }
    if (vw_page() != VP_HOME)
        MIX(lcd_changes);
    MIX(ui.fx_page); MIX(ui.ntaps); MIX(ui.tap_last); MIX(set.swing);
    MIX(ui.seq_step); MIX(vw_st.bar16); MIX(arp_key); MIX(arp_kind); MIX(pfx_sel); MIX(pfx_part); MIX(ly_part);
    MIX(ed.lvl); MIX(ed.pat); MIX(ed.bar); MIX(ed.step); MIX(ed.focus); MIX(rc.on); MIX(rp.on); MIX(rp.run); MIX(pat_next);
    MIX(lk.pending); MIX(lk.off);
    if (playing_now())
        MIX((int)(vw_st.pos / 512.f));   /* (the playhead: about 90 moves a second at most) */
    if (SDL_GetTicks() < g_toast_t || SDL_GetTicks() < g_vol_t)
        MIX(SDL_GetTicks() / 50u);
#undef MIX
    return h;
}
static void ui_init(void)
{
    SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_NONE);
    if (!getenv("CHOPPAH_NOPREVOL") && master == 2048u)
        master = 3600u;                          /* (the FM-1's pot halfway is quiet on a handheld's speaker) */
}
static int draw_frame(void)                      /* drawn (to present) or not: nothing changed */
{
    static uint32_t last_draw;
    uint32_t sig;
    brk_status(&vw_st);
    vw_b = brk_get_break();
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
        if (L_MODE == LM_TINY && ui_mode == 0) {
            vw_tiny();
            vw_cheat();
        } else if (ui_mode == 1) {
            vw_header();
            menu_draw();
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
            default: vw_fallback(); break;
            }
            vw_knobs();
            vw_cheat();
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
