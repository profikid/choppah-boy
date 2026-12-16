/* SPDX-License-Identifier: MPL-2.0 */
/* CHOPPAH BOY: the sound (part of main.c's unity build): the SDK's engine and effects in contexts of BOY's own, the
 * break changes, and a block of everything mixed. main.c's sound thread calls sound_block; whoever touches the engine
 * holds main.c's g_fm. */
#define APP_BLOCK 256u                   /* the most frames a block has */
#define DUB_LEN 262144u                  /* the delays' lines, both */
static void *aligned(size_t n, size_t a)   /* (kept for the program's life) */
{
    uint8_t *p = calloc(1, n + a);
    return p ? p + (a - (uintptr_t)p % a) % a : 0;
}
static int sound_init(void)              /* 0 done */
{
    size_t eb = brk_engine_context_size(), fb = brk_fx_context_size();
    void *em = aligned(eb, brk_engine_context_alignment()), *fm = aligned(fb, brk_fx_context_alignment());
    void *pool = aligned((size_t)BRK_FX_POOL_ST * BRK_PAD_ST_BYTES, 16u);
    int16_t *lines = aligned(DUB_LEN * sizeof(int16_t), 16u);
    if (!em || !fm || !pool || !lines || !(eng = brk_engine_context_init(em, eb)) || !(eng_fx = brk_fx_context_init(fm, fb)))
        return -1;
    brk_fx_pad_buffer_ctx(eng_fx, pool);
    brk_fx_delay_buffer_ctx(eng_fx, lines, DUB_LEN);
    return 0;
}

/* a break asked for: in at once when stopped; playing, made ready in the bar's last 16th beside the one playing and
 * taken over on the bar line, with no gap */
static void break_poll(void)
{
    static const brk_break_t *coming;    /* handed over, not yet playing: its buffer and the old one's are both in use */
    const brk_break_t *b;
    brk_status_t st;
    if (coming && brk_get_break_ctx(eng) != coming)
        return;
    coming = 0;
    if (brk_next < 0)
        return;
    brk_status_ctx(eng, &st);
    if (st.playing && st.bar16 >= 0 && st.bar16 != 15)
        return;
    b = break_load((uint32_t)brk_next);
    brk_next = -1;
    if (b && st.playing)
        brk_swap_break_ctx(eng, b), coming = b;
    else
        brk_set_break_ctx(eng, b);
}

/* the delays' settings as the engine takes them: the chain's first DELAY slot and the DUB pad. The slot's knobs and its
 * MORE page keep the ranges they had in 0.5 */
static void dub_push(void)
{
    static const uint8_t PAD_DIV[BRK_DUB_DIVS] = {1u, 2u, 3u, 4u};
    brk_dub_params_t d;
    uint32_t k;
    memset(&d, 0, sizeof d);
    d.width = 1.0f, d.input = d.output = 0.5f, d.feedback_pan = 0.5f;
    d.division = PAD_DIV[set.fx.dub_div % BRK_DUB_DIVS];
    d.feedback = set.fx.dub_fb, d.tone = set.fx.dub_tone, d.mix = set.fx.dub_mix;
    brk_fx_set_dub_ctx(eng_fx, BRK_DUB_PAD, &d);
    for (k = 0; k < BRK_FX_SLOTS && (chs(k)->type != FXT_DELAY || !chs(k)->on); k++)
        ;
    if (k == BRK_FX_SLOTS)
        return;
    d.division = (uint8_t)brk_idx(chs(k)->p[0], BRK_DLY_DIVS);
    d.feedback = chs(k)->p[1] * 0.95f, d.tone = chs(k)->p[2], d.mix = chs(k)->mix;
    if (chx(k)->type == FXT_DELAY) {
        d.width = chx(k)->x[0], d.duck = chx(k)->x[2];
        if (chx(k)->x[1] > 0.005f) {     /* LOW CUT: 20 Hz .. 1 kHz (the engine's filter: 40 Hz and up) */
            d.filter_mode = 2u;
            d.cutoff = brk_clampf((4.3219f + chx(k)->x[1] * 5.644f - 5.3219f) / 7.6439f, 0.0f, 1.0f);
        }
    }
    brk_fx_set_dub_ctx(eng_fx, BRK_DUB_CHAIN, &d);
}

