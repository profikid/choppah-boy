/* SPDX-License-Identifier: MPL-2.0 */
/* CHOPPAH R36: the checks CI runs (choppah.host --self-test; part of main.c's unity build). They press the gamepad's
 * buttons and listen to what comes out, with no sound card and no window shown. They write only into the folder given
 * as CHOPPAH_DATA, which has to be empty or absent. */
static int t_bad, t_n;
static float t_peak;                     /* the loudest sample since t_listen */
static void t_ok(int ok, const char *what)
{
    t_n++;
    if (!ok)
        t_bad++, fprintf(stderr, "FAILED: %s\n", what);
}
static void t_sound(uint32_t frames)     /* played on, as fast as it goes */
{
    uint32_t k, n;
    for (n = 0; n < frames; n += SND_BLOCK) {
        uint32_t at = ring_w % RING * 2u;
        sound_run();
        for (k = 0; k < SND_BLOCK * 2u; k++)
            if (abs(ring[at + k]) / 32768.f > t_peak)
                t_peak = abs(ring[at + k]) / 32768.f;
        ring_r = ring_w;
    }
}
static void t_go(uint32_t ms)            /* the main loop for a while, the sound with the clock */
{
    uint32_t t0 = SDL_GetTicks(), done = 0;
    do {
        uint32_t due = (SDL_GetTicks() - t0) * 441u / 10u;
        input_update();
        instrument_frame();
        if (due > done)
            t_sound(due - done), done += (due - done + SND_BLOCK - 1u) / SND_BLOCK * SND_BLOCK;
        SDL_Delay(2);
    } while (SDL_GetTicks() - t0 < ms);
}
static void t_tap(int p) { press(p), t_go(40), release(p), t_go(100); }
static void t_hold(int layer, int p) { press(layer), t_go(20), press(p), t_go(40), release(p), t_go(20), release(layer), t_go(100); }
static void t_knob(int k, int d) { enc_acc[k] += d, t_go(20); }
static void t_frames(int n) { while (n--) input_update(), instrument_frame(), t_sound(SND_BLOCK); }
static brk_status_t t_st(void)
{
    brk_status_t s;
    brk_status_ctx(eng, &s);
    return s;
}
static double t_loop(void)               /* seconds from one start of the break to the next */
{
    float last = -1.f;
    long n, first = -1;
    for (n = 0; n < 44100L * 14; n += SND_BLOCK) {
        brk_status_t s;
        t_frames(1);
        s = t_st();
        if (s.pos < last - 10000.f) {
            if (first >= 0)
                return (double)(n - first) / 44100.0;
            first = n;
        }
        last = s.pos;
    }
    return 0;
}
static int t_near(double a, double b, double by) { return fabs(a - b) <= by; }
static float t_tail(void)                /* a slice hit while stopped: what is left of it 0.8 s later */
{
    brk_play_ctx(eng, 0);
    t_sound(44100u * 6u);
    press(P_RIGHT), t_frames(8), release(P_RIGHT), t_frames(8);
    t_sound(35000u);
    t_peak = 0.f;
    t_sound(8000u);
    return t_peak;
}
static void t_sticks(void)
{
    float was = key_axis[0];
    key_axis[0] = 1.0f;
    sticks_update(0.1f);
    t_ok(stick_ui[0] > 0.1f, "left stick UI follows its input");
    key_axis[0] = 0.0f;
    sticks_update(0.1f);
    t_ok(stick_ui[0] > 0.0f, "left stick UI eases instead of snapping");
    for (int i = 0; i < 12; i++)
        sticks_update(0.1f);
    t_ok(fabsf(stick_ui[0]) < 0.01f, "left stick UI springs back to centre");
    key_axis[0] = was;
}
static void t_highway(void)
{
    ed_open();
    t_ok(!ed.highway, "EDIT opens on SESSION");
    ed_zoom(1);
    t_ok(ed.highway, "SEL + EDIT opens HIGHWAY from SESSION");
    t_ok(ed.highway_zoom == 0u, "HIGHWAY starts at the full session view");
    ed_lane_turn(1);
    t_ok(ed.highway_zoom == 1u, "SELECT zooms HIGHWAY");
    ed_zoom(0);
    t_ok(!ed.highway, "EDIT returns from HIGHWAY to SESSION");
    ui.page = PG_HOME;
    highway_full = 0u;
    ed.highway_zoom = 0u;
    press(P_SELECT), t_go(20), press(P_R2), t_go(20), release(P_R2), release(P_SELECT), t_go(20);
    t_ok(highway_full, "SELECT + R2 opens the full-screen HIGHWAY");
    press(P_SELECT), t_go(20), press(P_R3), t_go(20), release(P_R3), release(P_SELECT), t_go(20);
    t_ok(ed.highway_zoom == 1u, "SELECT + R3 zooms the full-screen HIGHWAY");
    press(P_SELECT), t_go(20), press(P_R2), t_go(20), release(P_R2), release(P_SELECT), t_go(20);
    t_ok(!highway_full, "SELECT + R2 returns to the PLAY panel");
    ed.highway_zoom = 0u;
}
static void t_play(void)
{
    t_ok(n_breaks == 6u && !n_user, "the built-in breaks are there");
    t_ok(set.tempo_x10 == 1700u && !strcmp(break_name(0), "AMEN"), "it starts with the Amen at 170");
    t_tap(P_R2);
    t_peak = 0.f;
    t_go(300);
    t_ok(t_st().playing, "R2 plays");
    t_ok(t_peak > 0.05f && t_peak <= 1.f, "and it sounds");
    t_ok(t_near(t_loop(), 480.0 / 170.0, 0.02), "two bars last two bars at 170");
    t_go(120);
    press(P_LEFT), t_go(140);              /* (a slice comes in on its 16th) */
    t_ok(held_keys == 1u && t_st().key == 0, "LEFT holds slice 1");
    release(P_LEFT), t_go(140);
    t_ok(!held_keys && t_st().key < 0, "and lets it go");
    press(P_R1), press(P_B), t_go(140);
    t_ok(t_st().key == 15, "R1 + B is slice 16");
    release(P_B), release(P_R1), t_go(60);
    press(P_L1), press(P_LEFT), t_go(60);
    t_ok(t_st().pads & 1u, "L1 + LEFT rolls in 8ths");
    release(P_LEFT), release(P_L1), t_go(60);
    t_ok(!t_st().pads, "and stops");
    t_knob(EN_K3, -5);
    t_ok(set.fx.wet < 0.99f, "K3 on HOME turns the effects down");
    t_knob(EN_K3, 30);
    /* another break: on the bar, without a gap */
    t_tap(P_R3);
    t_go(1600);
    t_ok(set.brk == 1u && brk_get_break_ctx(eng) && !strncmp(brk_get_break_ctx(eng)->name, break_name(1), 8), "R3 brings the next break");
    t_tap(P_L3), t_go(1600);
    t_ok(set.brk == 0u && t_st().playing, "L3 the one before, still playing");
    t_tap(P_R2);
    t_ok(!t_st().playing, "R2 stops");
}
static void t_pages(void)
{
    static const struct { int p, page; const char *name; } PG[8] = {
        {P_X, PG_FX, "FX"}, {P_A, PG_ARP, "ARP"}, {P_B, PG_SEQ, "SEQ"}, {P_UP, PG_EDIT, "EDIT"}, {P_LEFT, PG_TAP, "TAP"},
        {P_RIGHT, PG_MIX, "MIXER"}, {P_DOWN, PG_GLOBAL, "GLOBAL"}, {P_Y, PG_HOME, "HOME"}};
    static const int RES[6][2] = {{720, 720}, {640, 480}, {1280, 720}, {480, 320}, {240, 240}, {1920, 1080}};
    int i, k, w = g_w, h = g_h, seen = 0;
    char t[64];
    for (i = 0; i < 8; i++) {
        t_hold(P_SELECT, PG[i].p);
        snprintf(t, sizeof t, "SELECT + its button opens %s", PG[i].name);
        t_ok(ui.page == PG[i].page, t);
        for (k = 0; k < 6; k++)          /* each drawn at every size (the sanitizers watch) */
            g_w = RES[k][0], g_h = RES[k][1], draw_frame();
        g_w = w, g_h = h;
    }
    for (i = 0; i < 4; i++)
        t_hold(P_SELECT, P_Y), seen |= 1 << (ui.page == PG_HOME ? 0 : ui.page == PG_SPLIT ? 1 : ui.page == PG_GEN ? 2 : 3);
    t_ok(seen == 15 && ui.page == PG_HOME, "HOME again: SPLIT, GENERATOR, LOOP, and round");
}
static void t_fx(void)
{
    float dry, wet;
    settings_t was = set;
    dry = t_tail();
    brk_fx_slot_defaults(chs(0), FXT_DELAY);
    brk_fxx_defaults(chx(0), FXT_DELAY);
    chs(0)->on = 1u, chs(0)->p[1] = 0.8f, chs(0)->mix = 0.8f;
    changed();
    wet = t_tail();
    t_ok(wet > 0.02f && wet > dry * 4.f, "a DELAY in the chain repeats");
    set = was, changed();
    t_hold(P_SELECT, P_A);
    press(P_R2), t_go(60), release(P_R2), t_go(60);
    press(P_L1), press(P_Y), t_go(60);
    t_ok(pfx_on() == 1u << 4, "a black key on ARP holds its effect");
    release(P_Y), release(P_L1), t_go(60);
    t_ok(!pfx_on(), "and lets it go");
    press(P_R2), t_go(60), release(P_R2);
    t_hold(P_SELECT, P_Y);
}
static void t_record(void)
{
    uint32_t n0;
    if (t_st().playing)
        t_tap(P_R2);
    n0 = pats.p[set.pattern].n;
    t_tap(P_START);                      /* REC */
    t_ok(ui.rec, "START is REC");
    t_tap(P_R2), t_go(300);
    t_ok(rc.on, "PLAY starts the take");
    t_tap(P_UP), t_go(200), t_tap(P_RIGHT), t_go(200);
    t_tap(P_START), t_go(60);
    t_ok(!rc.on && pats.p[set.pattern].n > n0, "a take keeps the slices played");
    t_tap(P_R2);
    t_hold(P_START, P_X);                /* SAVE */
    t_ok(store_size(OBJ_PAT) > 0 && store_size(OBJ_SETTINGS) == (int)sizeof set, "SAVE keeps it");
}
static void t_midi(void)
{
    uint32_t i, t0, t48 = 0;
    double bpm;
    midi_in(0x90, 50, 100), t_go(140);
    t_ok(t_st().key == 2, "MIDI note 50 is slice 3");
    midi_in(0x80, 50, 0), t_go(140);
    t_ok(t_st().key < 0, "and its note-off lets it go");
    set.clk_in = 1u;
    midi_in(0xFA, 0, 0);
    for (i = 0, t0 = SDL_GetTicks(); i < 144u; i++) {       /* 24 a beat at 125 BPM: one each 20 ms */
        while (SDL_GetTicks() - t0 < i * 20u)
            t_go(6);
        if (i == 48u)
            t48 = SDL_GetTicks();
        midi_in(0xF8, 0, 0);
    }
    bpm = 95.0 * 60000.0 / 24.0 / (SDL_GetTicks() - t48);   /* (as fast as they went: a busy computer is late) */
    if (!t_near(set.tempo_x10 / 10.0, bpm, bpm * 0.04))
        fprintf(stderr, "the clock ran at %.1f, the tempo is %.1f\n", bpm, set.tempo_x10 / 10.0);
    t_ok(t_st().playing && t_near(set.tempo_x10 / 10.0, bpm, bpm * 0.04), "MIDI clock: it plays, at the clock's tempo");
    midi_in(0xFC, 0, 0), t_go(20);
    t_ok(!t_st().playing, "MIDI stop");
    set.clk_in = 0u, set.tempo_x10 = 1700u, changed();
}
static void t_wav(void)
{
    uint8_t *b;
    size_t n = 0;
    wav_out_toggle();
    t_ok(wo_f != 0, "RECORD TO WAV opens a file");
    t_tap(P_R2), t_go(300), wav_out_poll(), t_tap(P_R2);
    wav_out_toggle();
    b = file_read(wo_path, &n);
    t_ok(b && n > 44u + 8000u && !memcmp(b, "RIFF", 4) && !memcmp(b + 36, "data", 4) && n == 44u + wo_frames * 4u &&
             (b[40] | (uint32_t)b[41] << 8 | (uint32_t)b[42] << 16) == wo_frames * 4u, "and it is a whole WAV");
    free(b);
}
static void t_saves(void)
{
    char p[1100], q[1100];
    uint8_t *b, *old = calloc(1, 433912);
    size_t n = 0, k;
    uint16_t was;
    /* a pack of one's own: two bars of clicks, through the sample editor */
    static int16_t pcm[88200];
    for (k = 0; k < 88200u; k++)
        pcm[k] = (int16_t)(k % 5512u < 400u ? (k & 16u ? 12000 : -12000) : 0);
    snprintf(p, sizeof p, "%s/clicks_240.wav", g_samples);
    mkdirs(g_samples);
    {
        drwav w;
        drwav_data_format f = {drwav_container_riff, DR_WAVE_FORMAT_PCM, 1, 44100, 16};
        if (drwav_init_file_write(&w, p, &f, 0))
            drwav_write_pcm_frames(&w, 88200, pcm), drwav_uninit(&w);
    }
    pack_read();
    se_load_file(p, "clicks_240.wav");
    t_ok(se_to_pack() == 0 && pack_n == 1 && !pack_write(), "a sample goes into the pack");
    breaks_count(), ss_fresh();
    t_ok(n_user == 1u && n_breaks > 1u, "and is there at the next start");
    set.brk = 0u, brk_set_break_ctx(eng, break_load(0));
    t_ok(brk_get_break_ctx(eng) && brk_get_break_ctx(eng)->nslices == 16u, "cut in 16");
    /* the file: 0.5's, which is kept once; what is damaged is put aside */
    state_path(p, sizeof p);
    snprintf(q, sizeof q, "%s/state-0.5.bin", g_dir);
    remove(q);
    memset(old, 5, 433912), pref_native = 0;
    write_file(p, old, 433912);
    set.swing = 61u, was = set.swing;
    state_resume_save();
    b = file_read(q, &n);
    t_ok(b && n == 433912u && !memcmp(b, old, n), "0.5's state.bin is kept before the first write");
    free(b);
    b = file_read(p, &n);
    t_ok(b && n == 433912u, "state.bin has 0.5's size");
    free(b);
    storage_init(), settings_defaults();
    state_load(), breaks_count(), saved_load();
    t_ok(set.swing == was && n_user == 1u, "the next start carries on");
    write_file(p, old, 1000);
    storage_init(), state_load();
    snprintf(q, sizeof q, "%s.unreadable", p);
    t_ok(access(q, F_OK) == 0 && access(p, F_OK) != 0, "a state.bin that can't be read is put aside");
    free(old);
    /* TAPE left the library: a save that has it on a pad */
    settings_defaults();
    set.pfx[8].type = FXT_TAPE;
    store_save(OBJ_SETTINGS, &set, sizeof set);
    saved_load();
    t_ok(set.pfx[8].type == FXT_EQ, "a pad that had TAPE has an EQ");
}
static int self_test(void)
{
    char p[1100];
    state_path(p, sizeof p);
    if (access(p, F_OK) == 0) {
        fprintf(stderr, "CHOPPAH_DATA (%s) has a session in it: give the tests an empty folder\n", g_dir);
        return 2;
    }
    t_sticks();
    t_highway();
    t_play();
    t_pages();
    t_fx();
    t_record();
    t_midi();
    t_wav();
    t_saves();
    jobs_wait();
    fprintf(stderr, "%d checks, %d failed\n", t_n, t_bad);
    return t_bad != 0;
}
