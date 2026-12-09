/* SPDX-License-Identifier: MPL-2.0 */
/* CHOPPAH BOY: R36 MENU > BUTTON MAPPING and MIDI MAPPING (part of main.c's unity build, after menu.c).
 *
 * BUTTON MAPPING: every layer (PLAY, HOLD R1, HOLD L1, HOLD L1 + R1, HOLD SELECT, HOLD START, and the quick taps of
 * START and SELECT), every button's action. Conflicts are refused, never kept:
 *   - one action once a layer: picking what another button has asks to swap the two;
 *   - a button held to open a layer can't do anything else in it (shown locked);
 *   - the layer keys (L1, R1) can only be layer keys in the playing layers, and taking one away says which layers
 *     go with it, before it happens;
 *   - SELECT + START is the R36 menu, always (not on the page: nothing can take it).
 * MIDI MAPPING: learn a note or a CC from a controller, then pick its action (any of the buttons', K1-K4 following a
 * CC). A message learnt twice asks first. What isn't learnt goes to the FM-1's built-in MIDI map.
 * Every change is written to mapping.conf at once. */

enum { MPM_LIST, MPM_PICK, MPM_ASK, MPM_LEARN };
static int mp_kind;                      /* 0 buttons, 1 MIDI */
static int mp_mode, mp_ly, mp_row, mp_top;
static int mp_ask_what;                  /* 1 assign (swap), 2 clear, 3 layer defaults, 4 all defaults, 5 MIDI delete,
                                          * 6 MIDI replace */
static char mp_ask_t[3][120];
static act_t mp_new;                     /* the action being put in */
static int mp_other;                     /* the button it swaps with (-1) */
static int mp_learn_row;                 /* MIDI: the row learnt for (-1 a new one) */
static int mp_lt, mp_lc, mp_ln;          /* MIDI: what was learnt */

#define MP_TAPS NLY                      /* the taps' "layer" */
static const uint8_t MP_BTNS[14] = {P_UP, P_DOWN, P_LEFT, P_RIGHT, P_Y, P_X, P_A, P_B, P_L1, P_R1, P_L2, P_R2, P_L3, P_R3};
static const char *const MP_TAB[NLY + 1] = {"PLAY", "HOLD R1", "HOLD L1", "L1 + R1", "HOLD SELECT", "HOLD START", "TAPS"};

/* ------------------------------------------------------------------------------------------ what can be picked --- */
typedef struct {
    act_t a;
    uint8_t grp;
} pick_t;
static const char *const PK_GRP[] = {"NOTHING", "SLICES", "PADS", "PAGES", "PLAY AND SAVE", "NAVIGATE", "KNOBS",
                                     "LAYER KEY", "R36"};
