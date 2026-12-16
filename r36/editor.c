/* SPDX-License-Identifier: MPL-2.0 */
/* CHOPPAH R36: the sample editor (R36 menu > SAMPLE EDITOR; part of main.c's unity build).
 *
 * Your own samples into CHOPPAH's pack, cut to fit the engine: a CHOPPAH break is two bars, cut into sixteen slices
 * (an eighth each: the white keys), mono, at 22.05 kHz or less, levelled like the built-in ones. Here you
 *   FILES   pick a WAV, MP3 or FLAC (the samples folder, your music folder)
 *   EDIT    cut it: the two bars (START, END: END sets the tempo), the sixteen slice markers on the hits (or an even
 *           grid, or by hand to the millisecond), each slice reversed, muted or louder / quieter, the edges faded;
 *           hear the break looped (X) or a slice (A) as you go. Every change can be undone (L2) and redone (R2).
 *   PACK    the pack as CHOPPAH will have it: up to sixteen breaks before its own, in two banks (344 KB, as on an
 *           pack); reorder, re-edit, delete, and send it to CHOPPAH (START), which starts again with it.
 * Nothing in the sample file is changed: every edit is kept apart and made when the break goes into the pack. */
#define DR_WAV_IMPLEMENTATION
#include "third_party/dr_wav.h"
#define DR_MP3_IMPLEMENTATION
#include "third_party/dr_mp3.h"
#define DR_FLAC_IMPLEMENTATION
#include "third_party/dr_flac.h"

#define ED_SLICES 16
#define ED_MAX_SECONDS 600                /* longer files: their first ten minutes */
enum { EV_FILES, EV_PACK, EV_EDIT, EV_TOOLS, EV_NAME, EV_ASK };

typedef struct {                          /* what undo keeps: every edit, none of the audio */
    uint32_t mk[ED_SLICES + 1];           /* the markers in the source: mk[0] START .. mk[16] END */
    uint8_t rev[ED_SLICES], mute[ED_SLICES];
    int8_t gain[ED_SLICES];               /* dB, -24..+12 */
    uint8_t level_on, fade_ms, one_bar;   /* levelled as the built-in breaks; the edges' fade; a 1-bar loop played twice */
    char name[12];
} se_state_t;

static struct {
    int view, back_view;
    /* FILES */
    char dir[1024];
    char **ent;                           /* names; a trailing '/' for a folder */
    int nent, sel, top;
    /* PACK */
    int psel;
    /* the sample */
    float *src;                           /* mono, its own rate */
    uint32_t n, rate;
    float *peak;                          /* |max| per 256 samples (the waveform zoomed out) */
    float *onset;                         /* the energy flux per 256 samples (hits) */
    char file[256];
    int from_pack;                        /* -1: a new break; else the pack's break it re-edits */
    se_state_t st;
    se_state_t undo[64];
    int nundo, nredo, undo_at;
    int cur;                              /* the marker selected: 0 START .. 16 END */
    float zoom;                           /* the main view: the region / zoom wide */
    int dirty;                            /* edited since it came in */
    /* hearing it */
    float *prev;                          /* the region as the pack will have it (at the source's rate) */
    uint32_t prev_n;
    int prev_stale;
    uint32_t prev_t;
    /* the tools list, the name, a question */
    int tsel, nsel;
    int ask;                              /* 1 leave with the pack unsent, 2 delete a pack break, 3 leave an edit */
} se;

/* the voice: read by the mixer (main thread, web_audio): a slice once or the whole break looped */
static struct {
    const float *buf;
    uint32_t n, rate;
    double pos, a, b;                     /* now; from a to b */
    int on, loop;
} vo;

static void se_voice_stop(void) { vo.on = 0; }
static void editor_mix(int32_t *blk, uint32_t n)
{
    uint32_t k;
    double step;
    float g;
    if (!vo.on || !vo.buf)
        return;
    step = (double)vo.rate / 44100.0;
    g = (float)(master * master >> 12) / 4096.f * 8388607.f * 0.9f;
    for (k = 0; k < n; k++) {
        uint32_t i;
        float f, v;
        if (vo.pos >= vo.b) {
            if (!vo.loop) {
                vo.on = 0;
                return;
            }
            vo.pos = vo.a + (vo.pos - vo.b);
        }
        i = (uint32_t)vo.pos;
        f = (float)(vo.pos - i);
        v = i + 1 < vo.n ? vo.buf[i] * (1.f - f) + vo.buf[i + 1] * f : i < vo.n ? vo.buf[i] : 0.f;
        blk[2 * k] += (int32_t)(v * g);
        blk[2 * k + 1] += (int32_t)(v * g);
        vo.pos += step;
    }
}

/* ------------------------------------------------------------------------------------------------- reading --- */
static float *decode(const char *path, uint32_t *n, uint32_t *rate)
{
    const char *x = strrchr(path, '.');
    float *f = 0, *m;
    drwav_uint64 frames = 0;
    unsigned int ch = 0, sr = 0;
    uint32_t i, c;
    if (!x)
        return 0;
    if (!strcasecmp(x, ".wav")) {
        drwav w;
        if (drwav_init_file(&w, path, NULL)) {
            ch = w.channels, sr = w.sampleRate;
            frames = w.totalPCMFrameCount;
            if (frames > (drwav_uint64)sr * ED_MAX_SECONDS)
                frames = (drwav_uint64)sr * ED_MAX_SECONDS;
            f = malloc((size_t)frames * ch * sizeof(float));
            if (f)
                frames = drwav_read_pcm_frames_f32(&w, frames, f);
            drwav_uninit(&w);
        }
    } else if (!strcasecmp(x, ".mp3")) {
        drmp3_config cfg;
        drmp3_uint64 fr;
        f = drmp3_open_file_and_read_pcm_frames_f32(path, &cfg, &fr, NULL);
        ch = cfg.channels, sr = cfg.sampleRate, frames = fr;
    } else if (!strcasecmp(x, ".flac")) {
        drflac_uint64 fr;
        f = drflac_open_file_and_read_pcm_frames_f32(path, &ch, &sr, &fr, NULL);
        frames = fr;
    }
    if (!f || !frames || !ch || !sr) {
        free(f);
        return 0;
    }
    if (frames > (drwav_uint64)sr * ED_MAX_SECONDS)
        frames = (drwav_uint64)sr * ED_MAX_SECONDS;
    if (!(m = malloc((size_t)frames * sizeof(float)))) {
        free(f);
        return 0;
    }
    for (i = 0; i < frames; i++) {
        float s = 0;
        for (c = 0; c < ch; c++)
            s += f[(size_t)i * ch + c];
        m[i] = s / (float)ch;
    }
    free(f);
    *n = (uint32_t)frames, *rate = sr;
    return m;
}
static void se_analyse(void)              /* the waveform's peaks and the hits, per 256 samples */
{
    uint32_t nb = se.n / 256u + 1u, b, k;
    float prev = 0;
    free(se.peak), free(se.onset);
    se.peak = calloc(nb, sizeof(float));
    se.onset = calloc(nb, sizeof(float));
    if (!se.peak || !se.onset)
        return;
    for (b = 0; b < nb; b++) {
        float pk = 0, e = 0;
        for (k = b * 256u; k < (b + 1u) * 256u && k < se.n; k++) {
            float a = fabsf(se.src[k]);
            pk = a > pk ? a : pk;
            e += se.src[k] * se.src[k];
        }
        se.peak[b] = pk;
        se.onset[b] = e - prev > 0 ? e - prev : 0;
        prev = e;
    }
}
/* the hit nearest to sample at, within reach samples (the strongest rise there): at itself when none */
static uint32_t se_hit_near(uint32_t at, uint32_t reach)
{
    uint32_t lo = at > reach ? (at - reach) / 256u : 0u, hi = (at + reach) / 256u, b, best = at / 256u;
    float bv = 0;
    if (!se.onset)
        return at;
    if (hi >= se.n / 256u)
        hi = se.n / 256u;
    for (b = lo; b <= hi; b++)
        if (se.onset[b] > bv)
            bv = se.onset[b], best = b;
    if (bv <= 0)
        return at;
    {   /* to the attack, within the block: where it first reaches a fifth of the block's peak, 1 ms before */
        uint32_t i = best * 256u, e = i + 512u < se.n ? i + 512u : se.n;
        float pk = 0;
        for (b = i; b < e; b++)
            pk = fabsf(se.src[b]) > pk ? fabsf(se.src[b]) : pk;
        while (i < e && fabsf(se.src[i]) < 0.2f * pk)
            i++;
        i = i > se.rate / 1000u ? i - se.rate / 1000u : 0u;
        return i;
    }
}

