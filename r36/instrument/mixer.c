/* SPDX-License-Identifier: MPL-2.0 */
/* CHOPPAH BOY: the MIXER: the sources' faders and their routes through the chain. (Part of main.c's unity build.) */
#define RT_ROWS 5u
#define RT_MASTER 4u
static uint32_t ly_nl, ly_ns;             /* the loops and the shots a pack brings: none yet */
static const char *const RT_NAME[RT_ROWS] = {"BREAK", "", "LOOPS", "SHOTS", "MASTER"};
#define RT_NV 3u                         /* the sources shown: BREAK, LOOPS, SHOTS (their engine index: RT_VIS) */
static const uint8_t RT_VIS[RT_NV] = {0u, 2u, 3u};
static uint8_t *rt_level(uint32_t s)    /* source s's fader: the MIXER's LEVELS */
{
    return s == 2u ? &set.lane_level : s == 3u ? &set.shot_level : &set.brk_level;
}
static uint32_t rt_step(uint32_t r, int up)   /* ROUTE's row after r (up: before it), over the sources shown */
{
    return up ? (r == 2u ? 0u : r - 1u) : (r == 0u ? 2u : r + 1u);
}
static void pct_int(uint32_t v, char *t)
{
    int_text((int32_t)v, t);
    text_cat(t, "%");
}
static void rt_value(int i, char *t)     /* ROUTE's knob i on the row the cursor is on */
{
    uint32_t r = ui.rt_row;
    t[0] = 0;
    if (r == RT_MASTER) {
        if (i == 0)
            pct_text(set.fx.wet, t);
        else if (i == 3) {
            if (set.out_db > 0)
                text_cat(t, "+");
            int_text(set.out_db, t);
            text_cat(t, " DB");
        } else
            pct_int(i == 1 ? set.pads_level : set.click, t);
        return;
    }
    if (i == 0)
        pct_int(*rt_level(r), t);
    else if (i == 1) {
        if (set.rt_wet[r])
            pct_int(set.rt_wet[r], t);
        else
            text_cat(t, "AROUND");
    } else if (i == 2)
        pct_int(set.rt_send[r], t);
    else
        text_cat(t, set.rt_dj >> r & 1u ? "ON" : "OFF");
}
static const char *rt_knob(int i)        /* its name */
{
    static const char *const K[2][4] = {{"LEVEL", "WET", "SEND", "DJ"}, {"FX", "PADS", "CLICK", "OUT"}};
    return K[ui.rt_row == RT_MASTER][i & 3];
}
static void rt_turn(int i, int32_t d)    /* ROUTE: a knob */
{
    uint32_t r = ui.rt_row;
    char t[12];
    if (r == RT_MASTER) {
        if (i == 0)
            set.fx.wet = knob_f(set.fx.wet, d, 0.02f, 0.0f, 1.0f);
        else if (i == 1)
            set.pads_level = (uint8_t)clamp((int32_t)set.pads_level + d * 2, 0, 100);
        else if (i == 2)
            set.click = (uint8_t)clamp((int32_t)set.click + d * 5, 0, 100);
        else
            set.out_db = (int8_t)clamp((int32_t)set.out_db + d, -12, 6);
    } else if (i == 0) {
        uint8_t *lv = rt_level(r);
        *lv = (uint8_t)clamp((int32_t)*lv + d * 2, 0, 100);
    } else if (i == 1)
        set.rt_wet[r] = (uint8_t)clamp((int32_t)set.rt_wet[r] + d * 2, 0, 100);
    else if (i == 2)
        set.rt_send[r] = (uint8_t)clamp((int32_t)set.rt_send[r] + d * 2, 0, 100);
    else
        set.rt_dj = (uint8_t)(d > 0 ? set.rt_dj | 1u << r : set.rt_dj & ~(1u << r));
    rt_value(i, t);
    say(i == 0 && r < RT_MASTER ? RT_NAME[r] : i == 3 && r < RT_MASTER ? "DJ FILTER" : rt_knob(i), t);
}
static void rt_in_at(int32_t d)          /* ROUTE: PRESETS, the slot the row's source goes in at */
{
    uint32_t r = ui.rt_row;
    char t[12] = "IN AT ";
    if (r == RT_MASTER) {
        say("MASTER", "AFTER SLOT 6");
        return;
    }
    set.rt_at[r] = (uint8_t)clamp((int32_t)set.rt_at[r] + (d > 0 ? 1 : -1), 0, BRK_FX_SLOTS - 1);
    text_cat(t, SLOT_NUM[set.rt_at[r]]);
    say(RT_NAME[r], t);
    changed();
}
static void mix_walk(int32_t d)          /* SELECT: LEVELS, each route row, then GROOVE */
{
    int32_t n = d < 0 ? -d : d;
    while (n--) {
        if (d > 0) {
            if (ui.mpage == 0u) {
                ui.mpage = 1u;
                ui.rt_row = 0u;
            } else if (ui.mpage == 1u) {
                if (ui.rt_row < RT_MASTER)
                    ui.rt_row = (uint8_t)rt_step(ui.rt_row, 0);
                else
                    ui.mpage = 2u;
            } else
                break;
        } else if (ui.mpage == 2u) {
            ui.mpage = 1u;
            ui.rt_row = RT_MASTER;
        } else if (ui.mpage == 1u) {
            if (ui.rt_row)
                ui.rt_row = (uint8_t)rt_step(ui.rt_row, 1);
            else
                ui.mpage = 0u;
        } else
            break;
    }
    page_say();
}
static void route_push(void)             /* ROUTE's settings into the engine (every pass: single words) */
{
    float w[BRK_SRC];
    uint32_t s;
    for (s = 0; s < BRK_SRC; s++)
        w[s] = (float)set.rt_wet[s] * 0.01f;
    brk_fx_route_ctx(eng_fx, set.rt_at, w, set.rt_dj, (float)set.pads_level * 0.01f, brk_exp2f((float)set.out_db * (1.0f / 6.0206f)));
}
/* LFO knob values: source levels normally; route-row values while SEL is held. */
static void mix_value(uint32_t h, int i, char *t)
{
    t[0] = 0;
    if (ui.btn & 1u << B_SEL) {
        rt_value(i, t);
        return;
    }
    if (ui.mpage == 2u) {
        if (i == 0)
            pct_int(set.swing, t);
        return;
    }
    if (h == 1u) {
        rt_value(i, t);
        return;
    }
    if (h) {
        if (i == 0)
            pct_int(set.swing, t);
        return;
    }
    if (i >= (int)RT_NV)                 /* (K4: nothing on LEVELS) */
        return;
    if ((RT_VIS[i] == 2u && !ly_nl) || (RT_VIS[i] == 3u && !ly_ns))   /* the pack's loops, its shots: or none */
        text_cat(t, "NONE");
    else
        pct_int(*rt_level(RT_VIS[i]), t);
}
