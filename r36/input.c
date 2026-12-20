/* SPDX-License-Identifier: MPL-2.0 */
/* CHOPPAH R36: the gamepad in layers, played as CHOPPAH's keys, buttons and knobs (part of main.c's unity build).
 *
 * Three gestures, no clashes:
 *   - slices and pads sound on the press, at once (no button that plays ever waits to see if it is a hold);
 *   - START and SELECT are the only tap-or-hold buttons: held they switch the layer at once, let go quickly with
 *     nothing else pressed they do their tap (START: REC, SELECT: walk to the next item);
 *   - L2 is SEL in every layer, so every SEL combination of CHOPPAH's works with any of them; the sticks are always
 *     K1-K4 (but the left one is the VOLUME while SELECT is held). SELECT + START together: the R36 menu.
 *
 *   PLAY (nothing held)  D-pad L U R D slices 1-4, Y X A B 5-8; hold R1: 9-16; hold L1: pads 1-8 (L1 + R1: 9-11)
 *                        L2 SEL  R2 PLAY / STOP  L3 / R3 break - / +  START tap: REC  SELECT tap: next item
 *   SELECT held (PAGES)  Y HOME  X FX  A ARP  B SEQ  UP EDIT  LEFT TAP  RIGHT MIXER  DOWN GLOBAL  L1 OCT-  R1 OCT+
 *   START held (NAV)     UP / DOWN walk  LEFT / RIGHT preset - / +  Y tap tempo  X SAVE  A UNDO / REDO
 *                        B FX slot on / off (SEL + FX)  L3 / R3 pattern - / +
 * Each button keeps what it did when it went down until it comes up. mapping.conf can move any of it. */

enum { P_A, P_B, P_X, P_Y, P_L1, P_R1, P_L2, P_R2, P_L3, P_R3, P_SELECT, P_START, P_UP, P_DOWN, P_LEFT, P_RIGHT, NP };
static const char *const P_NAME[NP] = {"A", "B", "X", "Y", "L1", "R1", "L2", "R2", "L3", "R3", "SELECT", "START",
                                       "UP", "DOWN", "LEFT", "RIGHT"};
/* what a button does: a key (0..26), a button (B_*) held as long as it is, a button pulsed (a quick press),
 * an encoder step (EN_*, d -1 / +1), a modifier of this shell's (1 the pads, 2 slices 9-16), the R36 menu.
 * sel: SEL is held with it (CHOPPAH's SEL combinations: UNDO is SEL + SAVE, the pattern SEL + PRESETS) */
enum { AK_NONE, AK_KEY, AK_BTN, AK_ENC, AK_MOD, AK_MENU, AK_PULSE };
typedef struct {
    uint8_t k, a;
    int8_t d;
    uint8_t sel;
} act_t;
enum { LY_PLAY, LY_HI, LY_PADS, LY_PADS2, LY_SELECT, LY_START, NLY };
static const char *const LY_NAME[NLY] = {"PLAY", "HI", "PADS", "PADS2", "SELECT", "START"};
static const char *const LY_TITLE[NLY] = {"PLAY", "HOLD R1: SLICES 9-16", "HOLD L1: PADS", "HOLD L1 + R1: PADS 9-11",
                                          "HOLD SELECT: PAGES  (AGAIN: THE NEXT PART)", "HOLD START: NAVIGATE"};
static act_t map[NLY][NP];
static act_t tap_act[2];                 /* the taps: START's, SELECT's */
static int map_stick_master = 1;         /* SELECT layer: the left stick is the volume */

#define WK(i) ((act_t){AK_KEY, WHITE_K[i], 0, 0})
#define BK(i) ((act_t){AK_KEY, BLACK_K[i], 0, 0})
#define BT(b) ((act_t){AK_BTN, b, 0, 0})
#define EN(e, d) ((act_t){AK_ENC, e, d, 0})
static void map_defaults(void)
{
    static const uint8_t ORDER[8] = {P_LEFT, P_UP, P_RIGHT, P_DOWN, P_Y, P_X, P_A, P_B};
    int i, l;
    memset(map, 0, sizeof map);
    for (i = 0; i < 8; i++) {
        map[LY_PLAY][ORDER[i]] = WK(i);
        map[LY_HI][ORDER[i]] = WK(i + 8);
        map[LY_PADS][ORDER[i]] = BK(i);
        if (i < 3)
            map[LY_PADS2][ORDER[i]] = BK(i + 8);
    }
    for (l = LY_PLAY; l <= LY_PADS2; l++) {
        map[l][P_R2] = BT(B_PLAY);
        map[l][P_L3] = EN(EN_ALGO, -1);
        map[l][P_R3] = EN(EN_ALGO, 1);
        map[l][P_L1] = (act_t){AK_MOD, 1, 0, 0};
        map[l][P_R1] = (act_t){AK_MOD, 2, 0, 0};
    }
    for (l = 0; l < NLY; l++)
        map[l][P_L2] = BT(B_SEL);         /* SEL everywhere */
    map[LY_SELECT][P_Y] = BT(B_HOME);
    map[LY_SELECT][P_X] = BT(B_FX);
    map[LY_SELECT][P_A] = BT(B_ARP);
    map[LY_SELECT][P_B] = BT(B_SEQ);
    map[LY_SELECT][P_UP] = BT(B_EDIT);
    map[LY_SELECT][P_LEFT] = BT(B_ENV);   /* (TAP) */
    map[LY_SELECT][P_RIGHT] = BT(B_LFO);  /* (MIXER) */
    map[LY_SELECT][P_DOWN] = BT(B_GLO);
    map[LY_SELECT][P_L1] = BT(B_OCTDN);
    map[LY_SELECT][P_R1] = BT(B_OCTUP);
    map[LY_START][P_UP] = EN(EN_SELECT, -1);
    map[LY_START][P_DOWN] = EN(EN_SELECT, 1);
    map[LY_START][P_LEFT] = EN(EN_PRESET, -1);
    map[LY_START][P_RIGHT] = EN(EN_PRESET, 1);
    map[LY_START][P_Y] = (act_t){AK_PULSE, B_SEL, 0, 0};       /* SEL alone, quickly: CHOPPAH's tap tempo */
    map[LY_START][P_X] = BT(B_SAVE);
    map[LY_START][P_A] = (act_t){AK_BTN, B_SAVE, 0, 1};        /* SEL + SAVE: undo / redo */
    map[LY_START][P_B] = (act_t){AK_BTN, B_FX, 0, 1};          /* SEL + FX: the FX slot on / off */
    map[LY_START][P_L3] = (act_t){AK_ENC, EN_PRESET, -1, 1};   /* SEL + PRESETS: the pattern */
    map[LY_START][P_R3] = (act_t){AK_ENC, EN_PRESET, 1, 1};
    tap_act[0] = (act_t){AK_PULSE, B_REC, 0, 0};
    tap_act[1] = (act_t){AK_ENC, EN_SELECT, 1, 0};
}

