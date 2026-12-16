/* SPDX-License-Identifier: MPL-2.0 */
/* CHOPPAH BOY: the GLOBAL page (MIDI, PITCH, SYSTEM) and HOME's SPLIT and LOOP parts: their values and their knobs.
 * (Part of main.c's unity build.) */
#define GPARTS 3u
enum { GP_MIDI, GP_PITCH, GP_SYS };
static const char *const GPART[GPARTS] = {"MIDI", "PITCH", "SYSTEM"};
static const uint8_t G_ORDER[GPARTS] = {GP_MIDI, GP_PITCH, GP_SYS};
static void global_value(int i, char *t)
{
    t[0] = 0;
    if (ui.gpage == GP_SYS) {            /* K4 RESET ALL */
        if (i == 3)
            text_cat(t, ui.reset_t && now_ms() - ui.reset_t < 3000u ? "AGAIN!" : "TURN 2X");
    } else if (ui.gpage == GP_PITCH) {   /* speed or keep length, the grains, the snap */
        if (i == 0)
            text_cat(t, pitch_keeps() ? "KEEP LEN" : "SPEED");
        else if (i == 1) {
            int_text(set.grain_ms ? set.grain_ms : 30, t);
            text_cat(t, " MS");
        } else if (i == 2)
            text_cat(t, SNAP_SHORT[snap_index()]);
    } else if (i == 0)                   /* MIDI: follow a clock, the channel heard */
        text_cat(t, !set.clk_in ? "OFF" : set.clk_x2 ? "FOLLOW X2" : "FOLLOW");
    else if (i == 1) {
        if (set.midi_ch)
            int_text(set.midi_ch, t);
        else
            text_cat(t, "ALL");
    }
}
static void global_turn(int i, int32_t d)
{
    static const char *const NAME[GPARTS][4] = {{"CLOCK IN", "CHANNEL"}, {"PITCH", "GRAIN", "SNAP"}, {0}};
    char t[16];
    if (ui.gpage == GP_SYS) {            /* RESET ALL: a turn of K4 asks, a second within 3 s clears */
        if (i != 3)
            return;
        if (ui.reset_t && now_ms() - ui.reset_t < 3000u) {
            ui.reset_t = 0u;
            reset_all();
        } else {
            ui.reset_t = now_ms() | 1u;
            say_warn("RESET ALL?", "TURN K4 AGAIN");
        }
        return;
    }
    if (ui.gpage == GP_PITCH) {
        if (i == 0)
            set.pitch_keep = d > 0 ? 1u : 2u;   /* right KEEP LENGTH, left SPEED */
        else if (i == 1)
            set.grain_ms = (uint8_t)clamp((int32_t)(set.grain_ms ? set.grain_ms : 30u) + d * 5, 10, 80);
        else if (i == 2)
            set.snap = (uint8_t)(clamp((int32_t)snap_index() + (d > 0 ? 1 : -1), 0, SNAPS - 1) + 1);
        else
            return;
    } else if (i == 0) {                 /* OFF, FOLLOW, FOLLOW X2 */
        int32_t at = clamp((set.clk_in ? 1 + (int32_t)set.clk_x2 : 0) + (d > 0 ? 1 : -1), 0, 2);
        if (at)
            set.clk_x2 = at == 2;
        set.clk_in = at > 0;
        if (!set.clk_in) {               /* the tempo is the knob's again */
            ext.i = ext.run = 0u;
            ext.n = 0u;
            ext.bpm = 0.0f;
        }
    } else if (i == 1)
        set.midi_ch = (uint8_t)clamp((int32_t)set.midi_ch + d, 0, 16);
    else
        return;
    global_value(i, t);
    say(NAME[ui.gpage][i], i == 2 ? SNAP_NAME[snap_index()] : t);
    changed();
}
static uint32_t g_pos(uint32_t g)        /* part g's place in SELECT's order */
{
    uint32_t i;
    for (i = 0; i < GPARTS && G_ORDER[i] != g; i++)
        ;
    return i < GPARTS ? i : 0u;
}
/* HOME's second part (1.9; the third before), the SPLIT : K1 the MODE (OFF, BAR as 1.5,
 * BEAT, ROLES, PHRASE, ROULETTE), K2 break B, K3 A's bar, K4 B's bar; SEL + K1 the mode's option, SEL + K2 B's
 * TEMPO, SEL + K3 its PITCH, SEL + K4 its LEVEL. The panel shows both breaks, B's settings and how the mode plays */