/* ---------------------------------------------------------------------------------------- the edit's state --- */
static uint32_t se_len(void) { return se.st.mk[ED_SLICES] - se.st.mk[0]; }
static float se_bpm(void)
{
    uint32_t n = se_len();
    return n ? (se.st.one_bar ? 240.f : 480.f) * (float)se.rate / (float)n : 0.f;
}
static void se_grid(void)                 /* the slice markers on an even grid */
{
    int i;
    uint32_t a = se.st.mk[0], n = se_len();
    for (i = 1; i < ED_SLICES; i++)
        se.st.mk[i] = a + (uint32_t)((uint64_t)n * (uint32_t)i / ED_SLICES);
}
static void se_snap(void)                 /* the slice markers onto the hits (a third of a 16th at most: its own) */
{
    int i;
    uint32_t reach = se_len() / 32u / 3u;
    se_grid();
    for (i = 1; i < ED_SLICES; i++) {
        uint32_t h = se_hit_near(se.st.mk[i], reach);
        if (h > se.st.mk[i - 1] + 64u && h + 64u < se.st.mk[ED_SLICES])
            se.st.mk[i] = h;
    }
}
static void se_push(void)                 /* before an edit: undo can bring it back */
{
    if (se.nundo == 64)
        memmove(se.undo, se.undo + 1, sizeof se.undo[0] * 63), se.nundo--;
    se.undo[se.nundo++] = se.st;
    se.nredo = 0;
    se.dirty = 1;
    se.prev_stale = 1;
}
static se_state_t se_redo_stack[64];
static void se_undo(int redo)
{
    if (!redo && se.nundo) {
        se_redo_stack[se.nredo++ & 63] = se.st;
        se.st = se.undo[--se.nundo];
        toast("UNDO");
    } else if (redo && se.nredo) {
        se.undo[se.nundo++ & 63] = se.st;
        se.st = se_redo_stack[--se.nredo];
        toast("REDO");
    } else
        return;
    se.prev_stale = 1;
}
/* a tempo guess: a short file is a loop of whole bars (1, 2, 4 or 8; 85..180 BPM); a long one, the onsets'
 * strongest period between 85 and 180 BPM */
static float se_guess_bpm(uint32_t *bars_in_file)
{
    double secs = (double)se.n / se.rate;
    static const int B[] = {2, 4, 1, 8};
    int i;
    *bars_in_file = 0;
    if (secs < 24.0)
        for (i = 0; i < 4; i++) {
            double bpm = 240.0 * B[i] / secs;
            if (bpm >= 85.0 && bpm < 180.0) {
                *bars_in_file = (uint32_t)B[i];
                return (float)bpm;
            }
        }
    if (se.onset) {
        uint32_t nb = se.n / 256u, lag, best = 0, k;
        double bv = -1, hop = 256.0 / se.rate;
        for (lag = (uint32_t)(60.0 / 180.0 / hop); lag <= (uint32_t)(60.0 / 85.0 / hop) + 1u; lag++) {
            double s = 0;
            for (k = 0; k + lag < nb && k < 60u * se.rate / 256u; k++)
                s += se.onset[k] * se.onset[k + lag];
            if (s > bv)
                bv = s, best = lag;
        }
        if (best)
            return (float)(60.0 / (best * hop));
    }
    return 170.f;
}
static void se_set_bpm(float bpm)         /* END moves: the region two bars at this tempo */
{
    uint32_t n;
    if (bpm < 40.f)
        bpm = 40.f;
    n = (uint32_t)((se.st.one_bar ? 240.0 : 480.0) * se.rate / bpm);
    if (se.st.mk[0] + n > se.n)
        n = se.n - se.st.mk[0];
    {   /* the slice markers keep their places in the bar */
        uint32_t old = se_len(), i;
        for (i = 1; i < ED_SLICES; i++)
            se.st.mk[i] = se.st.mk[0] + (uint32_t)((uint64_t)(se.st.mk[i] - se.st.mk[0]) * n / (old ? old : 1));
    }
    se.st.mk[ED_SLICES] = se.st.mk[0] + n;
}
static void se_fresh(const char *name)    /* a new sample in: its first hit, two bars at its guessed tempo, on the hits */
{
    uint32_t bars, i, start = 0;
    float bpm;
    memset(&se.st, 0, sizeof se.st);
    se.st.level_on = 1;
    se.st.fade_ms = 2;
    for (i = 0; i < 12 && name[i] && name[i] != '.'; i++)
        se.st.name[i] = (char)toupper((unsigned char)name[i]);
    se_analyse();
    bpm = se_guess_bpm(&bars);
    if (!bars) {                          /* (a long file: its first hit, not the silence before it) */
        float pk = 0;
        for (i = 0; i < se.n; i++)
            pk = fabsf(se.src[i]) > pk ? fabsf(se.src[i]) : pk;
        for (i = 0; i < se.n && fabsf(se.src[i]) < 0.3f * pk; i++)
            ;
        start = se_hit_near(i, se.rate / 20u);
    }
    while (bpm < 85.f)
        bpm *= 2.f;
    while (bpm >= 180.f)
        bpm /= 2.f;
    se.st.mk[0] = start;
    se.st.mk[ED_SLICES] = start;
    if ((uint32_t)(480.0 * se.rate / bpm) > se.n - start)
        se.st.one_bar = 1;                /* (a 1-bar loop: played twice) */
    se_set_bpm(bpm);
    for (i = 0; i <= ED_SLICES; i++)
        if (i && i < ED_SLICES)
            se.st.mk[i] = se.st.mk[0];
    se_snap();
    se.nundo = se.nredo = 0;
    se.cur = 1;
    se.zoom = 1.f;
    se.dirty = 0;
    se.prev_stale = 1;
}

/* the region as the pack will have it, at the source's rate: the slices as edited, one bar twice, the edges faded,
 * levelled (prep_breaks.py's steps). n: its length */