/* what an action does, in words (the cheat sheet, the mapping page: act_plain, not the page's own words) */
static int act_plain;
static void act_label(act_t a, char *t, size_t n)
{
    static const char *const BL[NB] = {"FX", "SEL", "TAP PAGE", "MIXER", "EDIT", "GLOBAL", "HOME", "SAVE", "ARP",
                                       "SEQ", "PLAY / STOP", "REC", "OCT -", "OCT +"};
    int i;
    t[0] = 0;
    switch (a.k) {
    case AK_KEY:
        for (i = 0; i < 16; i++)       /* (what the white keys are on this page) */
            if (WHITE_K[i] == a.a)
                snprintf(t, n, act_plain ? "SLICE %d" : ui.page == PG_TAP ? "TAP" : ui.page == PG_SEQ ? "STEP %d" : "SLICE %d", i + 1);
        for (i = 0; i < 11; i++)
            if (BLACK_K[i] == a.a)
                snprintf(t, n, "PAD %s", PAD_NAME[i]);
        break;
    case AK_BTN:
    case AK_PULSE:
        if (a.k == AK_PULSE && a.a == B_SEL)
            snprintf(t, n, "TAP TEMPO");
        else if (a.sel && a.a == B_SAVE)
            snprintf(t, n, "UNDO / REDO");
        else if (a.sel && a.a == B_FX)
            snprintf(t, n, "FX ON / OFF");
        else if (a.k == AK_BTN && a.a == B_ENV)
            snprintf(t, n, act_plain ? "TAP PAGE" : "TAP");
        else
            snprintf(t, n, "%s%s", a.sel ? "SEL + " : "", a.a < NB ? BL[a.a] : "?");
        break;
    case AK_ENC:
        if (a.a == EN_SELECT)
            snprintf(t, n, a.d < 0 ? "WALK UP" : "NEXT ITEM");
        else if (a.a == EN_ALGO)
            snprintf(t, n, "BREAK %s", a.d < 0 ? "-" : "+");
        else if (a.a == EN_PRESET)
            snprintf(t, n, "%s %s", a.sel ? "PATTERN" : "PRESET", a.d < 0 ? "-" : "+");
        else
            snprintf(t, n, a.d ? "K%d %s" : "K%d FOLLOWS THE CC", a.a - EN_K1 + 1, a.d < 0 ? "-" : "+");
        if (a.a == EN_SELECT && a.d > 0 && !a.sel)
            snprintf(t, n, "WALK DOWN");
        break;
    case AK_MOD:
        snprintf(t, n, a.a == 1 ? "HOLD: PADS" : "HOLD: 9-16");
        break;
    case AK_MENU:
        snprintf(t, n, "R36 MENU");
        break;
    }
}

/* MIDI learnt on the MIDI MAPPING page: a note or a CC (on its channel) does an action; what isn't here goes on to
 * CHOPPAH's own MIDI map */
enum { MM_NOTE = 1, MM_CC = 2 };
typedef struct {
    uint8_t type, ch, num;               /* MM_*, channel 0..15, note / CC number */
    act_t a;
    uint8_t held;                        /* (a CC past 64, a note down: its action is down) */
    int16_t last;                        /* (a CC that turns a knob: its last value, -1 none yet) */
} mmap_t;
#define NMM 64
static mmap_t mm[NMM];
static int n_mm;

/* an action from mapping.conf's words (k: the first): KEY w1..w16 / b1..b11, BTN NAME, PULSE NAME, ENC NAME -|+|~
 * (~: a CC's value turns it), MOD 1|2, MENU, NONE */