static pick_t mpicks[96];
static int n_mpicks, pk_cur, pk_first;
static void picks_build(int midi, int cc, int p, int ly)
{
    static const uint8_t PGB[8] = {B_HOME, B_FX, B_ARP, B_SEQ, B_EDIT, B_ENV, B_LFO, B_GLO};
    static const uint8_t ENS[3] = {EN_SELECT, EN_PRESET, EN_ALGO};
    int i, d;
    n_mpicks = 0;
#define PK(g, k, a_, d_, s_) (mpicks[n_mpicks++] = (pick_t){(act_t){k, a_, d_, s_}, g})
    PK(0, AK_NONE, 0, 0, 0);
    for (i = 0; i < 16; i++)
        PK(1, AK_KEY, WHITE_K[i], 0, 0);
    for (i = 0; i < 11; i++)
        PK(2, AK_KEY, BLACK_K[i], 0, 0);
    for (i = 0; i < 8; i++)
        PK(3, AK_BTN, PGB[i], 0, 0);
    PK(4, AK_BTN, B_PLAY, 0, 0);
    PK(4, AK_BTN, B_REC, 0, 0);
    PK(4, AK_BTN, B_SEL, 0, 0);
    PK(4, AK_PULSE, B_SEL, 0, 0);        /* tap tempo */
    PK(4, AK_BTN, B_SAVE, 0, 0);
    PK(4, AK_BTN, B_SAVE, 0, 1);         /* undo / redo */
    PK(4, AK_BTN, B_FX, 0, 1);           /* the FX slot on / off */
    PK(4, AK_BTN, B_OCTDN, 0, 0);
    PK(4, AK_BTN, B_OCTUP, 0, 0);
    for (i = 0; i < 3; i++)
        for (d = -1; d <= 1; d += 2)
            PK(5, AK_ENC, ENS[i], (int8_t)d, 0);
    PK(5, AK_ENC, EN_PRESET, -1, 1);     /* the pattern */
    PK(5, AK_ENC, EN_PRESET, 1, 1);
    for (i = 0; i < 4; i++) {
        if (cc)
            PK(6, AK_ENC, (uint8_t)(EN_K1 + i), 0, 0);
        PK(6, AK_ENC, (uint8_t)(EN_K1 + i), -1, 0);
        PK(6, AK_ENC, (uint8_t)(EN_K1 + i), 1, 0);
    }
    if (!midi && (p == P_L1 || p == P_R1) && ly <= LY_PADS2)
        PK(7, AK_MOD, (uint8_t)(p == P_L1 ? 1 : 2), 0, 0);
    PK(8, AK_MENU, 0, 0, 0);
#undef PK
}
static void pick_label(act_t a, char *t, size_t n)
{
    act_plain = 1;
    if (a.k == AK_NONE)
        snprintf(t, n, "NOTHING");
    else if (a.k == AK_MOD)
        snprintf(t, n, a.a == 1 ? "HOLD: THE PADS LAYERS" : "HOLD: SLICES 9-16");
    else if (a.k == AK_ENC && a.a >= EN_K1 && a.d)
        snprintf(t, n, "K%d TURN %s", a.a - EN_K1 + 1, a.d < 0 ? "DOWN" : "UP");
    else
        act_label(a, t, n);
    act_plain = 0;
}