static uint32_t ticks24(void)            /* a 24 MHz clock, for the MIDI clock's times */
{
    return (uint32_t)(uint64_t)((double)SDL_GetPerformanceCounter() * (24000000.0 / (double)SDL_GetPerformanceFrequency()));
}
/* n frames (at most APP_BLOCK), left and right, 24 bits in 32: the break, the loops and the shots through their faders
 * and ROUTE into the effects, the metronome over it */
static void sound_block(int32_t *lr, uint32_t n)
{
    static float mono[APP_BLOCK], l[APP_BLOCK], r[APP_BLOCK], echo[APP_BLOCK], verb[APP_BLOCK], ovl[APP_BLOCK],
        shots[APP_BLOCK], lvl = 1.0f, click_env, click_ph, click_inc;
    float gain = (float)(master * master >> 12) * (1.0f / 4096.0f) * 8300000.0f;
    float sb = (float)set.rt_send[0] * 0.01f, sl = (float)set.rt_send[2] * 0.01f, ss = (float)set.rt_send[3] * 0.01f;
    uint16_t at[8], rat[8], click_at[4];
    uint8_t idx[8], rb[8], click_hi[4];
    uint32_t i, j = 0u, ns, nr, nclick = 0u;
    brk_status_t st;
    if (sync_c != sync_seen) {           /* an outside clock's tick: the engine's clock pulled to it */
        float age = (float)(int32_t)(ticks24() - sync_t24) * ((float)BRK_SR / 24000000.0f);
        sync_seen = sync_c;
        if (age > -(float)BRK_SR * 0.05f && age < (float)BRK_SR * 0.25f)
            brk_sync_ctx(eng, sync_n24, age);
    }
    brk_sends_ctx(eng, echo, verb);
    brk_overlay_out_ctx(eng, ovl);
    brk_shots_out_ctx(eng, shots);
    brk_engine_context_render(eng, mono, n);
    for (i = 0; i < n; i++) {            /* the MIXER's BREAK, eased; ROUTE's SEND: into the delay and the reverb */
        float t;
        lvl += ((float)set.brk_level * 0.01f - lvl) * 0.002f;
        mono[i] *= lvl;
        t = mono[i] * sb + ovl[i] * sl + shots[i] * ss;
        echo[i] = echo[i] * lvl + t;
        verb[i] = verb[i] * lvl + t;
    }
    ns = brk_step_events_ctx(eng, at, idx, 8u);
    for (i = 0; i < ns; i++)             /* the metronome: on the beats, the bar's first higher */
        if ((set.click || count_click) && !(idx[i] & 3u) && nclick < 4u)
            click_at[nclick] = at[i], click_hi[nclick++] = idx[i] == 0u;
    nr = brk_role_events_ctx(eng, rat, rb, 8u);
    brk_fx_hits_ctx(eng_fx, at, idx, ns, rat, rb, nr);
    brk_status_ctx(eng, &st);
    brk_fx_sources_ctx(eng_fx, 0, ovl, shots);
    brk_fx_process_ctx(eng_fx, mono, 0, echo, verb, 0, l, r, n, st.pads);
    if (nclick || click_env > 1e-3f)
        for (i = 0; i < n; i++) {
            float x;
            if (j < nclick && click_at[j] <= i) {
                click_env = 1.0f, click_ph = 0.0f;
                click_inc = (click_hi[j++] ? 2400.0f : 1500.0f) / (float)BRK_SR;
            }
            x = (float)(set.click ? set.click : count_click) * 0.006f * click_env * brk_sin_turns(click_ph);
            click_ph += click_inc;
            click_ph -= click_ph >= 1.0f ? 1.0f : 0.0f;
            click_env *= 0.9982f;
            l[i] += x, r[i] += x;
        }
    for (i = 0; i < n; i++) {
        lr[2u * i] = (int32_t)(l[i] * gain);
        lr[2u * i + 1u] = (int32_t)(r[i] * gain);
    }
}