static const char *const SPM_NAME[SPM_N] = {"BAR", "BEAT", "ROLES", "PHRASE", "ROULETTE"};
static const char *const SPT_NAME[SPT_N] = {"FIT", "KEEP PITCH", "MIDDLE", "B LEADS"};
static const char *split_opt_name(uint32_t m, uint32_t o)
{
    static const char *const BEAT[3] = {"1/4", "1/2", "1/8"};
    static const char *const ROLE[4] = {"SNARES", "KICKS", "HATS", "KICKS + SNARES"};
    static const char *const PHR[4] = {"A A A B", "A A B B", "A B A A", "7 + 1"};
    static const char *const EVERY[3] = {"8 BARS", "4 BARS", "16 BARS"};
    return m == SPM_BEAT ? BEAT[o % 3u] : m == SPM_ROLES ? ROLE[o % 4u] : m == SPM_PHRASE ? PHR[o % 4u]
         : m == SPM_ROULETTE ? EVERY[o % 3u] : "";
}
static void split_value(int i, char *t)
{
    t[0] = 0;
    if (i == 0)
        text_cat(t, set.split ? SPM_NAME[split_mode_now()] : "OFF");
    else if (i == 1)
        text_cat(t, break_name(split_b_of(set.brk)));
    else
        text_cat(t, set.split_bars >> (i - 2) & 1u ? "BAR 2" : "BAR 1");
}
/* SEL + K1..K4's values: the mode's option, B's tempo, pitch and level */
static void split_sel_value(int i, char *t)
{
    t[0] = 0;
    if (i == 0)
        text_cat(t, set.split && split_mode_now() != SPM_BAR ? split_opt_name(split_mode_now(), split_opt_now())
                    : "NONE");
    else if (i == 1)
        text_cat(t, SPT_NAME[set.split_tempo < SPT_N ? set.split_tempo : 0u]);
    else {
        int32_t v = i == 2 ? set.split_pitch : set.split_gain;
        if (i == 3 && v == SPG_AUTO) {
            text_cat(t, "AUTO");
            return;
        }
        if (v > 0)
            text_cat(t, "+");
        int_text(v, t + (v > 0));
        text_cat(t, i == 2 ? " ST" : " DB");
    }
}
static uint8_t sp_part;                  /* SPLIT's part on HOME's accordion: 0 MAIN, 1 B (B's own: as SEL + the knobs) */
static int sp_b(void) { return (ui.btn & 1u << B_SEL) || sp_part; }
static void split_turn(int i, int32_t d)
{
    char t[24];
    static const char *const SN[4] = {"SPLIT", "BREAK B", "BAR OF A", "BAR OF B"};
    static const char *const SS[4] = {"OPTION", "B TEMPO", "B PITCH", "B LEVEL"};
    uint32_t was = set.split | (uint32_t)set.split_b << 8 | (uint32_t)set.split_bars << 16 |
                   (uint32_t)set.split_mode << 24, was2 = set.split_opt | (uint32_t)set.split_tempo << 8 |
                   (uint32_t)(uint8_t)set.split_pitch << 16 | (uint32_t)(uint8_t)set.split_gain << 24;
    int32_t s = d > 0 ? 1 : -1;
    int sel = sp_b();
    if (sel) {                           /* B (or SEL + a knob): B's own settings, the mode's option */
        if (i == 0) {
            uint32_t n = SPM_OPTS[split_mode_now()];
            set.split_opt = (uint8_t)clamp((int32_t)split_opt_now() + s, 0, (int32_t)n - 1);
        } else if (i == 1)
            set.split_tempo = (uint8_t)clamp((int32_t)(set.split_tempo < SPT_N ? set.split_tempo : 0u) + s, 0,
                                             SPT_N - 1);
        else if (i == 2)
            set.split_pitch = (int8_t)clamp((int32_t)set.split_pitch + d, -12, 12);
        else                             /* AUTO below -12 dB */
            set.split_gain = (int8_t)(set.split_gain == SPG_AUTO ? (s > 0 ? -12 : SPG_AUTO)
                                      : set.split_gain <= -12 && s < 0 ? SPG_AUTO
                                      : clamp((int32_t)set.split_gain + d, -12, 6));
    } else if (i == 0) {                 /* OFF, then the modes */
        int32_t v = clamp((set.split ? 1 + (int32_t)split_mode_now() : 0) + s, 0, SPM_N);
        set.split = v > 0;
        if (v > 0 && (uint32_t)(v - 1) != set.split_mode) {
            set.split_mode = (uint8_t)(v - 1);
            set.split_opt = 0u;
        }
    } else if (i == 1)
        set.split_b = split_b_step(d);
    else if (d > 0)
        set.split_bars |= (uint8_t)(1u << (i - 2));
    else
        set.split_bars &= (uint8_t)~(1u << (i - 2));
    if (was != (set.split | (uint32_t)set.split_b << 8 | (uint32_t)set.split_bars << 16 |
                (uint32_t)set.split_mode << 24) ||
        was2 != (set.split_opt | (uint32_t)set.split_tempo << 8 | (uint32_t)(uint8_t)set.split_pitch << 16 |
                 (uint32_t)(uint8_t)set.split_gain << 24)) {
        if (!set.split)
            brk_half_ctx(eng, -1);
        split_phrase_apply();            /* (PHRASE's bars at once) */
        if ((set.split || i == 0) && !(sel && i == 0 && split_mode_now() >= SPM_PHRASE))
            break_ask(set.brk);          /* the break again, at the next bar (break_poll); PHRASE's and ROULETTE's
                                          * options need none */
    }
    if (sel) {                           /* (said after the break's own words: the knob's are the news) */
        split_sel_value(i, t);
        say(SS[i], t);
    } else {
        split_value(i, t);
        say(SN[i], t);
    }
    changed();
}
/* ROULETTE (S-039): while playing, a new break B every n bars (not A, not the one playing), asked in the n-th bar
 * so it comes in on the bar line after it */