/* --------------------------------------------------------------------------------------------- the rules --- */
static act_t *mp_slot(int ly, int p) { return ly == MP_TAPS ? &tap_act[p == P_SELECT] : &map[ly][p]; }
static int mp_nrows(void) { return mp_kind ? n_mm + 1 : mp_ly == MP_TAPS ? 2 : 14; }
static int mp_btn(int row) { return mp_ly == MP_TAPS ? (row ? P_SELECT : P_START) : MP_BTNS[row]; }
static int mp_held_here(int ly, int p)   /* held to be in this layer: it can't be pressed in it */
{
    return (ly == LY_HI && p == P_R1) || (ly == LY_PADS && p == P_L1) || (ly == LY_PADS2 && (p == P_L1 || p == P_R1));
}
static uint32_t mp_reach(act_t (*m)[NP])  /* the layers that can be reached with this map (bit per LY_) */
{
    uint32_t r = 1u << LY_PLAY | 1u << LY_SELECT | 1u << LY_START;
    if (m[LY_PLAY][P_R1].k == AK_MOD)
        r |= 1u << LY_HI;
    if (m[LY_PLAY][P_L1].k == AK_MOD)
        r |= 1u << LY_PADS;
    if (((r >> LY_PADS & 1u) && m[LY_PADS][P_R1].k == AK_MOD) || ((r >> LY_HI & 1u) && m[LY_HI][P_L1].k == AK_MOD))
        r |= 1u << LY_PADS2;
    return r;
}
static void mp_lost(uint32_t before, uint32_t after, char *t, size_t n)   /* the layers a change switches off */
{
    int l;
    t[0] = 0;
    for (l = 0; l < NLY; l++)
        if ((before >> l & 1u) && !(after >> l & 1u))
            snprintf(t + strlen(t), n - strlen(t), "%s%s", t[0] ? ", " : "", MP_TAB[l]);
}
static void mp_do_assign(void)           /* mp_new onto the row's button (swapping with mp_other) */
{
    int p = mp_btn(mp_row);
    act_t *s = mp_slot(mp_ly, p), cur = *s;
    if (mp_other >= 0) {
        act_t *o = mp_slot(mp_ly, mp_other);
        *o = cur.k == AK_MOD ? (act_t){AK_NONE, 0, 0, 0} : cur;   /* (a layer key only on L1 / R1) */
    }
    *s = mp_new;
    map_save();
    release_all();
}
static void mp_ask(int what, const char *a, const char *b, const char *c)
{
    mp_ask_what = what;
    snprintf(mp_ask_t[0], sizeof mp_ask_t[0], "%s", a);
    snprintf(mp_ask_t[1], sizeof mp_ask_t[1], "%s", b);
    snprintf(mp_ask_t[2], sizeof mp_ask_t[2], "%s", c);
    mp_mode = MPM_ASK;
}
static void mp_assign(act_t n)           /* a button's new action: done, or asked about first */
{
    int p = mp_btn(mp_row), o, nb = mp_ly == MP_TAPS ? 2 : 14, i;
    act_t *s = mp_slot(mp_ly, p), cur = *s;
    static act_t sim[NLY][NP];
    char l1[120] = "", l2[120] = "", nm[40], cn[40], lost[96];
    uint32_t before, after;
    mp_mode = MPM_LIST;
    if (act_eq(n, cur))
        return;
    mp_new = n;
    mp_other = -1;
    for (i = 0; n.k != AK_NONE && i < nb; i++) {
        o = mp_ly == MP_TAPS ? (i ? P_SELECT : P_START) : MP_BTNS[i];
        if (o != p && !mp_held_here(mp_ly, o) && act_eq(*mp_slot(mp_ly, o), n))
            mp_other = o;
    }
    memcpy(sim, map, sizeof sim);
    before = mp_reach(sim);
    if (mp_ly != MP_TAPS) {
        if (mp_other >= 0)
            sim[mp_ly][mp_other] = cur.k == AK_MOD ? (act_t){AK_NONE, 0, 0, 0} : cur;
        sim[mp_ly][p] = n;
    }
    after = mp_reach(sim);
    mp_lost(before, after, lost, sizeof lost);
    if (mp_other < 0 && !lost[0]) {
        mp_do_assign();
        return;
    }
    pick_label(n, nm, sizeof nm);
    pick_label(cur, cn, sizeof cn);
    if (mp_other >= 0)
        snprintf(l1, sizeof l1, "%s IS ALREADY ON %s: SWAP THEM? (%s GETS %s)", nm, P_NAME[mp_other], P_NAME[mp_other],
                 cur.k == AK_MOD ? "NOTHING" : cn);
    if (lost[0])
        snprintf(l2, sizeof l2, "THESE LAYERS GO OFF (NO KEY OPENS THEM): %s", lost);
    mp_ask(1, mp_other >= 0 ? "SWAP?" : "SWITCH LAYERS OFF?", l1[0] ? l1 : l2, l1[0] ? l2 : "");
}