static float *se_render(uint32_t *n)
{
    uint32_t len = se_len(), out_n = se.st.one_bar ? 2u * len : len, i, s;
    float *o = calloc(out_n ? out_n : 1, sizeof(float));
    if (!o || !len) {
        free(o);
        return 0;
    }
    for (s = 0; s < ED_SLICES; s++) {
        uint32_t a = se.st.mk[s], b = se.st.mk[s + 1], m = b - a, fade = se.rate / 1000u * 2u;
        float g = powf(10.f, se.st.gain[s] / 20.f);
        if (b <= a)
            continue;
        for (i = 0; i < m; i++) {
            float v = se.st.mute[s] ? 0.f : se.src[se.st.rev[s] ? b - 1u - i : a + i] * g;
            if ((se.st.rev[s] || se.st.mute[s]) && m > 2 * fade) {   /* (no click at a turned slice's ends) */
                if (i < fade)
                    v *= (float)i / fade;
                if (m - i < fade)
                    v *= (float)(m - i) / fade;
            }
            o[a - se.st.mk[0] + i] = v;
        }
    }
    if (se.st.one_bar)
        memcpy(o + len, o, len * sizeof(float));
    if (se.st.fade_ms) {
        uint32_t f = se.rate * se.st.fade_ms / 1000u;
        for (i = 0; i < f && i < out_n / 2u; i++) {
            float k = (float)i / f;
            o[i] *= k;
            o[out_n - 1u - i] *= k;
        }
    }
    if (se.st.level_on)
        level(o, out_n, se.rate, -16.f);
    else {
        float pk = 1e-9f;
        for (i = 0; i < out_n; i++)
            pk = fabsf(o[i]) > pk ? fabsf(o[i]) : pk;
        for (i = 0; i < out_n; i++)
            o[i] *= 0.98f / pk;
    }
    *n = out_n;
    return o;
}
static void se_preview_poll(void)         /* the voice's copy, made again once the edits pause */
{
    if (!se.prev_stale || SDL_GetTicks() - se.prev_t < 120u)
        return;
    {
        uint32_t n = 0;
        float *p = se_render(&n);
        int was = vo.on;
        double at = vo.pos;
        vo.on = 0;
        free(se.prev);
        se.prev = p, se.prev_n = n;
        se.prev_stale = 0;
        if (was && p && vo.loop) {         /* (the loop goes on in the new one) */
            vo.buf = p, vo.n = n, vo.rate = se.rate;
            vo.a = 0, vo.b = n;
            vo.pos = at < n ? at : 0;
            vo.on = 1;
        }
    }
}
static void se_play(int loop)
{
    uint32_t s = (uint32_t)(se.cur >= ED_SLICES ? ED_SLICES - 1 : se.cur);
    se.prev_stale = se.prev_stale || !se.prev;
    se.prev_t = 0;
    se_preview_poll();
    if (!se.prev)
        return;
    vo.on = 0;
    vo.buf = se.prev, vo.n = se.prev_n, vo.rate = se.rate;
    if (loop) {
        vo.a = 0, vo.b = se.prev_n, vo.loop = 1;
        vo.pos = 0;
    } else {
        vo.a = se.st.mk[s] - se.st.mk[0];
        vo.b = se.st.mk[s + 1] - se.st.mk[0];
        vo.pos = vo.a, vo.loop = 0;
    }
    vo.on = 1;
}

/* ------------------------------------------------------------------------------------------- into the pack --- */
static int se_to_pack(void)
{
    uint32_t n = 0, m = 0, rate, i;
    float *x = se_render(&n), *y;
    pb_break_t b;
    int at;
    if (!x)
        return -1;
    rate = break_rate((double)n / se.rate, (uint32_t)pref_quality);
    y = resample(x, n, se.rate, rate, &m);
    free(x);
    if (!y || !m || m > CH_PCM_MAX) {
        free(y);
        toast("TOO LONG FOR CHOPPAH");
        return -1;
    }
    memset(&b, 0, sizeof b);
    memcpy(b.name, se.st.name, 12);
    for (i = 0; i < 11 && b.name[i]; i++)
        ;
    if (!b.name[0])
        memcpy(b.name, "MY BREAK", 8);
    b.name[11] = 0;
    b.bpm = se_bpm() * (se.st.one_bar ? 1.f : 1.f);
    b.rate = rate, b.len = m, b.nslices = ED_SLICES;
    if (!(b.pcm = malloc(m * sizeof(int16_t)))) {
        free(y);
        return -1;
    }
    for (i = 0; i < m; i++) {
        float v = y[i] * 32767.f;
        b.pcm[i] = (int16_t)(v > 32767.f ? 32767 : v < -32768.f ? -32768 : lrintf(v));
    }
    free(y);
    for (i = 0; i <= ED_SLICES; i++) {    /* the markers, into the break's samples (one bar twice: its slices twice) */
        uint32_t src = se.st.one_bar ? (i < ED_SLICES ? se.st.mk[i % 8u * 2u] - se.st.mk[0] + (i >= 8u ? se_len() : 0u)
                                                      : 2u * se_len())
                                     : se.st.mk[i] - se.st.mk[0];
        b.slice[i] = (uint32_t)((uint64_t)src * m / n);
    }
    b.slice[0] = 0, b.slice[ED_SLICES] = m;
    for (i = 1; i <= ED_SLICES; i++)      /* (always rising) */
        if (b.slice[i] <= b.slice[i - 1])
            b.slice[i] = b.slice[i - 1] + 1u < m ? b.slice[i - 1] + 1u : m;
    if (se.from_pack >= 0 && se.from_pack < pack_n) {
        at = se.from_pack;
        free(pack[at].pcm), free(pack[at].raw);
    } else {
        if (pack_n >= PB_MAX) {
            free(b.pcm);
            toast("THE PACK IS FULL (16)");
            return -1;
        }
        at = pack_n++;
    }
    pack[at] = b;
    pack_dirty = 1;
    if (pack_split() < 0) {
        toast("IN THE PACK, BUT IT IS FULL: LOWER QUALITY OR TAKE ONE OUT");
    } else
        toast("%s IN THE PACK (%d)", b.name, at + 1);
    se.from_pack = at;
    se.dirty = 0;
    return 0;
}
static void se_send(void)                 /* the pack into CHOPPAH: its flash, then a fresh start with it */
{
    se_voice_stop();
    if (pack_write()) {
        toast("THE PACK DOES NOT FIT");
        return;
    }
    autosave_now("PACK SENT", 1);
    state_save(1);
    g_state_frozen = 1;
    g_restart = g_quit = 1;
    toast("PACK SENT: CHOPPAH STARTS AGAIN");
}