static act_t act_parse(char w[][32], int k)
{
    act_t a = {AK_NONE, 0, 0, 0};
    int i, n;
    if (!strcasecmp(w[k], "KEY") && (w[k + 1][0] == 'w' || w[k + 1][0] == 'b') && (n = atoi(w[k + 1] + 1)) >= 1 &&
        n <= (w[k + 1][0] == 'w' ? 16 : 11))
        a = (act_t){AK_KEY, w[k + 1][0] == 'w' ? WHITE_K[n - 1] : BLACK_K[n - 1], 0, 0};
    else if (!strcasecmp(w[k], "BTN") || !strcasecmp(w[k], "PULSE")) {
        for (i = 0; i < NB; i++)
            if (!strcasecmp(w[k + 1], BTN_NAME[i]))
                a = (act_t){(uint8_t)(w[k][0] == 'P' || w[k][0] == 'p' ? AK_PULSE : AK_BTN), (uint8_t)i, 0, 0};
    } else if (!strcasecmp(w[k], "ENC")) {
        for (i = 0; i < NE; i++)
            if (!strcasecmp(w[k + 1], ENC_NAME[i]))
                a = (act_t){AK_ENC, (uint8_t)i, (int8_t)(w[k + 2][0] == '-' ? -1 : w[k + 2][0] == '~' ? 0 : 1), 0};
    } else if (!strcasecmp(w[k], "MOD") && (atoi(w[k + 1]) == 1 || atoi(w[k + 1]) == 2))
        a = (act_t){AK_MOD, (uint8_t)atoi(w[k + 1]), 0, 0};
    else if (!strcasecmp(w[k], "MENU"))
        a = (act_t){AK_MENU, 0, 0, 0};
    if (k && a.k != AK_NONE)
        a.sel = 1;
    return a;
}
static void act_conf(act_t a, char *t, size_t n)     /* the other way */
{
    const char *sel = a.sel ? "SEL " : "";
    int i;
    snprintf(t, n, "NONE");
    switch (a.k) {
    case AK_KEY:
        for (i = 0; i < 16; i++)
            if (WHITE_K[i] == a.a)
                snprintf(t, n, "%sKEY w%d", sel, i + 1);
        for (i = 0; i < 11; i++)
            if (BLACK_K[i] == a.a)
                snprintf(t, n, "%sKEY b%d", sel, i + 1);
        break;
    case AK_BTN: case AK_PULSE:
        snprintf(t, n, "%s%s %s", sel, a.k == AK_BTN ? "BTN" : "PULSE", a.a < NB ? BTN_NAME[a.a] : "?");
        break;
    case AK_ENC:
        snprintf(t, n, "%sENC %s %s", sel, a.a < NE ? ENC_NAME[a.a] : "?", a.d < 0 ? "-" : a.d > 0 ? "+" : "~");
        break;
    case AK_MOD: snprintf(t, n, "MOD %d", a.a); break;
    case AK_MENU: snprintf(t, n, "MENU"); break;
    }
}
static int act_eq(act_t a, act_t b) { return a.k == b.k && a.a == b.a && a.d == b.d && a.sel == b.sel; }

/* mapping.conf: "LAYER BUTTON = ACTION" lines; LAYER PLAY HI PADS PADS2 SELECT START, or TAP (BUTTON START / SELECT);
 * "MIDI NOTE|CC CHANNEL NUMBER = ACTION" (channel 1..16); "SEL" before an action: with SEL held. The mapping pages
 * write it whole. */
static void input_conf(void)
{
    char p[1100], line[200];
    FILE *f;
    snprintf(p, sizeof p, "%s/mapping.conf", g_dir);
    if (!(f = fopen(p, "r")))
        return;
    n_mm = 0;
    while (fgets(line, sizeof line, f)) {
        char ly[32], bt[32], w[5][32] = {"", "", "", "", ""};
        int l, b, ch, num;
        act_t *dst;
        if (line[0] == '#')
            continue;
        if (!strncasecmp(line, "MIDI ", 5)) {
            if (sscanf(line + 5, "%31s %d %d = %31s %31s %31s %31s", bt, &ch, &num, w[0], w[1], w[2], w[3]) >= 4 &&
                ch >= 1 && ch <= 16 && num >= 0 && num < 128 && n_mm < NMM &&
                (!strcasecmp(bt, "NOTE") || !strcasecmp(bt, "CC"))) {
                mm[n_mm] = (mmap_t){(uint8_t)((bt[0] | 32) == 'n' ? MM_NOTE : MM_CC), (uint8_t)(ch - 1),
                                    (uint8_t)num, act_parse(w, !strcasecmp(w[0], "SEL")), 0, -1};
                n_mm++;
            }
            continue;
        }
        if (sscanf(line, "%31s %31s = %31s %31s %31s %31s", ly, bt, w[0], w[1], w[2], w[3]) < 3)
            continue;
        for (b = 0; b < NP && strcasecmp(bt, P_NAME[b]); b++)
            ;
        if (b == NP)
            continue;
        if (!strcasecmp(ly, "TAP")) {
            if (b != P_START && b != P_SELECT)
                continue;
            dst = &tap_act[b == P_SELECT];
        } else {
            for (l = 0; l < NLY && strcasecmp(ly, LY_NAME[l]); l++)
                ;
            if (l == NLY)
                continue;
            dst = &map[l][b];
        }
        *dst = act_parse(w, !strcasecmp(w[0], "SEL"));
    }
    fclose(f);
    r36_log("mapping.conf read (%d MIDI)", n_mm);
}
static void map_save(void)
{
    char p[1100], t[64];
    FILE *f;
    int l, b, i;
    snprintf(p, sizeof p, "%s/mapping.conf", g_dir);
    if (!(f = fopen(p, "w"))) {
        r36_log("can't write %s", p);
        return;
    }
    fprintf(f, "# CHOPPAH R36 mapping, written by R36 MENU > BUTTON / MIDI MAPPING (delete this file for the defaults)\n"
               "# LAYER BUTTON = ACTION   layers: PLAY HI (hold R1) PADS (hold L1) PADS2 (both) SELECT START; TAP: a quick\n"
               "# START / SELECT. ACTION: KEY w1-16 | KEY b1-11 | BTN NAME | PULSE NAME | ENC NAME -|+|~ | MOD 1|2 | MENU | NONE,\n"
               "# SEL before it: with SEL held.  MIDI NOTE|CC CHANNEL NUMBER = ACTION\n");
    for (l = 0; l < NLY; l++)
        for (b = 0; b < NP; b++) {
            if (b == P_START || b == P_SELECT)
                continue;
            act_conf(map[l][b], t, sizeof t);
            fprintf(f, "%s %s = %s\n", LY_NAME[l], P_NAME[b], t);
        }
    for (i = 0; i < 2; i++) {
        act_conf(tap_act[i], t, sizeof t);
        fprintf(f, "TAP %s = %s\n", i ? "SELECT" : "START", t);
    }
    for (i = 0; i < n_mm; i++) {
        act_conf(mm[i].a, t, sizeof t);
        fprintf(f, "MIDI %s %d %d = %s\n", mm[i].type == MM_NOTE ? "NOTE" : "CC", mm[i].ch + 1, mm[i].num, t);
    }
    fclose(f);
    r36_log("mapping.conf written");
}