static void split_roulette(void)
{
    static int8_t was = -1;
    static uint32_t bars;
    brk_status_t st;
    if (!set.split || split_mode_now() != SPM_ROULETTE || n_breaks < 3u) {
        bars = 0u;
        return;
    }
    brk_status_ctx(eng, &st);
    if (!st.playing) {
        bars = 0u;
        was = -1;
        return;
    }
    if (st.bar16 == 0 && was != 0 && ++bars % SP_EVERY[split_opt_now()] == 0u && brk_next < 0) {
        uint32_t now = split_b_of(set.brk), b = now, k;
        for (k = 0; k < 8u && (b == now || b == set.brk); k++)
            b = fx_hash(now_ms() + k * 7919u + bars) % n_breaks;
        if (b != now && b != set.brk) {
            set.split_b = (uint8_t)(b + 1u);
            break_ask(set.brk);
            say("ROULETTE", break_name(b));
        }
    }
    was = st.bar16;
}
/* HOME's fourth part, LOOP (1.7, PRD_PACKS PS-003): a pack break's own loop, as its pack set it and as you change it
 * here (saved with SAVE, per pack): K1 LENGTH, the window (2 bars .. 1/4 bar), K2 its first step, K3 pitch, K4 gain. SEL + a
 * knob: back to the pack's. The break follows at the next bar. Built-in breaks: as they are */
static const char *const LOOP_LEN[4] = {"2 BARS", "1 BAR", "1/2 BAR", "1/4 BAR"};
static uint32_t loop_len_i(uint32_t steps) { return steps >= 32u ? 0u : steps >= 16u ? 1u : steps >= 8u ? 2u : 3u; }
static void loop_value(int i, char *t)
{
    const bank_sset_t *ss = sset_of(set.brk);
    t[0] = 0;
    if (!ss) {
        text_cat(t, i ? "" : "BUILT IN");
        return;
    }
    if (i == 0)
        text_cat(t, LOOP_LEN[loop_len_i(ss->loop_steps)]);
    else if (i == 1) {
        text_cat(t, "STEP ");
        int_text((int32_t)ss->loop_start + 1, t + 5);
    } else {
        int32_t v = i == 2 ? ss->pitch : ss->gain_db;
        if (v > 0)
            text_cat(t, "+");
        int_text(v, t + (v > 0));
        if (i == 3)
            text_cat(t, " DB");
    }
}
static void loop_turn(int i, int32_t d)
{
    char t[16];
    static const char *const LN[4] = {"LENGTH", "FROM", "PITCH", "GAIN"};
    bank_sset_t *ss = set.brk < n_user && set.brk < BANK_SLOTS ? &mq.ss[set.brk] : 0;
    if (!ss) {
        say("LOOP", "PACK BREAKS ONLY");
        return;
    }
    if (ui.btn & 1u << B_SEL) {          /* SEL + a knob: the pack's own again */
        ss_from_pack(set.brk);
        say("LOOP", "AS THE PACK HAS IT");
    } else {
        if (i == 0)
            ss->loop_steps = (uint8_t)(32u >> clamp((int32_t)loop_len_i(ss->loop_steps) + (d > 0 ? 1 : -1), 0, 3));
        else if (i == 1)
            ss->loop_start = (uint8_t)clamp((int32_t)ss->loop_start + d, 0, 32 - (int32_t)ss->loop_steps);
        else if (i == 2)
            ss->pitch = (int8_t)clamp((int32_t)ss->pitch + d, -24, 24);
        else
            ss->gain_db = (int8_t)clamp((int32_t)ss->gain_db + d, -24, 12);
        if (ss->loop_start + ss->loop_steps > 32u)
            ss->loop_start = (uint8_t)(32u - ss->loop_steps);
        loop_value(i, t);
        say(LN[i], t);
    }
    break_ask(set.brk);                  /* the break again, at the next bar */
}
static void global_part(uint32_t g)      /* GLOBAL open on part g */
{
    ui.gpage = (uint8_t)g;
    ui.page = PG_GLOBAL;
    ui.reset_t = 0u;                     /* (RESET ALL asks again) */
    page_say();
}
static void global_walk(int32_t d)       /* SELECT on GLOBAL: d parts along the accordion, stopping at its ends */
{
    int32_t p = (int32_t)g_pos(ui.gpage) + d;
    global_part(G_ORDER[clamp(p, 0, (int32_t)GPARTS - 1)]);
}
static void global_button(void)          /* GLOBAL: its first part; again, the next */
{
    global_part(ui.page == PG_GLOBAL ? G_ORDER[(g_pos(ui.gpage) + 1u) % GPARTS] : GP_MIDI);
}