/* -------------------------------------------------------------------------------------------------- FILES --- */
static int ent_cmp(const void *a, const void *b)
{
    const char *x = *(char *const *)a, *y = *(char *const *)b;
    int dx = x[strlen(x) - 1] == '/', dy = y[strlen(y) - 1] == '/';
    if (dx != dy)
        return dy - dx;
    return strcasecmp(x, y);
}
static void files_scan(void)
{
    DIR *d;
    struct dirent *de;
    int cap = 0;
    list_free(se.ent, se.nent);
    se.ent = 0, se.nent = 0;
    se.sel = se.top = 0;
    if (!(d = opendir(se.dir)))
        return;
    while ((de = readdir(d))) {
        char p[2048], nm[300];
        struct stat sb;
        const char *x = strrchr(de->d_name, '.');
        if (de->d_name[0] == '.')
            continue;
        snprintf(p, sizeof p, "%s/%s", se.dir, de->d_name);
        if (stat(p, &sb))
            continue;
        if (S_ISDIR(sb.st_mode))
            snprintf(nm, sizeof nm, "%s/", de->d_name);
        else if (x && (!strcasecmp(x, ".wav") || !strcasecmp(x, ".mp3") || !strcasecmp(x, ".flac")))
            snprintf(nm, sizeof nm, "%s", de->d_name);
        else
            continue;
        if (se.nent == cap)
            se.ent = realloc(se.ent, (size_t)(cap = cap ? cap * 2 : 64) * sizeof *se.ent);
        se.ent[se.nent++] = strdup(nm);
    }
    closedir(d);
    if (se.nent)
        qsort(se.ent, (size_t)se.nent, sizeof *se.ent, ent_cmp);
}
static int files_at_root(void)
{
    const char *m = getenv("CHOPPAH_MUSIC");
    return !strcmp(se.dir, g_samples) || (m && !strcmp(se.dir, m));
}
static void se_load_file(const char *path, const char *name)
{
    uint32_t n = 0, rate = 0;
    float *f;
    toast("READING %s", name);
    draw_sig_last = 0;
    if (draw_frame())
        SDL_RenderPresent(g_ren);
    if (g_lock)
        SDL_UnlockMutex(g_lock);               /* (the decode touches nothing of CHOPPAH's: it plays on meanwhile) */
    f = decode(path, &n, &rate);
    if (g_lock)
        SDL_LockMutex(g_lock);
    if (!f || n < 1000) {
        free(f);
        toast("COULD NOT READ %s", name);
        return;
    }
    se_voice_stop();
    free(se.src);
    se.src = f, se.n = n, se.rate = rate;
    snprintf(se.file, sizeof se.file, "%s", name);
    se.from_pack = -1;
    se_fresh(name);
    se.view = EV_EDIT;
}
static void se_load_pack(int i)           /* a pack break back into the editor, as it is in the pack */
{
    pb_break_t *b = &pack[i];
    uint32_t k;
    se_voice_stop();
    free(se.src);
    if (!(se.src = malloc(b->len * sizeof(float))))
        return;
    for (k = 0; k < b->len; k++)
        se.src[k] = b->pcm[k] / 32768.f;
    se.n = b->len, se.rate = b->rate;
    snprintf(se.file, sizeof se.file, "PACK BREAK %d", i + 1);
    memset(&se.st, 0, sizeof se.st);
    memcpy(se.st.name, b->name, 12);
    se.st.level_on = 0;                   /* (levelled already when it went in) */
    for (k = 0; k <= ED_SLICES; k++)
        se.st.mk[k] = k < b->nslices ? b->slice[k] : b->len;
    if (b->nslices != ED_SLICES)
        se.st.mk[0] = 0, se.st.mk[ED_SLICES] = b->len, se_grid();
    se_analyse();
    se.from_pack = i;
    se.nundo = se.nredo = 0;
    se.cur = 1, se.zoom = 1.f, se.dirty = 0, se.prev_stale = 1;
    se.view = EV_EDIT;
}

/* ------------------------------------------------------------------------------------------------ opening --- */
static void editor_open(void)
{
    release_all();
    ui_mode = 2;
    if (!se.dir[0])
        snprintf(se.dir, sizeof se.dir, "%s", g_samples);
    files_scan();
    pack_read();
    se.view = se.src && se.view == EV_EDIT ? EV_EDIT : EV_FILES;
    se.ask = 0;
}
static void editor_close(void)
{
    se_voice_stop();
    ui_mode = 0;
}
static void editor_update(void)
{
    static uint32_t last;
    uint32_t now = SDL_GetTicks();
    float dt = last ? (now - last) / 1000.f : 0.f;
    last = now;
    if (ui_mode != 2)
        return;
    if (dt > 0.1f)
        dt = 0.1f;
    if (se.view == EV_EDIT && se.src) {
        /* the left stick moves the marker (faster the further), the right stick zooms */
        float lx = stick[0], ry = stick[3];
        uint32_t view = (uint32_t)(se_len() / se.zoom);
        if (lx != 0.f) {
            static float acc;
            int32_t lo = se.cur ? (int32_t)se.st.mk[se.cur - 1] + 32 : 0;
            int32_t hi = se.cur < ED_SLICES ? (int32_t)se.st.mk[se.cur + 1] - 32 : (int32_t)se.n;
            int32_t v;
            if (!se.prev_stale && !acc)
                se_push();
            acc += lx * fabsf(lx) * view * 0.6f * dt;
            v = (int32_t)se.st.mk[se.cur] + (int32_t)acc;
            acc -= (int32_t)acc;
            if (se.cur == 0)
                hi = (int32_t)se.st.mk[1] - 32;
            if (se.cur == ED_SLICES && v > (int32_t)se.n)
                v = (int32_t)se.n;
            se.st.mk[se.cur] = (uint32_t)(v < lo ? lo : v > hi ? hi : v);
            se.prev_stale = 1, se.prev_t = now, se.dirty = 1;
        }
        if (ry != 0.f) {
            se.zoom *= powf(4.f, ry * dt * 2.f);
            se.zoom = se.zoom < 1.f ? 1.f : se.zoom > 400.f ? 400.f : se.zoom;
        }
        se_preview_poll();
    }
}

/* ------------------------------------------------------------------------------------------------- the keys --- */
enum { TL_REV, TL_MUTE, TL_GAIN, TL_SNAPSTART, TL_GRID, TL_HITS, TL_BPM, TL_X2, TL_HALF, TL_ONEBAR, TL_LEVEL,
       TL_FADE, TL_NAME, TL_QUALITY, TL_N };
static const char *const TL_LABEL[TL_N] = {"REVERSE SLICE", "MUTE SLICE", "SLICE GAIN", "START ON THE HIT",
                                          "SLICES ON AN EVEN GRID", "SLICES ON THE HITS", "TEMPO", "TEMPO X2",
                                          "TEMPO / 2", "ONE BAR, PLAYED TWICE", "LEVEL LIKE CHOPPAH'S BREAKS",
                                          "FADE THE EDGES", "NAME", "PACK QUALITY"};