/* ----------------------------------------------------------------------------------------- MIDI's side --- */
static int mp_learning(void) { return ui_mode == 1 && mn_page == MN_MAP && mp_kind == 1 && mp_mode == MPM_LEARN; }
static int mm_find(int type, int ch, int num)
{
    int i;
    for (i = 0; i < n_mm; i++)
        if (mm[i].type == type && mm[i].ch == ch && mm[i].num == num)
            return i;
    return -1;
}
static void mm_text(int type, int ch, int num, char *t, size_t n)
{
    static const char *const NN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    if (type == MM_NOTE)
        snprintf(t, n, "NOTE %d (%s%d)  CH %d", num, NN[num % 12], num / 12 - 1, ch + 1);
    else
        snprintf(t, n, "CC %d  CH %d", num, ch + 1);
}
static void mm_delete(int i)
{
    if (i < 0 || i >= n_mm)
        return;
    if (mm[i].held)
        act_up(mm[i].a);
    memmove(&mm[i], &mm[i + 1], (size_t)(n_mm - i - 1) * sizeof mm[0]);
    n_mm--;
}
static void mp_pick_open(act_t cur, int cc, int p, int ly)
{
    int i;
    picks_build(mp_kind, cc, p, ly);
    pk_cur = 0;
    for (i = 0; i < n_mpicks; i++)
        if (act_eq(mpicks[i].a, cur))
            pk_cur = i;
    pk_first = pk_cur - 4 > 0 ? pk_cur - 4 : 0;
    mp_mode = MPM_PICK;
}
static void mp_learned(int type, int ch, int num)   /* the controller said something while the page listened */
{
    int had = mm_find(type, ch, num);
    char t[48], a[48], q[120];
    mp_lt = type, mp_lc = ch, mp_ln = num;
    if (had >= 0 && had != mp_learn_row - 1) {
        mm_text(type, ch, num, t, sizeof t);
        pick_label(mm[had].a, a, sizeof a);
        snprintf(q, sizeof q, "%s ALREADY DOES %s", t, a);
        mp_ask(6, "REPLACE IT?", q, "A: TAKE IT FOR THIS ONE (THE OLD ONE GOES)   B: KEEP THE OLD ONE");
        return;
    }
    if (mp_learn_row > 0) {              /* relearn: the row keeps its action, gets this message */
        mmap_t *m = &mm[mp_learn_row - 1];
        if (m->held)
            act_up(m->a);
        m->type = (uint8_t)type, m->ch = (uint8_t)ch, m->num = (uint8_t)num, m->held = 0, m->last = -1;
        if (type == MM_NOTE && m->a.k == AK_ENC && !m->a.d)
            m->a.d = 1;                  /* (a note can't follow: it turns up) */
        map_save();
        mp_mode = MPM_LIST;
        return;
    }
    mp_pick_open((act_t){AK_NONE, 0, 0, 0}, type == MM_CC, -1, 0);
}
static void mp_midi_pick(act_t a)        /* the action picked for MIDI */
{
    int r = mp_row - 1;
    mp_mode = MPM_LIST;
    if (mp_learn_row == 0) {             /* a new one */
        int had = mm_find(mp_lt, mp_lc, mp_ln);
        if (a.k == AK_NONE)
            return;
        if (had >= 0)
            mm_delete(had);
        if (n_mm >= NMM) {
            toast("NO ROOM: %d MIDI MAPPINGS AT MOST", NMM);
            return;
        }
        mm[n_mm] = (mmap_t){(uint8_t)mp_lt, (uint8_t)mp_lc, (uint8_t)mp_ln, a, 0, -1};
        mp_row = ++n_mm;
    } else if (r >= 0 && r < n_mm) {
        if (mm[r].held)
            act_up(mm[r].a);
        mm[r].held = 0;
        if (a.k == AK_NONE)
            mm_delete(r);
        else
            mm[r].a = a;
    }
    map_save();
}