/* ------------------------------------------------------------------------------------------- the pad itself --- */
static int pad_native;                   /* ROCKNIX: the firmware's raw button map (the launcher's CHOPPAH_BTN_*) */
static SDL_Joystick *pad_joy;
static SDL_GameController *pad_gc;
static int pad_idx[64];                  /* native: raw button -> P_* (-1) */
static int pad_axis[4] = {0, 1, 2, 3};
static float pad_inv[4] = {1, 1, 1, 1};
static float pad_dead = 0.16f;
static int pad_is_native(void)
{
    static const char *K[] = {"CHOPPAH_BTN_EAST", "CHOPPAH_BTN_SOUTH", "CHOPPAH_BTN_NORTH", "CHOPPAH_BTN_WEST"};
    const char *p = getenv("CHOPPAH_PAD");
    size_t i;
    if (p && !strcmp(p, "native"))
        return 1;
    if (p && !strcmp(p, "gc"))
        return 0;
    for (i = 0; i < sizeof K / sizeof K[0]; i++)
        if (getenv(K[i]) && *getenv(K[i]))
            return 1;
    return 0;
}
static void pad_open(void)
{
    static const struct {
        const char *env;
        int def, p;
    } M[] = {{"CHOPPAH_BTN_EAST", 1, P_A},   {"CHOPPAH_BTN_SOUTH", 0, P_B},  {"CHOPPAH_BTN_NORTH", 2, P_X},
             {"CHOPPAH_BTN_WEST", 3, P_Y},   {"CHOPPAH_BTN_L1", 4, P_L1},    {"CHOPPAH_BTN_R1", 5, P_R1},
             {"CHOPPAH_BTN_L2", 6, P_L2},    {"CHOPPAH_BTN_R2", 7, P_R2},    {"CHOPPAH_BTN_SELECT", 8, P_SELECT},
             {"CHOPPAH_BTN_START", 9, P_START}, {"CHOPPAH_BTN_L3", 11, P_L3}, {"CHOPPAH_BTN_R3", 12, P_R3},
             {"CHOPPAH_BTN_UP", 13, P_UP},   {"CHOPPAH_BTN_DOWN", 14, P_DOWN}, {"CHOPPAH_BTN_LEFT", 15, P_LEFT},
             {"CHOPPAH_BTN_RIGHT", 16, P_RIGHT}};
    size_t i;
    int k;
    for (k = 0; k < 64; k++)
        pad_idx[k] = -1;
    for (i = 0; i < sizeof M / sizeof M[0]; i++) {
        int v = envi(M[i].env, M[i].def);
        if (v >= 0 && v < 64)
            pad_idx[v] = M[i].p;
    }
    pad_axis[0] = envi("CHOPPAH_AXIS_LX", 0), pad_axis[1] = envi("CHOPPAH_AXIS_LY", 1);
    pad_axis[2] = envi("CHOPPAH_AXIS_RX", 2), pad_axis[3] = envi("CHOPPAH_AXIS_RY", 3);
    pad_inv[0] = envi("CHOPPAH_INVERT_LX", 0) ? -1.f : 1.f, pad_inv[1] = envi("CHOPPAH_INVERT_LY", 0) ? -1.f : 1.f;
    pad_inv[2] = envi("CHOPPAH_INVERT_RX", 0) ? -1.f : 1.f, pad_inv[3] = envi("CHOPPAH_INVERT_RY", 0) ? -1.f : 1.f;
    if (getenv("CHOPPAH_DEADZONE"))
        pad_dead = (float)atof(getenv("CHOPPAH_DEADZONE"));
    if (!pad_native)
        for (k = 0; k < SDL_NumJoysticks() && !pad_gc; k++)
            if (SDL_IsGameController(k))
                pad_gc = SDL_GameControllerOpen(k);
    if (pad_gc)
        r36_log("pad: %s (game controller, by position)", SDL_GameControllerName(pad_gc));
    else if (SDL_NumJoysticks() > 0 && (pad_joy = SDL_JoystickOpen(0)))
        r36_log("pad: %s, %d buttons, %d axes, %d hats (%s)", SDL_JoystickName(pad_joy), SDL_JoystickNumButtons(pad_joy),
                SDL_JoystickNumAxes(pad_joy), SDL_JoystickNumHats(pad_joy), pad_native ? "firmware map" : "default map");
    else
        r36_log("pad: none (keyboard)");
    map_defaults();
    input_conf();
}