static int se_slice(void) { return se.cur >= ED_SLICES ? ED_SLICES - 1 : se.cur; }
static void se_move(int32_t d)            /* the marker selected, d samples */
{
    int32_t lo = se.cur ? (int32_t)se.st.mk[se.cur - 1] + 32 : 0;
    int32_t hi = se.cur < ED_SLICES ? (int32_t)se.st.mk[se.cur + 1] - 32 : (int32_t)se.n;
    int32_t v = (int32_t)se.st.mk[se.cur] + d;
    if (se.cur == ED_SLICES && hi > (int32_t)se.n)
        hi = (int32_t)se.n;
    se_push();
    se.st.mk[se.cur] = (uint32_t)(v < lo ? lo : v > hi ? hi : v);
    se.prev_t = SDL_GetTicks();
}
static void tool_change(int t, int d)
{
    int s = se_slice();
    switch (t) {
    case TL_REV:
        se_push();
        se.st.rev[s] ^= 1u;
        toast("SLICE %d %s", s + 1, se.st.rev[s] ? "REVERSED" : "FORWARD");
        break;
    case TL_MUTE:
        se_push();
        se.st.mute[s] ^= 1u;
        toast("SLICE %d %s", s + 1, se.st.mute[s] ? "MUTED" : "ON");
        break;
    case TL_GAIN:
        if ((d > 0 && se.st.gain[s] < 12) || (d < 0 && se.st.gain[s] > -24)) {
            se_push();
            se.st.gain[s] += (int8_t)(d > 0 ? 1 : -1);
        }
        break;
    case TL_SNAPSTART:
        se_push();
        {
            uint32_t h = se_hit_near(se.st.mk[0], se.rate / 20u), n = se_len();
            if (h + n <= se.n) {
                int i;
                int32_t sh = (int32_t)h - (int32_t)se.st.mk[0];
                for (i = 0; i <= ED_SLICES; i++)
                    se.st.mk[i] = (uint32_t)((int32_t)se.st.mk[i] + sh);
            }
        }
        break;
    case TL_GRID:
        se_push();
        se_grid();
        break;
    case TL_HITS:
        se_push();
        se_snap();
        break;
    case TL_BPM:
        se_push();
        se_set_bpm(roundf(se_bpm() * 10.f + (float)(d * (p_held[P_R1] ? 10 : 1))) / 10.f);
        break;
    case TL_X2:
        se_push();
        se_set_bpm(se_bpm() * 2.f);
        break;
    case TL_HALF:
        se_push();
        se_set_bpm(se_bpm() / 2.f);
        break;
    case TL_ONEBAR: {
        float bpm = se_bpm();
        se_push();
        se.st.one_bar ^= 1u;
        se_set_bpm(bpm);
        break;
    }
    case TL_LEVEL:
        se_push();
        se.st.level_on ^= 1u;
        break;
    case TL_FADE: {
        static const uint8_t F[] = {0, 2, 5, 10, 20};
        int k;
        for (k = 0; k < 5 && F[k] != se.st.fade_ms; k++)
            ;
        se_push();
        se.st.fade_ms = F[(k + (d < 0 ? 4 : 1)) % 5];
        break;
    }
    case TL_NAME:
        se.view = EV_NAME, se.nsel = 0;
        break;
    case TL_QUALITY:
        pref_quality = pref_quality == 22050 ? (d < 0 ? 11025 : 16000) : pref_quality == 16000 ? (d < 0 ? 22050 : 11025)
                                                                                                : (d < 0 ? 16000 : 22050);
        prefs_save();
        break;
    }
}
static void editor_press(int p)
{
    if (se.ask) {                         /* a question: A yes, B no (X: the third answer) */
        int a = se.ask;
        se.ask = 0;
        if (a == 1 && p == P_A)
            se_send();
        else if (a == 1 && p == P_X) {
            pack_read();
            editor_close();
        } else if (a == 2 && p == P_A && se.psel < pack_n) {
            free(pack[se.psel].pcm), free(pack[se.psel].raw);
            memmove(pack + se.psel, pack + se.psel + 1, sizeof pack[0] * (size_t)(pack_n - se.psel - 1));
            pack_n--;
            pack_dirty = 1;
            if (se.psel >= pack_n && se.psel)
                se.psel--;
        } else if (a == 3 && p == P_A) {
            se_voice_stop();
            se.view = se.back_view;
        }
        return;
    }
    switch (se.view) {
    case EV_FILES:
    case EV_PACK:
        if (p == P_L1 || p == P_R1) {
            se.view = se.view == EV_FILES ? EV_PACK : EV_FILES;
            return;
        }
        if (p == P_B && (se.view == EV_PACK || files_at_root())) {
            if (pack_dirty)
                se.ask = 1;
            else
                editor_close();
            return;
        }
        if (p == P_START && se.view == EV_PACK) {
            if (pack_dirty)
                se_send();
            else
                toast("CHOPPAH HAS THIS PACK ALREADY");
            return;
        }
        if (p == P_SELECT) {
            editor_close();
            return;
        }
        if (se.view == EV_FILES) {
            if (p == P_UP && se.nent)
                se.sel = (se.sel + se.nent - 1) % se.nent;
            else if (p == P_DOWN && se.nent)
                se.sel = (se.sel + 1) % se.nent;
            else if (p == P_LEFT && se.nent)
                se.sel = se.sel > 10 ? se.sel - 10 : 0;
            else if (p == P_RIGHT && se.nent)
                se.sel = se.sel + 10 < se.nent ? se.sel + 10 : se.nent - 1;
            else if (p == P_Y) {          /* the other folder: samples / music */
                const char *m = getenv("CHOPPAH_MUSIC");
                snprintf(se.dir, sizeof se.dir, "%s", !strcmp(se.dir, g_samples) && m ? m : g_samples);
                files_scan();
            } else if (p == P_B) {        /* up a folder */
                char *s = strrchr(se.dir, '/');
                if (s && s != se.dir)
                    *s = 0;
                files_scan();
            } else if (p == P_A && se.nent) {
                char path[2400];
                const char *e = se.ent[se.sel];
                if (e[strlen(e) - 1] == '/') {
                    snprintf(path, sizeof path, "%s/%.*s", se.dir, (int)strlen(e) - 1, e);
                    snprintf(se.dir, sizeof se.dir, "%s", path);
                    files_scan();
                } else {
                    snprintf(path, sizeof path, "%s/%s", se.dir, e);
                    se_load_file(path, e);
                }
            } else if (p == P_X && se.src)
                se.view = EV_EDIT;
        } else {
            if (p == P_UP && pack_n)
                se.psel = (se.psel + pack_n - 1) % pack_n;
            else if (p == P_DOWN && pack_n)
                se.psel = (se.psel + 1) % pack_n;
            else if ((p == P_L2 || p == P_R2) && pack_n > 1) {   /* move it up / down the pack */
                int to = p == P_L2 ? se.psel - 1 : se.psel + 1;
                if (to >= 0 && to < pack_n) {
                    pb_break_t t = pack[to];
                    pack[to] = pack[se.psel], pack[se.psel] = t;
                    se.psel = to;
                    pack_dirty = 1;
                }
            } else if (p == P_X && pack_n)
                se.ask = 2;
            else if (p == P_A && pack_n)
                se_load_pack(se.psel);
            else if (p == P_Y && pack_n) {   /* hear it */
                pb_break_t *b = &pack[se.psel];
                static float *buf;
                uint32_t k;
                se_voice_stop();
                free(buf);
                if ((buf = malloc(b->len * sizeof(float)))) {
                    for (k = 0; k < b->len; k++)
                        buf[k] = b->pcm[k] / 32768.f;
                    vo.buf = buf, vo.n = b->len, vo.rate = b->rate, vo.a = 0, vo.b = b->len, vo.pos = 0, vo.loop = 1, vo.on = 1;
                }
            } else if (p == P_B)
                se_voice_stop();
        }
        return;
    case EV_EDIT: {
        uint32_t view = (uint32_t)(se_len() / se.zoom), step = view / 300u ? view / 300u : 1u;
        if (p_held[P_R1])
            step *= 10u;
        if (p_held[P_L1])
            step = se.rate / 1000u ? se.rate / 1000u : 1u;   /* (L1: exactly 1 ms) */
        switch (p) {
        case P_LEFT: se_move(-(int32_t)step); break;
        case P_RIGHT: se_move((int32_t)step); break;
        case P_UP: se.cur = se.cur > 0 ? se.cur - 1 : ED_SLICES; break;
        case P_DOWN: se.cur = se.cur < ED_SLICES ? se.cur + 1 : 0; break;
        case P_A: se_play(0); break;
        case P_X:
            if (vo.on && vo.loop)
                se_voice_stop();
            else
                se_play(1);
            break;
        case P_Y: tool_change(TL_HITS, 1); toast("SLICES ON THE HITS"); break;
        case P_L2: se_undo(0); break;
        case P_R2: se_undo(1); break;
        case P_SELECT: se.view = EV_TOOLS; break;
        case P_START: se_to_pack(); break;
        case P_B:
            se.back_view = se.from_pack >= 0 ? EV_PACK : EV_FILES;
            if (se.dirty)
                se.ask = 3;
            else {
                se_voice_stop();
                se.view = se.back_view;
            }
            break;
        }
        return;
    }
    case EV_TOOLS:
        if (p == P_UP)
            se.tsel = (se.tsel + TL_N - 1) % TL_N;
        else if (p == P_DOWN)
            se.tsel = (se.tsel + 1) % TL_N;
        else if (p == P_LEFT || p == P_RIGHT)
            tool_change(se.tsel, p == P_LEFT ? -1 : 1);
        else if (p == P_A)
            tool_change(se.tsel, 1);
        else if (p == P_X)
            se_play(1);
        else if (p == P_B || p == P_SELECT)
            se.view = EV_EDIT;
        else if (p == P_L2)
            se_undo(0);
        else if (p == P_R2)
            se_undo(1);
        return;
    case EV_NAME: {
        static const char CH[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-.#";
        char *c = &se.st.name[se.nsel];
        const char *at = strchr(CH, *c ? *c : ' ');
        int k = at ? (int)(at - CH) : 0, n = (int)sizeof CH - 1;
        if (p == P_UP || p == P_DOWN) {
            se_push();
            *c = CH[(k + (p == P_UP ? n - 1 : 1)) % n];
        } else if (p == P_LEFT)
            se.nsel = se.nsel ? se.nsel - 1 : 0;
        else if (p == P_RIGHT)
            se.nsel = se.nsel < 10 ? se.nsel + 1 : 10;
        else if (p == P_A || p == P_B || p == P_START) {
            int i, end = 0;
            for (i = 0; i < 11; i++)              /* (a gap inside is a space, the end is the end) */
                if (se.st.name[i] && se.st.name[i] != ' ')
                    end = i + 1;
            for (i = 0; i < 12; i++)
                se.st.name[i] = i < end ? (se.st.name[i] ? se.st.name[i] : ' ') : 0;
            se.view = EV_TOOLS;
        }
        return;
    }
    }
}
static void editor_release(int p) { (void)p; }

/* ---------------------------------------------------------------------------------------------------- drawing --- */
static void wave(SDL_Rect r, uint32_t a, uint32_t b, col_t c, col_t c_sel, uint32_t sa, uint32_t sb)
{                                         /* the sample from a to b in r; sa..sb in c_sel */
    int x;
    double per = (double)(b - a) / r.w;
    int mid = r.y + r.h / 2;
    for (x = 0; x < r.w; x++) {
        uint32_t i0 = a + (uint32_t)(x * per), i1 = a + (uint32_t)((x + 1) * per), i;
        float pk = 0;
        if (i1 <= i0)
            i1 = i0 + 1;
        if (per > 512 && se.peak) {
            for (i = i0 / 256u; i <= i1 / 256u && i < se.n / 256u + 1u; i++)
                pk = se.peak[i] > pk ? se.peak[i] : pk;
        } else
            for (i = i0; i < i1 && i < se.n; i++)
                pk = fabsf(se.src[i]) > pk ? fabsf(se.src[i]) : pk;
        {
            int hgt = (int)(pk * r.h / 2);
            if (hgt < 1)
                hgt = 1;
            fill(r.x + x, mid - hgt, 1, 2 * hgt, i0 >= sa && i0 < sb ? c_sel : c);
        }
    }
}
static void help(int x, int y, int w, int si, const char *s)
{
    text_fit(0, si, x, y, w, s, COL_GRAY, 0);
}
static void editor_draw(void)
{
    int W = g_w, H = g_h, pad = W / 60 > 4 ? W / 60 : 4, hh = H / 14 > 24 ? H / 14 : 24, i;
    int ts = fsize(hh * 62 / 100), ss = fsize(hh * 40 / 100), ls = fsize(hh * 48 / 100);
    char t[200];
    SDL_SetRenderDrawColor(g_ren, COL_BG.r, COL_BG.g, COL_BG.b, 255);
    SDL_RenderClear(g_ren);
    /* the header: where we are */
    fill(0, 0, W, hh, COL_BLOCK);
    {
        static const char *const VN[] = {"FILES", "PACK", "EDIT", "EDIT", "EDIT", ""};
        int x = pad, v = se.view == EV_TOOLS || se.view == EV_NAME ? EV_EDIT : se.view;
        x += text(1, ts, x, (hh - font_of(1, ts)->h) / 2, "SAMPLES", COL_HI, 0) + pad;
        for (i = 0; i < 3; i++) {
            int w = txt_w(1, ls, VN[i]) + pad;
            if (i == v)
                fill(x - pad / 2, hh / 6, w, hh * 2 / 3, COL_HI);
            text(1, ls, x, (hh - font_of(1, ls)->h) / 2, VN[i], i == v ? COL_BG : (i == 2 && !se.src ? COL_DIM : COL_GRAY), 0);
            x += w + pad / 2;
        }
        snprintf(t, sizeof t, "PACK %d  %u / 344 KB%s", pack_n, pack_used() / 1024u, pack_dirty ? "  NOT SENT" : "");
        text(0, ss, W - pad, (hh - font_of(0, ss)->h) / 2, t, pack_split() < 0 ? COL_WARN : pack_dirty ? COL_AMB : COL_GRAY, 2);
    }
    if (se.view == EV_FILES || se.view == EV_PACK) {
        int rh = H / 15 > 22 ? H / 15 : 22, y0 = hh + pad, rows = (H - y0 - hh - pad) / rh, k;
        if (se.view == EV_FILES) {
            text_fit(0, ss, pad, y0, W - 2 * pad, se.dir, COL_GRAY, 0);
            y0 += font_of(0, ss)->h + pad / 2;
            rows = (H - y0 - hh - pad) / rh;
            if (se.sel < se.top)
                se.top = se.sel;
            if (se.sel >= se.top + rows)
                se.top = se.sel - rows + 1;
            if (!se.nent)
                text_fit(1, ls, W / 2, y0 + rh, W - 2 * pad, "NO SAMPLES HERE: PUT WAV, MP3 OR FLAC FILES IN THIS FOLDER",
                         COL_AMB, 1);
            for (k = 0; k < rows && se.top + k < se.nent; k++) {
                int e = se.top + k, y = y0 + k * rh;
                const char *nm = se.ent[e];
                if (e == se.sel)
                    fill(pad, y, W - 2 * pad, rh, COL_HI);
                text_fit(nm[strlen(nm) - 1] == '/', fsize(rh * 55 / 100), pad + rh / 3, y + (rh - font_of(0, fsize(rh * 55 / 100))->h) / 2,
                         W - 2 * pad - rh, nm, e == se.sel ? COL_BG : nm[strlen(nm) - 1] == '/' ? COL_AMB : COL_WHITE, 0);
            }
            help(pad, H - hh + (hh - font_of(0, ss)->h) / 2, W - 2 * pad, ss,
                 "A OPEN   B UP / LEAVE   Y SAMPLES / MUSIC   X BACK TO THE EDIT   L1 R1 PACK   SELECT CHOPPAH");
        } else {
            uint32_t used = pack_used(), cap = pack_cap(0) + pack_cap(1);
            int bw = W - 2 * pad;
            fill(pad, y0, bw, rh / 3, COL_DIM);
            fill(pad, y0, (int)((uint64_t)bw * (used < cap ? used : cap) / cap), rh / 3, pack_split() < 0 ? COL_WARN : COL_HI);
            fill(pad + (int)((uint64_t)bw * pack_cap(0) / cap), y0 - 2, 2, rh / 3 + 4, COL_BG);
            y0 += rh / 2;
            text(0, ss, pad, y0, "YOUR BREAKS COME FIRST, THEN CHOPPAH'S OWN SIX", COL_GRAY, 0);
            y0 += font_of(0, ss)->h + pad / 2;
            rows = (H - y0 - hh - pad) / rh;
            if (!pack_n)
                text_fit(1, ls, W / 2, y0 + rh, W - 2 * pad, "THE PACK IS EMPTY: OPEN A SAMPLE IN FILES, START PUTS IT HERE",
                         COL_AMB, 1);
            for (k = 0; k < rows && k < pack_n; k++) {
                int y = y0 + k * rh, sel = k == se.psel, si = fsize(rh * 55 / 100);
                pb_break_t *b = &pack[k];
                char nm[13];
                memcpy(nm, b->name, 12);
                nm[12] = 0;
                if (sel)
                    fill(pad, y, W - 2 * pad, rh, COL_HI);
                snprintf(t, sizeof t, "%2d  %s", k + 1, nm);
                text(1, si, pad + rh / 3, y + (rh - font_of(1, si)->h) / 2, t, sel ? COL_BG : COL_WHITE, 0);
                snprintf(t, sizeof t, "%.1f BPM   %.1f KHZ   %u KB", b->bpm, b->rate / 1000.f, (b->len + 1u) / 2u / 1024u);
                text(0, si, W - pad - rh / 3, y + (rh - font_of(0, si)->h) / 2, t, sel ? COL_BG : COL_GRAY, 2);
            }
            help(pad, H - hh + (hh - font_of(0, ss)->h) / 2, W - 2 * pad, ss,
                 "A EDIT   Y HEAR   X DELETE   L2 R2 MOVE   START SEND TO CHOPPAH   B LEAVE");
        }
    } else if (se.src) {
        /* EDIT: the whole file, the region zoomed, the slices; a strip of values; the tools on top when open */
        int ov_y = hh + pad / 2, ov_h = H / 9, mv_y = ov_y + ov_h + pad, mv_h = H * 40 / 100;
        uint32_t a = se.st.mk[0], b = se.st.mk[ED_SLICES], len = se_len(), view = (uint32_t)(len / se.zoom), va, vb;
        SDL_Rect ov = {pad, ov_y, W - 2 * pad, ov_h}, mv = {pad, mv_y, W - 2 * pad, mv_h};
        uint32_t cur_at = se.st.mk[se.cur];
        /* the overview: the file, the region lit */
        fill(ov.x, ov.y, ov.w, ov.h, COL_BLOCK);
        wave(ov, 0, se.n, COL_DIM, COL_AMB, a, b);
        /* the main view: around the marker selected */
        if (view < 64)
            view = 64;
        if (se.zoom <= 1.001f) {
            uint32_t m = len / 16u;
            va = a > m ? a - m : 0;
            vb = b + m < se.n ? b + m : se.n;
        } else {
            va = cur_at > view / 2 ? cur_at - view / 2 : 0;
            vb = va + view;
            if (vb > se.n)
                vb = se.n, va = vb > view ? vb - view : 0;
        }
        fill(mv.x, mv.y, mv.w, mv.h, COL_BLOCK);
        {   /* the slices: every other one shaded, the selected one lit, muted / reversed marked */
            int s;
            for (s = 0; s < ED_SLICES; s++) {
                uint32_t sa = se.st.mk[s], sb = se.st.mk[s + 1];
                int x0, x1;
                if (sb <= va || sa >= vb)
                    continue;
                x0 = mv.x + (int)((double)((sa > va ? sa : va) - va) * mv.w / (vb - va));
                x1 = mv.x + (int)((double)((sb < vb ? sb : vb) - va) * mv.w / (vb - va));
                if (s & 1)
                    fill(x0, mv.y, x1 - x0, mv.h, mixc(COL_BLOCK, COL_BG, 0.5f));
                if (se.st.mute[s])
                    fill(x0, mv.y + mv.h - 6, x1 - x0, 6, COL_WARN);
                if (se.st.rev[s])
                    fill(x0, mv.y, x1 - x0, 6, COL_AMB);
            }
            {
                int ws = se_slice();
                wave(mv, va, vb, COL_GRAY, COL_HI, se.st.mk[ws], se.st.mk[ws + 1]);
            }
            /* outside the region: dark */
            if (a > va)
                fill_a(mv.x, mv.y, (int)((double)(a - va) * mv.w / (vb - va)), mv.h, COL_BG, 170);
            if (b < vb) {
                int x = mv.x + (int)((double)(b - va) * mv.w / (vb - va));
                fill_a(x, mv.y, mv.x + mv.w - x, mv.h, COL_BG, 170);
            }
            for (s = 0; s <= ED_SLICES; s++) {
                uint32_t m = se.st.mk[s];
                int x, sel = s == se.cur, n = fsize(mv.h / 9);
                if (m < va || m > vb)
                    continue;
                x = mv.x + (int)((double)(m - va) * mv.w / (vb - va));
                fill(x - (sel ? 1 : 0), mv.y, sel ? 3 : 1, mv.h, sel ? COL_WHITE : s == 0 || s == ED_SLICES ? COL_HI : COL_AMB);
                snprintf(t, sizeof t, "%s", s == 0 ? "START" : s == ED_SLICES ? "END" : "");
                if (!t[0])
                    snprintf(t, sizeof t, "%d", s + 1);
                if (s < ED_SLICES || 1)
                    text(sel, n, x + 3, mv.y + 2, s == ED_SLICES ? "END" : t, sel ? COL_WHITE : COL_GRAY, s == ED_SLICES ? 2 : 0);
            }
            if (vo.on) {                  /* the voice's place */
                double at = se.st.mk[0] + fmod(vo.pos, (double)(len ? len : 1));
                if (at >= va && at <= vb)
                    fill(mv.x + (int)((at - va) * mv.w / (vb - va)), mv.y, 2, mv.h, COL_WHITE);
            }
            {   /* and in the overview */
                int x = ov.x + (int)((double)cur_at * ov.w / se.n);
                fill(x, ov.y, 1, ov.h, COL_WHITE);
                frame(ov.x + (int)((double)va * ov.w / se.n), ov.y, (int)((double)(vb - va) * ov.w / se.n) + 1, ov.h, 1, COL_GRAY);
            }
        }
        /* the values */
        {
            int y = mv_y + mv_h + pad, cw = (W - 2 * pad) / 4, vs = fsize(hh * 70 / 100), s = se_slice();
            char nm[13];
            const char *L4[4] = {"TEMPO (2 BARS)", "SELECTED", "SLICE", "NAME"};
            char V4[4][48];
            memcpy(nm, se.st.name, 12);
            nm[12] = 0;
            snprintf(V4[0], 48, "%.2f%s", se_bpm(), se.st.one_bar ? " x2" : "");
            if (se.cur == 0 || se.cur == ED_SLICES)
                snprintf(V4[1], 48, "%s %.3f S", se.cur ? "END" : "START", (double)cur_at / se.rate);
            else
                snprintf(V4[1], 48, "MARK %d %+.0f MS", se.cur + 1,
                         ((double)cur_at - (se.st.mk[0] + (double)len * se.cur / ED_SLICES)) * 1000.0 / se.rate);
            snprintf(V4[2], 48, "%d%s%s%s", s + 1, se.st.rev[s] ? " REV" : "", se.st.mute[s] ? " MUTE" : "",
                     se.st.gain[s] ? "" : "");
            if (se.st.gain[s])
                snprintf(V4[2] + strlen(V4[2]), 48 - strlen(V4[2]), " %+dDB", se.st.gain[s]);
            snprintf(V4[3], 48, "%s", nm[0] ? nm : "(NONE)");
            for (i = 0; i < 4; i++) {
                text(0, ss, pad + i * cw, y, L4[i], COL_AMB, 0);
                text_fit(1, vs, pad + i * cw, y + font_of(0, ss)->h, cw - pad, V4[i], COL_WHITE, 0);
            }
            y += font_of(0, ss)->h + font_of(1, vs)->h + pad;
            snprintf(t, sizeof t, "%s   %.1f S OF %.1f S   %u HZ   %s%s", se.file, (double)len / se.rate,
                     (double)se.n / se.rate, se.rate, se.st.level_on ? "LEVELLED" : "AS IT IS",
                     se.from_pack >= 0 ? "   (A PACK BREAK)" : "");
            text_fit(0, ss, pad, y, W - 2 * pad, t, COL_GRAY, 0);
            y += font_of(0, ss)->h + pad / 2;
            help(pad, y, W - 2 * pad, ss, "UP DN MARK   LT RT MOVE (R1 X10, L1 1 MS)   L STICK SLIDE   R STICK ZOOM");
            y += font_of(0, ss)->h;
            help(pad, y, W - 2 * pad, ss, "A SLICE   X LOOP   Y ON THE HITS   L2 UNDO R2 REDO   SELECT TOOLS");
            y += font_of(0, ss)->h;
            help(pad, y, W - 2 * pad, ss, se.from_pack >= 0 ? "START UPDATE IN THE PACK   B BACK" : "START INTO THE PACK   B BACK");
        }
        if (se.view == EV_TOOLS || se.view == EV_NAME) {   /* the tools, over the values */
            int w = W * 70 / 100, rh = H / 17 > 20 ? H / 17 : 20, h = rh * (TL_N + 1), x = (W - w) / 2, y = H - h - pad, k;
            if (y < hh)
                y = hh, rh = (H - hh - pad) / (TL_N + 1), h = rh * (TL_N + 1);
            fill_a(0, 0, W, H, COL_BG, 120);
            fill(x, y, w, h, COL_BG);
            frame(x, y, w, h, 2, COL_HI);
            text(1, fsize(rh * 60 / 100), x + rh / 3, y + 2, "TOOLS", COL_HI, 0);
            text(0, fsize(rh * 42 / 100), x + w - rh / 3, y + 4, "LT RT CHANGE   A DO   X LOOP   B DONE", COL_GRAY, 2);
            for (k = 0; k < TL_N; k++) {
                int ry = y + rh * (k + 1), sel = k == se.tsel, s = se_slice(), si = fsize(rh * 56 / 100);
                char v[48] = "";
                if (sel)
                    fill(x + 2, ry, w - 4, rh, COL_HI);
                switch (k) {
                case TL_REV: snprintf(v, sizeof v, "SLICE %d: %s", s + 1, se.st.rev[s] ? "ON" : "OFF"); break;
                case TL_MUTE: snprintf(v, sizeof v, "SLICE %d: %s", s + 1, se.st.mute[s] ? "ON" : "OFF"); break;
                case TL_GAIN: snprintf(v, sizeof v, "< %+d DB >", se.st.gain[s]); break;
                case TL_BPM: snprintf(v, sizeof v, "< %.1f >", se_bpm()); break;
                case TL_ONEBAR:
                case TL_LEVEL: snprintf(v, sizeof v, "%s", (k == TL_ONEBAR ? se.st.one_bar : se.st.level_on) ? "ON" : "OFF"); break;
                case TL_FADE: snprintf(v, sizeof v, "< %d MS >", se.st.fade_ms); break;
                case TL_QUALITY: snprintf(v, sizeof v, "< %.2f KHZ >", pref_quality / 1000.f); break;
                case TL_NAME: {
                    char nm[13];
                    memcpy(nm, se.st.name, 12);
                    nm[12] = 0;
                    snprintf(v, sizeof v, "%s", nm);
                    break;
                }
                }
                text(1, si, x + rh / 2, ry + (rh - font_of(1, si)->h) / 2, TL_LABEL[k], sel ? COL_BG : COL_WHITE, 0);
                text(1, si, x + w - rh / 2, ry + (rh - font_of(1, si)->h) / 2, v, sel ? COL_BG : COL_AMB, 2);
            }
            if (se.view == EV_NAME) {     /* the name, letter by letter */
                int cw = W / 16, bx = (W - cw * 11) / 2, by = H / 2 - cw, k2, si = fsize(cw * 80 / 100);
                fill(bx - pad, by - pad, cw * 11 + 2 * pad, cw * 2 + 2 * pad, COL_BG);
                frame(bx - pad, by - pad, cw * 11 + 2 * pad, cw * 2 + 2 * pad, 2, COL_HI);
                for (k2 = 0; k2 < 11; k2++) {
                    char c[2] = {se.st.name[k2] ? se.st.name[k2] : ' ', 0};
                    fill(bx + k2 * cw + 2, by, cw - 4, cw, k2 == se.nsel ? COL_HI : COL_BLOCK);
                    text(1, si, bx + k2 * cw + cw / 2, by + (cw - font_of(1, si)->h) / 2, c, k2 == se.nsel ? COL_BG : COL_WHITE, 1);
                }
                text(0, fsize(cw * 40 / 100), W / 2, by + cw + pad / 2, "UP DN LETTER   LT RT MOVE   A DONE", COL_GRAY, 1);
            }
        }
    }
    if (se.ask) {                         /* a question over it all */
        static const char *const Q[4][2] = {{"", ""},
                                            {"SEND THE PACK TO CHOPPAH NOW?", "A SEND (CHOPPAH STARTS AGAIN)   X DISCARD THE CHANGES   B KEEP EDITING"},
                                            {"DELETE THIS BREAK FROM THE PACK?", "A DELETE   B KEEP IT"},
                                            {"LEAVE WITHOUT PUTTING IT IN THE PACK?", "A LEAVE (THE EDIT IS LOST)   B STAY"}};
        int w = W * 86 / 100, h = H / 4, x = (W - w) / 2, y = (H - h) / 2;
        fill_a(0, 0, W, H, COL_BG, 160);
        fill(x, y, w, h, COL_BG);
        frame(x, y, w, h, 2, COL_HI);
        text_fit(1, ts, W / 2, y + h / 4, w - 2 * pad, Q[se.ask][0], COL_WHITE, 1);
        text_fit(0, ss, W / 2, y + h * 60 / 100, w - 2 * pad, Q[se.ask][1], COL_HI, 1);
    }
}

/* the test mode: "editor=FILE" opens a sample straight in the editor, "editor=tools" the tools, "editor=pack" the pack */
static void editor_test(const char *what)
{
    if (!strcmp(what, "tools"))
        se.view = EV_TOOLS;
    else if (!strcmp(what, "pack"))
        se.view = EV_PACK;
    else if (!strcmp(what, "files"))
        se.view = EV_FILES;
    else if (!strcmp(what, "add"))
        se_to_pack();
    else if (!strcmp(what, "send"))
        se_send();
    else if (!strcmp(what, "loop"))
        se_play(1);
    else {
        const char *s = strrchr(what, '/');
        editor_open();
        se_load_file(what, s ? s + 1 : what);
    }
}