/* -------------------------------------------------------------------------------------------- the buttons --- */
static void mp_open(int kind)
{
    mp_kind = kind;
    mp_mode = MPM_LIST;
    mp_ly = mp_row = mp_top = 0;
    mn_page = MN_MAP;
}
static void mp_press(int p)
{
    int n = mp_nrows();
    if (mp_mode == MPM_LEARN) {
        if (p == P_B)
            mp_mode = MPM_LIST;
        return;
    }
    if (mp_mode == MPM_ASK) {
        if (p == P_A) {
            mp_mode = MPM_LIST;
            switch (mp_ask_what) {
            case 1: mp_do_assign(); break;
            case 2: mp_do_assign(); break;
            case 3: {
                act_t keep[NLY][NP], tk[2];
                memcpy(keep, map, sizeof keep);
                memcpy(tk, tap_act, sizeof tk);
                map_defaults();
                if (mp_ly == MP_TAPS)
                    memcpy(map, keep, sizeof keep);
                else {
                    memcpy(tap_act, tk, sizeof tk);
                    for (int l = 0; l < NLY; l++)
                        if (l != mp_ly)
                            memcpy(map[l], keep[l], sizeof map[l]);
                }
                map_save();
                release_all();
                break;
            }
            case 4: map_defaults(); n_mm = 0; map_save(); release_all(); mp_row = 0; break;
            case 5: mm_delete(mp_row - 1); map_save(); if (mp_row > n_mm) mp_row = n_mm; break;
            case 6: mp_learn_row = 0; mp_pick_open((act_t){AK_NONE, 0, 0, 0}, mp_lt == MM_CC, -1, 0); break;
            }
        } else if (p == P_B)
            mp_mode = MPM_LIST;
        return;
    }
    if (mp_mode == MPM_PICK) {
        int g;
        switch (p) {
        case P_UP: pk_cur = (pk_cur + n_mpicks - 1) % n_mpicks; break;
        case P_DOWN: pk_cur = (pk_cur + 1) % n_mpicks; break;
        case P_LEFT: case P_L1:      /* the group before */
            g = mpicks[pk_cur].grp;
            while (pk_cur > 0 && mpicks[pk_cur].grp == g)
                pk_cur--;
            g = mpicks[pk_cur].grp;
            while (pk_cur > 0 && mpicks[pk_cur - 1].grp == g)
                pk_cur--;
            break;
        case P_RIGHT: case P_R1:     /* the next group */
            g = mpicks[pk_cur].grp;
            while (pk_cur < n_mpicks - 1 && mpicks[pk_cur].grp == g)
                pk_cur++;
            break;
        case P_A:
            if (mp_kind)
                mp_midi_pick(mpicks[pk_cur].a);
            else
                mp_assign(mpicks[pk_cur].a);
            break;
        case P_B: mp_mode = MPM_LIST; break;
        }
        return;
    }
    switch (p) {
    case P_UP: mp_row = (mp_row + n - 1) % n; break;
    case P_DOWN: mp_row = (mp_row + 1) % n; break;
    case P_L1: case P_LEFT: case P_R1: case P_RIGHT:
        if (!mp_kind) {
            int d = p == P_L1 || p == P_LEFT ? -1 : 1;
            mp_ly = (mp_ly + d + NLY + 1) % (NLY + 1);
            if (mp_row >= mp_nrows())
                mp_row = 0;
        }
        break;
    case P_A:
        if (mp_kind) {
            if (mp_row == 0) {
                mp_learn_row = 0;
                mp_mode = MPM_LEARN;
            } else
                mp_pick_open(mm[mp_row - 1].a, mm[mp_row - 1].type == MM_CC, -1, 0), mp_learn_row = mp_row;
        } else {
            int b = mp_btn(mp_row);
            if (mp_ly != MP_TAPS && mp_held_here(mp_ly, b))
                toast("%s IS HELD TO OPEN THIS LAYER", P_NAME[b]);
            else
                mp_pick_open(*mp_slot(mp_ly, b), 0, b, mp_ly);
        }
        break;
    case P_X:
        if (mp_kind) {
            if (mp_row > 0) {
                char t[48];
                mm_text(mm[mp_row - 1].type, mm[mp_row - 1].ch, mm[mp_row - 1].num, t, sizeof t);
                mp_ask(5, "DELETE IT?", t, "IT GOES BACK TO THE FM-1'S MIDI MAP");
            }
        } else if (!(mp_ly != MP_TAPS && mp_held_here(mp_ly, mp_btn(mp_row))))
            mp_assign((act_t){AK_NONE, 0, 0, 0});
        break;
    case P_Y:
        if (mp_kind) {
            if (mp_row > 0)
                mp_learn_row = mp_row, mp_mode = MPM_LEARN;
        } else
            mp_ask(3, "THIS LAYER'S DEFAULTS?", MP_TAB[mp_ly], "ITS BUTTONS GO BACK AS THEY CAME");
        break;
    case P_START:
        mp_ask(4, "EVERYTHING BACK TO THE DEFAULTS?", "ALL THE LAYERS, THE TAPS AND THE MIDI MAPPINGS",
               "MAPPING.CONF IS WRITTEN AGAIN");
        break;
    case P_B: case P_SELECT:
        mn_page = MN_MAIN;
        mn_sel = mp_kind ? MI_MIDIMAP : MI_PADMAP;
        break;
    }
}