/* ----------------------------------------------------------------------------------------------- the state --- */
static uint8_t p_held[NP];               /* physical buttons down */
static act_t p_act[NP];                  /* what each did when it went down */
static uint32_t p_t[NP];                 /* when (ticks): the encoders' repeat */
static float stick[4];                   /* the sticks, -1..1 after the dead zone (y: up +) */
static float stick_ui[4];                /* spring-centred positions drawn in the cheat sheet */
static uint32_t lay_t[2];                /* START / SELECT went down (ticks), 0 up */
static uint8_t lay_used[2];              /* something else used while it was held: no tap on its release */
static int ui_mode;                      /* 0 CHOPPAH, 1 the R36 menu, 2 the sample editor */
static uint8_t highway_full;              /* SELECT (FN) + R2: the Highway without replacing the base UI */
static uint8_t key_ref[32], btn_ref[NB]; /* how many actions hold each key and button */
static uint32_t g_vol_t;                 /* the volume moved: the screen shows it */
static uint8_t p_dirty;                  /* what the cheat sheet shows changed */
static void menu_open(void);
static void menu_press(int p);
static void editor_press(int p);
static void editor_release(int p);
#define LAY_TAP_MS 250u                  /* a START / SELECT tap: up within this, nothing else touched */

/* the timed queue: SEL goes down a moment before what it modifies and comes up a moment after (a combination needs SEL already down); a pulse is a press let go 70 ms later */
typedef struct {
    uint32_t t;
    act_t a;
    uint8_t down;
} qev_t;
static qev_t q[32];
static int qn;
static void q_add(uint32_t t, act_t a, int down)
{
    if (qn < 32)
        q[qn++] = (qev_t){t, a, (uint8_t)down};
}
static void enc_step(int role, int d)
{
    if (role >= 0 && role < NE)
        enc_acc[role] += d;
}
static void raw(act_t a, int down)       /* the key or button itself */
{
    if (a.k == AK_KEY && a.a < 32) {
        if (down)
            key_ref[a.a]++;
        else if (key_ref[a.a])
            key_ref[a.a]--;
    } else if ((a.k == AK_BTN || a.k == AK_PULSE) && a.a < NB) {
        if (down)
            btn_ref[a.a]++;
        else if (btn_ref[a.a])
            btn_ref[a.a]--;
    } else if (a.k == AK_ENC && down)
        enc_step(a.a, a.d);
}
static const act_t SEL_ACT = {AK_BTN, B_SEL, 0, 0};
static void act_down(act_t a)
{
    uint32_t now = SDL_GetTicks();
    act_t b = a;
    b.sel = 0;
    switch (a.k) {
    case AK_MENU:
        menu_open();
        return;
    case AK_MOD:
    case AK_NONE:
        return;
    case AK_PULSE:
        if (a.sel)
            raw(SEL_ACT, 1), q_add(now + 25u, b, 1), q_add(now + 95u, b, 0), q_add(now + 120u, SEL_ACT, 0);
        else
            raw(b, 1), q_add(now + 70u, b, 0);
        return;
    default:
        if (a.sel)
            raw(SEL_ACT, 1), q_add(now + 25u, b, 1);
        else
            raw(b, 1);
    }
}
static void act_up(act_t a)
{
    uint32_t now = SDL_GetTicks();
    act_t b = a;
    b.sel = 0;
    if (a.k == AK_PULSE || a.k == AK_MENU || a.k == AK_MOD || a.k == AK_NONE)
        return;
    if (a.sel)
        q_add(now + 26u, b, 0), q_add(now + 50u, SEL_ACT, 0);   /* (after its down, still queued, has gone) */
    else
        raw(b, 0);
}
static void act_tap(act_t a)             /* a tap's action: pressed and let go */
{
    if (a.k == AK_BTN)
        a.k = AK_PULSE;
    act_down(a);
    if (a.k != AK_PULSE)
        act_up(a);
}

