/* SPDX-License-Identifier: MPL-2.0 */
/* CHOPPAH BOY: the instrument's start and its turn of the loop (part of main.c's unity build). */
static void page_say(void)               /* a page or a part of it opened */
{
    static const char *const NAME[NPAGES] = {"PERFORM", "GENERATOR", "FX", "GLOBAL", "EDIT", "MIXER", "SEQ", "LOOP",
                                             "TAP TEMPO", "ARP", "SPLIT"};
    static const char *const MIX[3] = {"LEVELS", "ROUTE", "GROOVE"};
    say(NAME[ui.page % NPAGES], ui.page == PG_MIX ? MIX[ui.mpage % 3u] : ui.page == PG_SEQ ? SEQL[ui.seq_lane % NSEQL]
        : ui.page == PG_EDIT ? ED_LVL[ed.lvl % ED_NLVL] : ui.page == PG_GLOBAL ? GPART[ui.gpage % GPARTS] : "");
}
/* what SAVE kept (storage.c), checked: the settings, the patterns, the pack's state; what isn't there or isn't sane
 * starts at its defaults */
static void saved_load(void)
{
    uint32_t i;
    int n = store_size(OBJ_SETTINGS);
    settings_defaults();                 /* (what a shorter, older save doesn't reach keeps these) */
    if (n < (int)SET_SIZE_MIN || n > (int)sizeof set || store_load(OBJ_SETTINGS, &set, (uint32_t)n) != n ||
        set.magic != SET_MAGIC || set.tempo_x10 < 400u || set.tempo_x10 > 3000u || set.swing < 50u || set.swing > 75u)
        settings_defaults();
    else if (n <= (int)offsetof(settings_t, rt_at) && set.ov_route)
        set.rt_wet[2] = set.rt_wet[3] = 0u;   /* (a save from before ROUTE) */
    for (i = 0; i < NPFX; i++)           /* TAPE is gone from the library: the pads that had it, an EQ */
        if (set.pfx[i].type == FXT_TAPE) {
            brk_fx_slot_defaults(&set.pfx[i], FXT_EQ);
            brk_fxx_defaults(&set.pfxx[i], FXT_EQ);
        }
    if (set.brk >= n_breaks || n_user)   /* a pack: its first break, always the one at the start */
        set.brk = 0u;
    pat_load();
    mq_load();
}
static int power_on(const char *bank)    /* bank: the built-in breaks' file. 0 ready */
{
    if (sound_init())
        return -1;
    if (!bank0_load(bank))
        fprintf(stderr, "[choppah] no built-in breaks: %s\n", bank);
    breaks_count();
    saved_load();
    ss_fresh();
    brk_set_break_ctx(eng, break_load(set.brk));
    settings_apply();
    pat_apply();
    return 0;
}
#define KEY_SHOW_MS 160u                 /* a white key held this long: the knobs are its loop's */
static void instrument_frame(void)       /* every pass of the main loop: the controls, and what follows the engine */
{
    uint32_t now = now_ms();
    brk_status_t st;
    int kt;
    input();
    break_poll();
    split_roulette();
    brk_ly_gain_ctx(eng, (float)set.lane_level * 0.01f, (float)set.shot_level * 0.01f);
    route_push();
    if (ui.ntaps && now - ui.taps[(ui.ntaps - 1u) % TAPS] > 2000u)
        ui.ntaps = 0u;                   /* (a pause: the run of taps is over) */
    brk_status_ctx(eng, &st);
    rc_frame();
    if (ui.page == PG_EDIT)
        ed_frame(&st);
    kt = key_tuned();
    ui.shown = kt >= 0 && (ui.key_turned || now - ui.key_since >= KEY_SHOW_MS) ? (int16_t)(100 + kt)
               : ui.pad_focus >= 0 ? (int16_t)ui.pad_focus : -1;
}