/* ------------------------------------------------------------------------------------------------ drawing --- */
static void mp_bar(int y, const char *title, const char *help)
{
    fill(0, y, g_w, UY(36), COL_HI);
    text(1, FS(19), UX(14), y + (UY(36) - font_of(1, FS(19))->h) / 2, title, COL_BG, 0);
    text_fit(1, FS(14), g_w - UX(14), y + (UY(36) - font_of(1, FS(14))->h) / 2, g_w - UX(230), help, COL_BG, 2);
}
static void mp_draw_pick(int x, int y, int w, int h)
{
    int rh = UY(40), rows, i, k, lastg = -1;
    char t[64];
    fill(x, y, w, h, mixc(COL_BG, COL_BLOCK, 0.9f));
    frame(x, y, w, h, UX(2) > 1 ? UX(2) : 2, COL_HI);
    text(1, FS(16), x + UX(12), y + UY(8), "PICK AN ACTION", COL_HI, 0);
    text(0, FS(13), x + w - UX(12), y + UY(10), "UP / DOWN   LEFT / RIGHT: GROUPS   A PICK   B CANCEL", COL_GRAY, 2);
    y += UY(34);
    h -= UY(40);
    rows = h / rh;
    if (pk_cur < pk_first)
        pk_first = pk_cur;
    if (pk_cur >= pk_first + rows)
        pk_first = pk_cur - rows + 1;
    for (i = 0; i < rows && pk_first + i < n_mpicks; i++) {
        int ry = y + i * rh;
        k = pk_first + i;
        if (k == pk_cur)
            fill(x + UX(6), ry, w - UX(12), rh - UY(2), COL_HI);
        if (mpicks[k].grp != lastg)
            text(1, FS(12), x + UX(16), ry + (rh - font_of(1, FS(12))->h) / 2, PK_GRP[mpicks[k].grp],
                 k == pk_cur ? COL_BG : COL_AMB, 0);
        lastg = mpicks[k].grp;
        pick_label(mpicks[k].a, t, sizeof t);
        text_fit(1, FS(18), x + UX(170), ry + (rh - font_of(1, FS(18))->h) / 2, w - UX(190), t,
                 k == pk_cur ? COL_BG : COL_WHITE, 0);
    }
}
static void mp_draw_ask(int y)
{
    int x = UX(40), w = g_w - UX(80), h = UY(210);
    fill(x, y, w, h, mixc(COL_BG, COL_BLOCK, 0.9f));
    frame(x, y, w, h, UX(2) > 1 ? UX(2) : 2, COL_HI);
    text_fit(1, FS(24), g_w / 2, y + UY(20), w - UX(30), mp_ask_t[0], COL_WHITE, 1);
    text_fit(0, FS(16), g_w / 2, y + UY(70), w - UX(30), mp_ask_t[1], COL_GRAY, 1);
    text_fit(0, FS(16), g_w / 2, y + UY(98), w - UX(30), mp_ask_t[2], COL_AMB, 1);
    text(1, FS(20), g_w / 2, y + UY(150), "A  YES        B  NO", COL_HI, 1);
}
static void mp_draw(void)
{
    int y = UY(60), x0 = UX(12), w = g_w - UX(24), i;
    char t[96], a[64];
    if (!mp_kind) {                      /* ---- BUTTON MAPPING ---- */
        uint32_t reach = mp_reach(map);
        int tw = w / (NLY + 1), rh = UY(50), cw = w / 2, rows = mp_ly == MP_TAPS ? 2 : 7;
        mp_bar(y, "BUTTON MAPPING", "L1 / R1 LAYER   A CHANGE   X CLEAR   Y LAYER DEFAULTS   START ALL   B BACK");
        y += UY(44);
        for (i = 0; i <= NLY; i++) {     /* the layers */
            int on = i == mp_ly, off = i < NLY && !(reach >> i & 1u);
            fill(x0 + i * tw, y, tw - UX(4), UY(34), on ? COL_HI : COL_BLOCK);
            text_fit(1, FS(14), x0 + i * tw + (tw - UX(4)) / 2, y + (UY(34) - font_of(1, FS(14))->h) / 2, tw - UX(10),
                     off ? "OFF" : MP_TAB[i], on ? COL_BG : off ? COL_DIM : COL_WHITE, 1);
        }
        y += UY(42);
        text_fit(1, FS(16), x0, y, w, mp_ly == MP_TAPS ? "A QUICK PRESS OF START OR SELECT (HOLD THEM: THEIR LAYERS)"
                 : LY_TITLE[mp_ly], COL_HI, 0);
        if (mp_ly < NLY && !(reach >> mp_ly & 1u))
            text(1, FS(14), x0 + w, y + UY(2), "OFF: NO BUTTON OPENS IT", COL_WARN, 2);
        y += UY(30);
        for (i = 0; i < mp_nrows(); i++) {
            int b = mp_btn(i), col = mp_ly == MP_TAPS ? 0 : i / rows, r = mp_ly == MP_TAPS ? i : i % rows;
            int rx = x0 + col * cw, ry = y + r * (rh + UY(4)), sel = i == mp_row && mp_mode != MPM_PICK;
            int lock = mp_ly != MP_TAPS && mp_held_here(mp_ly, b);
            act_t ac = *mp_slot(mp_ly, b);
            fill(rx, ry, cw - UX(8), rh, sel ? COL_HI : i == mp_row ? mixc(COL_BG, COL_HI, 0.3f) : COL_BLOCK);
            r_glyph(rx + UX(10), ry + (rh - UY(30)) / 2, glyph_of_p(b), UY(30), 0);
            if (lock)
                snprintf(a, sizeof a, "HELD: OPENS THIS LAYER");
            else
                pick_label(ac, a, sizeof a);
            text_fit(1, FS(18), rx + UX(96), ry + (rh - font_of(1, FS(18))->h) / 2, cw - UX(112), a,
                     sel ? COL_BG : lock || ac.k == AK_NONE ? COL_DIM : COL_WHITE, 0);
        }
        y += rows * (rh + UY(4)) + UY(10);
        fill(x0, y, w, 1, COL_LINE);
        text_fit(0, FS(15), x0, y + UY(10), w, "SELECT + START: THE R36 MENU, ALWAYS.   STICKS: K1-K4 (HOLD SELECT: "
                 "THE LEFT ONE IS THE VOLUME).", COL_GRAY, 0);
        text_fit(0, FS(15), x0, y + UY(34), w, "ONE ACTION ONCE A LAYER: TAKING ONE THAT IS ON ANOTHER BUTTON SWAPS THEM.",
                 COL_GRAY, 0);
        if (mp_mode == MPM_PICK)
            mp_draw_pick(UX(100), UY(150), g_w - UX(140), UY(500));
    } else {                             /* ---- MIDI MAPPING ---- */
        int rh = UY(54), rows, top;
        mp_bar(y, "MIDI MAPPING", "A LEARN / CHANGE   X DELETE   Y LEARN AGAIN   START ALL DEFAULTS   B BACK");
        y += UY(46);
        snprintf(t, sizeof t, "CONTROLLER:  %s", midi_fd >= 0 ? midi_name : "NONE  (PLUG ONE IN: IT IS FOUND BY ITSELF)");
        text_fit(1, FS(17), x0, y, w * 60 / 100, t, midi_fd >= 0 ? COL_WHITE : COL_GRAY, 0);
        if (midi_last_t) {
            int ty = midi_last[0] >> 4;
            if (ty == 9 || ty == 8)
                mm_text(MM_NOTE, midi_last[0] & 15, midi_last[1], a, sizeof a);
            else if (ty == 11)
                mm_text(MM_CC, midi_last[0] & 15, midi_last[1], a, sizeof a);
            else
                snprintf(a, sizeof a, "%02X %02X %02X", midi_last[0], midi_last[1], midi_last[2]);
            snprintf(t, sizeof t, "IN: %s = %d", a, midi_last[2]);
            text_fit(1, FS(15), x0 + w, y + UY(2), w * 40 / 100, t,
                     SDL_GetTicks() - midi_last_t < 300u ? COL_HI : COL_GRAY, 2);
        }
        y += UY(32);
        rows = (UY(640) - y) / (rh + UY(4));
        if (mp_row < mp_top)
            mp_top = mp_row;
        if (mp_row >= mp_top + rows)
            mp_top = mp_row - rows + 1;
        top = mp_top;
        for (i = 0; i < rows && top + i < mp_nrows(); i++) {
            int k = top + i, ry = y + i * (rh + UY(4)), sel = k == mp_row;
            fill(x0, ry, w, rh, sel ? COL_HI : COL_BLOCK);
            if (k == 0) {
                text(1, FS(19), x0 + UX(14), ry + (rh - font_of(1, FS(19))->h) / 2, "+  LEARN A NEW ONE", sel ? COL_BG : COL_HI, 0);
                text(0, FS(14), x0 + w - UX(14), ry + (rh - font_of(0, FS(14))->h) / 2,
                     n_mm ? "" : "NOTHING LEARNT YET: ALL OF IT GOES TO THE FM-1'S MAP", sel ? COL_BG : COL_GRAY, 2);
                continue;
            }
            {
                const mmap_t *m = &mm[k - 1];
                const char *own = choppah_midi(m->type, m->num);
                mm_text(m->type, m->ch, m->num, t, sizeof t);
                text_fit(1, FS(18), x0 + UX(14), ry + UY(6), w / 2 - UX(20), t, sel ? COL_BG : COL_WHITE, 0);
                if (own[0]) {
                    snprintf(t, sizeof t, "INSTEAD OF THE FM-1'S %s", own);
                    text_fit(0, FS(13), x0 + UX(14), ry + rh - font_of(0, FS(13))->h - UY(5), w / 2 - UX(20), t,
                             sel ? COL_BG : COL_DIM, 0);
                }
                pick_label(m->a, a, sizeof a);
                text_fit(1, FS(19), x0 + w - UX(14), ry + (rh - font_of(1, FS(19))->h) / 2, w / 2 - UX(20), a,
                         sel ? COL_BG : COL_AMB, 2);
            }
        }
        y = UY(648);
        fill(x0, y, w, 1, COL_LINE);
        text_fit(0, FS(14), x0, y + UY(10), w, "NOT LEARNT HERE: FM-1'S BUILT-IN MAP (GLOBAL > MIDI): SLICES ON NOTES 48-63, "
                 "PADS 64-74, K1-K4 ON CC 20-23, THE CLOCK", COL_GRAY, 0);
        text_fit(0, FS(14), x0, y + UY(32), w, "ONE MESSAGE, ONE ACTION: LEARNING ONE THAT IS USED ASKS FIRST.", COL_GRAY, 0);
        if (mp_mode == MPM_LEARN) {
            int bx = UX(60), by = UY(230), bw = g_w - UX(120), bh = UY(200);
            fill(bx, by, bw, bh, mixc(COL_BG, COL_BLOCK, 0.9f));
            frame(bx, by, bw, bh, UX(2) > 1 ? UX(2) : 2, COL_HI);
            text(1, FS(30), g_w / 2, by + UY(30), "LISTENING...", (SDL_GetTicks() / 400u) & 1u ? COL_HI : COL_WHITE, 1);
            text_fit(0, FS(17), g_w / 2, by + UY(90), bw - UX(30), mp_learn_row ? "PLAY THE NOTE OR MOVE THE KNOB IT SHOULD BE"
                     : "PLAY A NOTE OR MOVE A KNOB ON THE CONTROLLER", COL_GRAY, 1);
            text(1, FS(17), g_w / 2, by + UY(140), "B  CANCEL", COL_HI, 1);
        }
        if (mp_mode == MPM_PICK)
            mp_draw_pick(UX(100), UY(150), g_w - UX(140), UY(500));
    }
    if (mp_mode == MPM_ASK)
        mp_draw_ask(UY(250));
}