static int layer_now(void)
{
    if (p_held[P_SELECT])
        return LY_SELECT;
    if (p_held[P_START])
        return LY_START;
    if (p_held[P_L1] && p_act[P_L1].k == AK_MOD)
        return p_held[P_R1] && p_act[P_R1].k == AK_MOD ? LY_PADS2 : LY_PADS;
    if (p_held[P_R1] && p_act[P_R1].k == AK_MOD)
        return LY_HI;
    return LY_PLAY;
}
static void press(int p)
{
    int i;
    if (p < 0 || p >= NP || p_held[p])
        return;
    p_held[p] = 1;
    p_t[p] = SDL_GetTicks();
    p_dirty = 1;
    p_act[p] = (act_t){AK_NONE, 0, 0, 0};
    if (ui_mode == 1) {
        menu_press(p);
        return;
    }
    if (ui_mode == 2) {
        editor_press(p);
        return;
    }
    if (p == P_R2 && p_held[P_SELECT] && !ui_mode) {
        /* SELECT is the free FN layer. Keep R2 out of PLAY/STOP when it is
         * pressed with FN: this toggles Highway full-screen instead. */
        highway_full ^= 1u;
        lay_used[1] = 1u;
        p_act[p] = (act_t){AK_NONE, 0, 0, 0};
        say("HIGHWAY", highway_full ? "FULL SCREEN" : "PLAY PANEL");
        return;
    }
    if (highway_full && p_held[P_SELECT] && (p == P_L3 || p == P_R3) && !ui_mode) {
        ed.highway_zoom = (uint8_t)clamp((int32_t)ed.highway_zoom + (p == P_R3 ? 1 : -1), 0, 4);
        lay_used[1] = 1u;
        p_act[p] = (act_t){AK_NONE, 0, 0, 0};
        say_int("HIGHWAY", 128 >> ed.highway_zoom, " BARS");
        return;
    }
    if (p == P_START || p == P_SELECT) {
        int k = p == P_SELECT, o = !k;
        lay_t[k] = SDL_GetTicks() | 1u;
        lay_used[k] = 0;
        if (lay_t[o]) {                  /* the other one held too: the R36 menu */
            lay_used[0] = lay_used[1] = 1;
            menu_open();
        }
        return;
    }
    for (i = 0; i < 2; i++)
        if (lay_t[i])
            lay_used[i] = 1;
    p_act[p] = map[layer_now()][p];
    act_down(p_act[p]);
}
static void release(int p)
{
    if (p < 0 || p >= NP || !p_held[p])
        return;
    p_held[p] = 0;
    p_dirty = 1;
    if (p == P_START || p == P_SELECT) {
        int k = p == P_SELECT;
        if (lay_t[k] && !lay_used[k] && SDL_GetTicks() - lay_t[k] < LAY_TAP_MS && !ui_mode)
            act_tap(tap_act[k]);
        lay_t[k] = 0;
        return;
    }
    if (ui_mode == 2)
        editor_release(p);
    act_up(p_act[p]);
    p_act[p] = (act_t){AK_NONE, 0, 0, 0};
}
static void release_all(void)
{
    int p;
    for (p = 0; p < NP; p++)
        if (p_held[p]) {
            act_up(p_act[p]);
            p_act[p] = (act_t){AK_NONE, 0, 0, 0};
        }
    memset(key_ref, 0, sizeof key_ref);
    memset(btn_ref, 0, sizeof btn_ref);
    qn = 0;
    lay_t[0] = lay_t[1] = 0;
}

/* the sticks: the larger axis of each counts (no diagonal crosstalk). A knob: one step at once as the stick leaves
 * the middle (fine moves: flick it), then a stream that grows with how far it is pushed  */
static float stick_acc[4];
static uint32_t stick_t[4];
static float axis_read(int a)
{
    float v = 0.f, av;
    if (pad_gc) {
        static const SDL_GameControllerAxis AX[4] = {SDL_CONTROLLER_AXIS_LEFTX, SDL_CONTROLLER_AXIS_LEFTY,
                                                     SDL_CONTROLLER_AXIS_RIGHTX, SDL_CONTROLLER_AXIS_RIGHTY};
        v = SDL_GameControllerGetAxis(pad_gc, AX[a]) / 32767.f;
    } else if (pad_joy && pad_axis[a] < SDL_JoystickNumAxes(pad_joy))
        v = SDL_JoystickGetAxis(pad_joy, pad_axis[a]) / 32767.f * pad_inv[a];
    av = fabsf(v);
    if (av < pad_dead)
        return 0.f;
    v = (v < 0 ? -1.f : 1.f) * (av - pad_dead) / (1.f - pad_dead);
    return v > 1.f ? 1.f : v < -1.f ? -1.f : v;
}
static float key_axis[4];                /* the keyboard's stand-in for the sticks */
static void sticks_update(float dt)
{
    int s, a;
    for (a = 0; a < 4; a++) {
        float v = axis_read(a);
        if (a & 1)
            v = -v;                      /* up is + */
        if (key_axis[a] != 0.f)
            v = key_axis[a];
        stick[a] = v;
        {
            float follow = dt > 0.f ? 1.f - expf(-dt * 18.f) : 1.f;
            stick_ui[a] += (v - stick_ui[a]) * follow;
            if (v == 0.f && fabsf(stick_ui[a]) < 0.001f)
                stick_ui[a] = 0.f;
        }
    }
    if (ui_mode)
        return;
    for (s = 0; s < 2; s++) {
        float x = stick[2 * s], y = stick[2 * s + 1];
        int ax = fabsf(x) >= fabsf(y) ? 2 * s : 2 * s + 1, other = ax ^ 1;
        float v = ax == 2 * s ? x : y;
        stick_acc[other] = 0.f, stick_t[other] = 0;
        if (s == 0 && layer_now() == LY_SELECT && map_stick_master) {   /* SELECT + left stick up / down: the volume */
            if (fabsf(y) > 0.f) {
                int m = (int)master + (int)(y * fabsf(y) * 3000.f * dt);
                master = (uint32_t)(m < 0 ? 0 : m > 4096 ? 4096 : m);
                g_vol_t = SDL_GetTicks() + 1500u;
                lay_used[1] = 1;
                p_dirty = 1;
            }
            stick_acc[0] = stick_acc[1] = 0.f, stick_t[0] = stick_t[1] = 0;
            continue;
        }
        if (v == 0.f) {
            stick_acc[ax] = 0.f, stick_t[ax] = 0;
            continue;
        }
        if (lay_t[0])
            lay_used[0] = 1;
        if (lay_t[1])
            lay_used[1] = 1;
        if (!stick_t[ax]) {              /* out of the middle: a step now */
            stick_t[ax] = SDL_GetTicks();
            enc_step(EN_K1 + ax, v > 0 ? 1 : -1);
            stick_acc[ax] = 0.f;
        } else if (SDL_GetTicks() - stick_t[ax] > 220u) {
            float rate = 3.f + 30.f * v * v;          /* steps a second */
            stick_acc[ax] += rate * dt * (v > 0 ? 1.f : -1.f);
            while (stick_acc[ax] >= 1.f)
                enc_step(EN_K1 + ax, 1), stick_acc[ax] -= 1.f;
            while (stick_acc[ax] <= -1.f)
                enc_step(EN_K1 + ax, -1), stick_acc[ax] += 1.f;
        }
    }
}

static void input_update(void)
{
    static uint32_t last;
    uint32_t now = SDL_GetTicks(), keys = 0, btns = 0;
    float dt = last ? (now - last) / 1000.f : 0.f;
    int p, i;
    last = now;
    if (dt > 0.1f)
        dt = 0.1f;
    sticks_update(dt);
    for (i = 0; i < qn;)                 /* the queue, in time */
        if ((int32_t)(now - q[i].t) >= 0) {
            raw(q[i].a, q[i].down);
            q[i] = q[--qn];
        } else
            i++;
    /* the encoders on buttons repeat while held (the walk, PRESETS, a break change) */
    for (p = 0; p < NP; p++)
        if (p_held[p] && p_act[p].k == AK_ENC && now - p_t[p] > 350u) {
            enc_step(p_act[p].a, p_act[p].d);
            p_t[p] = now - 350u + 90u;
        }
    for (i = 0; i < 32; i++)
        if (key_ref[i])
            keys |= 1u << i;
    for (i = 0; i < NB; i++)
        if (btn_ref[i])
            btns |= 1u << i;
    held_keys = ui_mode ? 0 : keys;
    held_btn = ui_mode ? 0 : btns;
}

/* the desktop's keyboard: arrows the D-pad, Z X A S the face (B A Y X), Q W L1 R1, 1 2 L2 R2, Enter START,
 * Backspace / Right Shift SELECT, 3 4 L3 R3; the sticks on T F G H and I J K L */
static int key_to_p(SDL_Keycode k)
{
    switch (k) {
    case SDLK_UP: return P_UP;
    case SDLK_DOWN: return P_DOWN;
    case SDLK_LEFT: return P_LEFT;
    case SDLK_RIGHT: return P_RIGHT;
    case SDLK_z: return P_B;
    case SDLK_x: return P_A;
    case SDLK_a: return P_Y;
    case SDLK_s: return P_X;
    case SDLK_q: return P_L1;
    case SDLK_w: return P_R1;
    case SDLK_1: return P_L2;
    case SDLK_2: return P_R2;
    case SDLK_3: return P_L3;
    case SDLK_4: return P_R3;
    case SDLK_RETURN: return P_START;
    case SDLK_BACKSPACE: case SDLK_RSHIFT: return P_SELECT;
    }
    return -1;
}
static void key_stick(SDL_Keycode k, int down)
{
    static const struct {
        SDL_Keycode k;
        int a;
        float v;
    } K[] = {{SDLK_f, 0, -1}, {SDLK_h, 0, 1}, {SDLK_t, 1, 1}, {SDLK_g, 1, -1},
             {SDLK_j, 2, -1}, {SDLK_l, 2, 1}, {SDLK_i, 3, 1}, {SDLK_k, 3, -1}};
    size_t i;
    for (i = 0; i < sizeof K / sizeof K[0]; i++)
        if (K[i].k == k)
            key_axis[K[i].a] = down ? K[i].v * 0.6f : 0.f;
}

static void pad_event(SDL_Event *e)
{
    switch (e->type) {
    case SDL_QUIT:
        g_quit = 1;
        break;
    case SDL_WINDOWEVENT:
        if (e->window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
            SDL_GetRendererOutputSize(g_ren, &g_w, &g_h);
            p_dirty = 1;
        }
        break;
    case SDL_KEYDOWN:
        if (e->key.repeat)
            break;
        if (e->key.keysym.sym == SDLK_ESCAPE) {
            if (ui_mode)
                press(P_B), release(P_B);
            else
                menu_open();
            break;
        }
        key_stick(e->key.keysym.sym, 1);
        press(key_to_p(e->key.keysym.sym));
        break;
    case SDL_KEYUP:
        key_stick(e->key.keysym.sym, 0);
        release(key_to_p(e->key.keysym.sym));
        break;
    case SDL_JOYBUTTONDOWN:
    case SDL_JOYBUTTONUP:
        if (pad_gc || e->jbutton.button >= 64)
            break;
        if (getenv("CHOPPAH_PAD_DEBUG"))
            toast("BUTTON %d %s", e->jbutton.button, e->type == SDL_JOYBUTTONDOWN ? "DOWN" : "UP");
        if (e->type == SDL_JOYBUTTONDOWN)
            press(pad_idx[e->jbutton.button]);
        else
            release(pad_idx[e->jbutton.button]);
        break;
    case SDL_JOYHATMOTION: {
        static Uint8 prev;
        static const int HB[4] = {SDL_HAT_UP, SDL_HAT_DOWN, SDL_HAT_LEFT, SDL_HAT_RIGHT};
        int i;
        if (pad_gc)
            break;
        for (i = 0; i < 4; i++) {
            if ((e->jhat.value & HB[i]) && !(prev & HB[i]))
                press(P_UP + i);
            if (!(e->jhat.value & HB[i]) && (prev & HB[i]))
                release(P_UP + i);
        }
        prev = e->jhat.value;
        break;
    }
    case SDL_CONTROLLERBUTTONDOWN:
    case SDL_CONTROLLERBUTTONUP: {
        /* by position: right = A, bottom = B, top = X, left = Y (the R36's labels) */
        static const int8_t CB[SDL_CONTROLLER_BUTTON_MAX] = {
            [SDL_CONTROLLER_BUTTON_A] = P_B + 1, [SDL_CONTROLLER_BUTTON_B] = P_A + 1,
            [SDL_CONTROLLER_BUTTON_X] = P_Y + 1, [SDL_CONTROLLER_BUTTON_Y] = P_X + 1,
            [SDL_CONTROLLER_BUTTON_BACK] = P_SELECT + 1, [SDL_CONTROLLER_BUTTON_START] = P_START + 1,
            [SDL_CONTROLLER_BUTTON_LEFTSTICK] = P_L3 + 1, [SDL_CONTROLLER_BUTTON_RIGHTSTICK] = P_R3 + 1,
            [SDL_CONTROLLER_BUTTON_LEFTSHOULDER] = P_L1 + 1, [SDL_CONTROLLER_BUTTON_RIGHTSHOULDER] = P_R1 + 1,
            [SDL_CONTROLLER_BUTTON_DPAD_UP] = P_UP + 1, [SDL_CONTROLLER_BUTTON_DPAD_DOWN] = P_DOWN + 1,
            [SDL_CONTROLLER_BUTTON_DPAD_LEFT] = P_LEFT + 1, [SDL_CONTROLLER_BUTTON_DPAD_RIGHT] = P_RIGHT + 1};
        int p;
        if (!pad_gc || e->cbutton.button >= SDL_CONTROLLER_BUTTON_MAX)
            break;
        p = CB[e->cbutton.button] - 1;
        if (e->type == SDL_CONTROLLERBUTTONDOWN)
            press(p);
        else
            release(p);
        break;
    }
    case SDL_CONTROLLERAXISMOTION: {        /* analog triggers: L2 / R2 */
        static int tr[2];
        int k = e->caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT ? 0 : e->caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT ? 1 : -1, on;
        if (!pad_gc || k < 0)
            break;
        on = tr[k] ? e->caxis.value > 8000 : e->caxis.value > 16000;
        if (on != tr[k]) {
            tr[k] = on;
            if (on)
                press(k ? P_R2 : P_L2);
            else
                release(k ? P_R2 : P_L2);
        }
        break;
    }
    case SDL_CONTROLLERDEVICEADDED:
        if (!pad_native && !pad_gc && (pad_gc = SDL_GameControllerOpen(e->cdevice.which))) {
            if (pad_joy)
                SDL_JoystickClose(pad_joy), pad_joy = NULL;
            toast("GAMEPAD: %s", SDL_GameControllerName(pad_gc));
        }
        break;
    case SDL_CONTROLLERDEVICEREMOVED:
        if (pad_gc && e->cdevice.which == SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad_gc))) {
            SDL_GameControllerClose(pad_gc);
            pad_gc = NULL;
            release_all();
            toast("GAMEPAD DISCONNECTED");
        }
        break;
    }
}

/* the test mode (CHOPPAH_SCRIPT="MS:CMD,MS:CMD"): presses and screenshots without a pad, for the docs and checks.
 * CMD: down=BUTTON, up=BUTTON, tap=BUTTON, stick=AXIS:V (0..3, -1..1), shot=FILE.png, menu, quit */
static void shot_save(const char *path);
static void editor_test(const char *what);
static void midi_test(const char *hex);
static int tap_b = -1;
static uint32_t tap_t;
static void test_script(const char *s)
{
    if (tap_b >= 0 && SDL_GetTicks() - tap_t >= 80u)  /* (a tap is held 80 ms: the instrument reads its buttons each pass) */
        release(tap_b), tap_b = -1;
    static int at;
    static uint32_t t0;
    const char *p = s;
    int i;
    if (!t0)
        t0 = SDL_GetTicks();
    for (i = 0; i < at && p; i++) {
        p = strchr(p, ',');
        if (p)
            p++;
    }
    while (p && *p) {
        char cmd[300];
        int ms, n = 0;
        const char *e = strchr(p, ',');
        size_t len = e ? (size_t)(e - p) : strlen(p);
        if (len >= sizeof cmd)
            len = sizeof cmd - 1;
        memcpy(cmd, p, len);
        cmd[len] = 0;
        if (sscanf(cmd, "%d:%n", &ms, &n) < 1 || SDL_GetTicks() - t0 < (uint32_t)ms)
            return;
        {
            char *c = cmd + n, *v = strchr(c, '=');
            int b = -1;
            if (v) {
                *v++ = 0;
                if (!strcmp(c, "midi"))
                    midi_test(v), v = 0;
                for (b = 0; v && b < NP && strcasecmp(v, P_NAME[b]); b++)
                    ;
            }
            if (!strcmp(c, "down"))
                press(b);
            else if (!strcmp(c, "up"))
                release(b);
            else if (!strcmp(c, "tap"))
                press(b), tap_b = b, tap_t = SDL_GetTicks();
            else if (!strcmp(c, "stick") && v)
                key_axis[atoi(v) & 3] = (float)atof(strchr(v, ':') ? strchr(v, ':') + 1 : "0");
            else if (!strcmp(c, "shot") && v)
                shot_save(v);
            else if (!strcmp(c, "menu"))
                menu_open();
            else if (!strcmp(c, "quit"))
                g_quit = 1;
            else if (!strcmp(c, "editor") && v)
                editor_test(v);
        }
        at++;
        p = e ? e + 1 : 0;
    }
}
