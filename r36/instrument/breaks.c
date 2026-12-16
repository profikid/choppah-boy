/* SPDX-License-Identifier: MPL-2.0 */
/* CHOPPAH BOY: the breaks (the pack's, then the built-in ones), each pack break's own settings, the split of two, and a
 * break ready to play. (Part of main.c's unity build.) */
#include "bank_format.h"
#define CH_PCM_MAX 106496u               /* the longest break, samples: two bars at 99.4 BPM and up, 44.1 kHz */
/* ------------------------------------------------------- the pack's own state --- */
/* OBJ_MQ: each pack break's LOOP settings, the layer as ARP edits it, the pack's effect pads and keys (the pack's own
 * when it came). Its first 84 bytes after the magic were MATHCORE's chain and black keys (removed 6 Dec 2026): kept
 * as reserved so every save before still loads. (OBJ_MC, MATHCORE's scenes, is no longer read or written.) */
#define MQ_MAGIC 0x3151434Du             /* "MCQ1" */
typedef struct {
    uint8_t level;                       /* 0..100 */
    int8_t filter;                       /* -50 .. +50 */
    uint8_t quant, wstart, wbars, au;    /* when it starts; the window (wbars 0: all); on when PLAY starts */
    uint8_t rsv[2];
} ly_lset_t;
typedef struct {
    uint8_t level, mode, choke, quant;
    int8_t pitch;                        /* -24..24 */
    uint8_t decay, cut, rsv;             /* 0..31; the break silent under it */
} ly_sset_t;
typedef struct {
    uint32_t magic;
    uint8_t rsv_mc0;                     /* (MATHCORE's chain until 6 Dec 2026, as rsv_mc: reserved) */
    uint8_t tag[3];                      /* the pack these were made with: its id, hashed (pk_core) */
    uint8_t rsv_mc[80];
    bank_sset_t ss[BANK_SLOTS];          /* (1.7, PRD_PACKS PS-003, PE-001) each pack break's settings as edited on
                                          * HOME's LOOP: the pack's own (its SSET) when it came, saved with SAVE */
    /* the layer as ARP edits it, and the pack's effect pads, the pack's own when
     * it came (ly_from_pack); a 1.7 save loads into the front (MQ_SIZE_17) */
    uint8_t ly_pads;                     /* 1: ARP plays the pack's pads below (while the pack is on), 0: CHOPPAH's own */
    uint8_t ly_rsv[3];                   /* [0] the layer's signature (pk_take), [1] the pack's theme, [2] PK_OFF */
    ly_lset_t lset[BRK_LY_LOOPS];
    ly_sset_t sset[BRK_LY_SHOTS];
    brk_fxslot_t pfx[NPFX];              /* (rsv[0]: the pad's TARGET, PAD_TO_*: LY-035) */
    brk_fxx_t pfxx[NPFX];
    /*  the black keys' loop or shot as PRESETS set it on the FM-1: its index + 1 (0: the pack's map) */
    uint8_t ly_key[NPFX];
    uint8_t ly_rsv2;
} mq_t;
static mq_t mq;
#define MQ_SIZE_16 88u                   /* the queue as 1.5.5 - 1.6 saved it: it loads into the front */
#define MQ_SIZE_17 offsetof(mq_t, ly_pads)   /* as 1.7 saved it (728 B): the layer from the pack */
#define MQ_SIZE_18 offsetof(mq_t, ly_key)    /* as 1.8 saved it (1508 B): the keys the pack's */
enum { PAD_TO_MIX, PAD_TO_LAYER, PAD_TO_BREAK, PAD_TO_N };   /* an effect pad's TARGET (LY-035, slot rsv[0]) */
_Static_assert(offsetof(mq_t, ly_pads) == 728u && sizeof(mq_t) == 1520u, "the pack's state keeps its layout: it is saved");
static uint8_t roles_now[BRK_MAX_SLICES];   /* the Slice Map of the break playing (heard: roles_hear) */
static void ss_defaults(bank_sset_t *s)   /* a break as it is: the whole loop, no change */
{
    uint32_t k;
    uint8_t *z = (uint8_t *)s;
    for (k = 0; k < sizeof *s; k++)
        z[k] = 0u;
    s->loop_steps = 32u;
    for (k = 0; k < 32u; k++)
        s->roles[k] = 0xFFu;
}
static void mq_defaults(void)
{
    uint32_t i;
    uint8_t *z = (uint8_t *)&mq;
    for (i = 0; i < sizeof mq; i++)
        z[i] = 0u;
    mq.magic = MQ_MAGIC;
    for (i = 0; i < BANK_SLOTS; i++)
        ss_defaults(&mq.ss[i]);
}
static uint32_t mq_saved;                /* the CRC of the pack's state as saved: SAVE writes it when changed */
static int mq_save(void)                 /* SAVE: the pack's state, only if it changed (0: done) */
{
    uint32_t b = crc32_of((const uint8_t *)&mq, sizeof mq);
    int rc = 0;
    if (b != mq_saved) {
        rc = store_save(OBJ_MQ, &mq, sizeof mq);
        if (!rc)
            mq_saved = b;
    }
    return rc;
}
static void mq_load(void)                /* boot: the pack's state as saved, checked (else the defaults) */
{
    uint32_t i;
    mq_defaults();                       /* (a 1.6 save fills the front: the settings after it stay as they are) */
    {
        int got = store_load(OBJ_MQ, &mq, sizeof mq);
        if ((got != (int)sizeof mq && got != (int)MQ_SIZE_16 && got != (int)MQ_SIZE_17 && got != (int)MQ_SIZE_18) ||
            mq.magic != MQ_MAGIC)
            mq_defaults();
        else if (got == (int)MQ_SIZE_16)
            for (i = 0; i < BANK_SLOTS; i++)
                ss_defaults(&mq.ss[i]);
    }
    mq_saved = crc32_of((const uint8_t *)&mq, sizeof mq);
}
/* ------------------------------------------------------------------- engine --- */
static uint32_t n_breaks;                /* the pack's breaks, then the bank's valid slots */
static int32_t brk_next = -1;            /* a break chosen, waiting for the next bar (break_ask), or -1 */
/* a bank's slot i (0..), or 0 when absent or not sane (size: the bytes the bank may span) */
static const bank_slot_t *bank_check(const uint8_t *bank, uint32_t size, uint32_t i)
{
    const bank_header_t *h = (const bank_header_t *)bank;
    const bank_slot_t *s;
    if (!bank || h->magic != BANK_MAGIC || (h->version != BANK_VERSION && h->version != BANK_VERSION2) ||
        i >= h->nslots || i >= BANK_SLOTS ||
        16u + 168u * (i + 1u) > size)
        return 0;
    s = (const bank_slot_t *)(bank + 16u + 168u * i);
    if (s->data_off + s->data_len > size || s->len > CH_PCM_MAX || s->data_len < (s->len + 1u) / 2u ||
        !s->nslices || s->nslices > BANK_SLICES || !s->bars || s->slice[s->nslices] != s->len || !s->bpm_x100)
        return 0;
    return s;
}
/* the pack: up to 16 breaks of the player's own in two banks of the built-in one's format (bank.c writes them). They come
 * first, bank 1's, then bank 2's, then the built-in ones; the first is the break at power-on */
#define PK_BANKS 2u
static const uint32_t PK_BASE[PK_BANKS] = {DATA_PACK1, DATA_PACK2};
static const uint32_t PK_SECT[PK_BANKS] = {63u, 23u};      /* 252 KB, 92 KB */
#define PK_CAP(k) (PK_SECT[k] * 4096u)
static uint32_t n_user;                  /* the pack's breaks, both banks: breaks 0 .. n_user - 1 */
static uint32_t crc32_of(const uint8_t *p, uint32_t n)   /* zlib's */
{
    uint32_t c = ~0u, k;
    while (n--) {
        c ^= *p++;
        for (k = 0; k < 8u; k++)
            c = c >> 1 ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}
/* the two breaks in memory, the one playing and the one coming, each with its samples */
static brk_break_t brk_cur[2];
static int16_t brk_pcm[2][CH_PCM_MAX];
static int16_t *pcm_of(const brk_break_t *d) { return brk_pcm[d == &brk_cur[1]]; }
/* the built-in breaks: breaks.bank, made from breaks/ (tools/prep_breaks.py), read once */
static uint8_t *bank0;
static uint32_t bank0_n;
static int bank_whole(const uint8_t *p, uint32_t cap)   /* a bank there and undamaged: how many breaks */
{
    bank_header_t h;
    uint32_t n = 0u;
    if (!p || cap < sizeof h)
        return 0;
    memcpy(&h, p, sizeof h);
    if (h.magic != BANK_MAGIC || h.data_size > cap - 16u || crc32_of(p + 16, h.data_size) != h.crc32)
        return 0;
    while (n < BANK_SLOTS && bank_check(p, 16u + h.data_size, n))
        n++;
    return n == h.nslots ? (int)n : 0;
}
static int bank0_load(const char *path)  /* -> its breaks, 0 none */
{
    FILE *f = fopen(path, "rb");
    long n;
    int k = 0;
    if (!f)
        return 0;
    if (!fseek(f, 0, SEEK_END) && (n = ftell(f)) > 16 && !fseek(f, 0, SEEK_SET) && (bank0 = malloc((size_t)n)) &&
        fread(bank0, 1, (size_t)n, f) == (size_t)n)
        k = bank_whole(bank0, bank0_n = (uint32_t)n);
    fclose(f);
    if (!k)
        free(bank0), bank0 = 0, bank0_n = 0u;
    return k;
}
static uint32_t pk_n[PK_BANKS];          /* each of the pack's banks' breaks */
static void breaks_count(void)
{
    n_user = pk_n[0] = (uint32_t)bank_whole(data_at(PK_BASE[0]), PK_CAP(0));
    n_user += pk_n[1] = (uint32_t)bank_whole(data_at(PK_BASE[1]), PK_CAP(1));
    n_breaks = n_user + (bank0 ? (uint32_t)bank_whole(bank0, bank0_n) : 0u);
}
/* another pack than the one the per-break settings were made with (its first bank's CRC tells): they start fresh */
static void ss_fresh(void)
{
    const uint8_t *p = data_at(PK_BASE[pk_n[0] ? 0 : 1]);
    uint32_t tag = 0u, i;
    bank_header_t h;
    if (n_user) {
        memcpy(&h, p, sizeof h);
        tag = (h.crc32 | 1u) & 0xFFFFFFu;
    }
    if (tag == (mq.tag[0] | (uint32_t)mq.tag[1] << 8 | (uint32_t)mq.tag[2] << 16))
        return;
    for (i = 0; i < BANK_SLOTS; i++)
        ss_defaults(&mq.ss[i]);
    mq.tag[0] = (uint8_t)tag, mq.tag[1] = (uint8_t)(tag >> 8), mq.tag[2] = (uint8_t)(tag >> 16);
}
/* break i's slot and the bank it is in: the pack first, then the built-in ones */
static const bank_slot_t *slot_of(uint32_t i, const uint8_t **bank)
{
    uint32_t k;
    *bank = 0;
    for (k = 0; k < PK_BANKS; k++) {
        if (i < pk_n[k])
            return bank_check(*bank = data_at(PK_BASE[k]), PK_CAP(k), i);
        i -= pk_n[k];
    }
    return bank_check(*bank = bank0, bank0_n, i);
}
/* a slot's settings (PRD_PACKS 4): the pack's break i's, or 0 (a v1 pack, a built-in break) */
static const bank_sset_t *sset_of(uint32_t i)
{
    return i < n_user && i < BANK_SLOTS ? &mq.ss[i] : 0;   /* (pk_take put the pack's there) */
}
static void ss_from_pack(uint32_t i)    /* break i's settings back to the break as it is (LOOP's SEL + a knob) */
{
    if (i >= BANK_SLOTS)
        return;
    ss_defaults(&mq.ss[i]);
}
static uint8_t tile_src[BRK_MAX_SLICES + 1];   /* the window's slice i came from the break's slice tile_src[i] */
/* the loop's window (PRD_PACKS PS-002): steps 16ths from step start, repeated over the break's two bars, so the loop,
 * the generator and SEQ play the window without knowing it */
static void slot_window(brk_break_t *d, int16_t *pcm, uint32_t steps, uint32_t start)
{
    uint32_t len = d->len, wl, ws, k, c, m = 0u, n = 0u, at;
    uint32_t rel[BRK_MAX_SLICES + 1];
    uint8_t src[BRK_MAX_SLICES + 1];
    for (k = 0; k <= BRK_MAX_SLICES; k++)
        tile_src[k] = (uint8_t)k;
    if (!steps || steps >= 32u || 32u % steps)
        return;
    if (start + steps > 32u)
        start = 32u - steps;
    wl = len * steps / 32u;
    ws = len * start / 32u;
    if (wl < 64u)
        return;
    for (k = 0; k < d->nslices && m < BRK_MAX_SLICES; k++) {   /* the slices in the window (and the one it starts in) */
        uint32_t a = d->slice[k], b = d->slice[k + 1u];
        if (b <= ws || a >= ws + wl)
            continue;
        rel[m] = a > ws ? a - ws : 0u;
        src[m++] = (uint8_t)k;
    }
    for (k = 0; k < wl; k++)             /* the window to the front, then again to the end */
        pcm[k] = pcm[ws + k];
    for (at = wl; at < len; at++)
        pcm[at] = pcm[at - wl];
    for (c = 0; c < 32u / steps; c++)
        for (k = 0; k < m && n < BRK_MAX_SLICES; k++) {
            d->slice[n] = c * wl + rel[k];
            tile_src[n++] = src[k];
        }
    d->nslices = n ? n : 1u;
    d->slice[d->nslices] = len;
}
/* a pack break's settings, on the break just decoded (not a split) */
static void slot_apply(brk_break_t *d, int16_t *pcm, uint32_t i)
{
    const bank_sset_t *ss = sset_of(i);
    uint32_t k;
    slot_pitch = 0;
    slot_swing = 0u;
    for (k = 0; k <= BRK_MAX_SLICES; k++)
        tile_src[k] = (uint8_t)k;
    if (!ss)
        return;
    if (ss->gain_db) {                   /* the level, into the samples */
        int32_t g = (int32_t)(brk_exp2f_c((float)ss->gain_db * 0.16609640f) * 4096.0f);
        for (k = 0; k < d->len; k++) {
            int32_t v = (pcm[k] * g) >> 12;
            pcm[k] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
        }
    }
    if (ss->bpm_x100 >= 4000u)
        d->bpm_x100 = ss->bpm_x100;
    slot_window(d, pcm, ss->loop_steps, ss->loop_start);
    slot_pitch = ss->pitch < -24 ? -24 : ss->pitch > 24 ? 24 : ss->pitch;
    slot_swing = ss->swing >= 50u && ss->swing <= 75u ? ss->swing : 0u;
}
/* the ARP page's effect pads: the pack's while it is on, when it brought its own; else CHOPPAH's own */
static int pfx_pack(void) { return mq.ly_pads && n_user; }
static brk_fxslot_t *pfx_at(uint32_t i) { return pfx_pack() ? &mq.pfx[i % NPFX] : &set.pfx[i % NPFX]; }
static brk_fxx_t *pfxx_at(uint32_t i) { return pfx_pack() ? &mq.pfxx[i % NPFX] : &set.pfxx[i % NPFX]; }
/* the Slice Map as the pack says (PS-004): a role set by hand wins over the one heard */
static void slot_roles(uint32_t i, const brk_break_t *b)
{
    const bank_sset_t *ss = sset_of(i);
    uint32_t k;
    if (!ss || !b)
        return;
    for (k = 0; k < b->nslices && k < BRK_MAX_SLICES; k++) {
        uint8_t r = ss->roles[tile_src[k] & 31u];
        if (r != 0xFFu)
            roles_now[k] = r & 15u;
    }
}
/* break i's name, for the screen before it is in */
static const char *break_name(uint32_t i)
{
    static char t[13];
    const uint8_t *bk;
    const bank_slot_t *s = slot_of(i, &bk);
    uint32_t k;
    for (k = 0; k < 12u; k++)
        t[k] = s ? s->name[k] : 0;
    t[12] = 0;
    return s ? t : "NO BREAK";
}
/* the split : break B's number */
static uint32_t split_b_of(uint32_t a)
{
    uint32_t b = set.split_b ? set.split_b - 1u : a + 1u;
    return b < n_breaks ? b : n_user < n_breaks ? n_user : 0u;
}
/* break B a step on (d > 0) or back: never A itself (a split of a break with itself is that break) */
static uint8_t split_b_step(int32_t d)
{
    uint32_t n = n_breaks, b = split_b_of(set.brk), k;
    for (k = 0; k < 2u; k++) {
        b = (b + (d > 0 ? 1u : n - 1u)) % n;
        if (b != set.brk || n < 2u)
            break;
    }
    return (uint8_t)(b + 1u);
}
/* bar `bar` of a slot (its first n samples, n = a bar) decoded into dst; the bars before it are decoded over dst and
 * forgotten (IMA ADPCM only reads forwards). from: where the bar begins in the slot */
static uint32_t bar_decode(const uint8_t *bk, const bank_slot_t *s, uint32_t bar, int16_t *dst, uint32_t n,
                           uint32_t *from)
{
    adpcm_state_t st = {0, 0, 0};
    const uint8_t *src = bk + s->data_off;
    uint32_t bars = s->bars ? s->bars : 1u, skip;
    if (bar >= bars)
        bar = bars - 1u;
    skip = *from = (s->len / bars * bar) & ~1u;   /* (even: whole bytes) */
    while (skip) {
        uint32_t k = skip < (n & ~1u) ? skip : n & ~1u;
        adpcm_decode(&st, src, dst, k);
        src += k / 2u;
        skip -= k;
    }
    adpcm_decode(&st, src, dst, n);
    return n;
}
/* x * m / n in 32 bits: as integers while x * m fits (every split before 1.9), else in float */
static uint32_t split_scale(uint32_t x, uint32_t m, uint32_t n)
{
    return x <= 0xFFFFFFFFu / (m ? m : 1u) ? x * m / n : (uint32_t)((float)x * ((float)m / (float)n));
}
/* the split's half of a slot: its slices in the bar, re-based to `base` and scaled from the bar's n samples to m,
 * at most 16; into d->slice from k, and (src, when given) where each begins in the bar. Returns the count */
static uint32_t split_slices(const bank_slot_t *s, uint32_t bar, uint32_t from, uint32_t n, uint32_t m,
                             uint32_t base, brk_break_t *d, uint32_t k, uint32_t *src)
{
    uint32_t bars = s->bars ? s->bars : 1u, j0, j1, st, j, c = 0u;
    if (bar >= bars)
        bar = bars - 1u;
    j0 = s->nslices * bar / bars;
    j1 = s->nslices * (bar + 1u) / bars;
    st = (j1 - j0 + 15u) / 16u;          /* (a 32-slice bar: every other marker) */
    for (j = j0; j < j1; j += st) {
        uint32_t at = c && s->slice[j] > from ? s->slice[j] - from : 0u;
        uint32_t x = split_scale(at, m, n) + base;
        if (c && x <= d->slice[k + c - 1u])
            continue;                    /* (markers that met when scaled) */
        if (x >= base + m)
            break;
        if (src)
            src[c] = at;
        d->slice[k + c++] = x;
    }
    return c;
}
/* the split's MODE (K1, PRD S-035..S-039) and break B's tempo (SEL + K2, S-040) */
enum { SPM_BAR, SPM_BEAT, SPM_ROLES, SPM_PHRASE, SPM_ROULETTE, SPM_N };
enum { SPT_FIT, SPT_KEEP, SPT_MIDDLE, SPT_BLEAD, SPT_N };
#define SPG_AUTO BRK_SP_AUTO
static const uint8_t SPM_OPTS[SPM_N] = {1u, 3u, 4u, 4u, 3u};   /* each mode's options (SEL + K1) */
static const uint8_t SP_GRID[3] = {4u, 2u, 8u};                 /* BEAT: 1/4, 1/2, 1/8 of the bar take turns */
static const uint8_t SP_ROLES[4] = {1u << ROLE_SNARE, 1u << ROLE_KICK, 1u << ROLE_HAT,
                                    1u << ROLE_KICK | 1u << ROLE_SNARE};
static const uint16_t SP_PHRASE[4][2] = {{0x8u, 4u}, {0xCu, 4u}, {0x2u, 4u}, {0x80u, 8u}};   /* AAAB AABB ABAA 7+1 */
static const uint8_t SP_EVERY[3] = {8u, 4u, 16u};               /* ROULETTE: a new B every n bars */
static uint32_t split_mode_now(void) { return set.split_mode < SPM_N ? set.split_mode : SPM_BAR; }
static uint32_t split_opt_now(void)
{
    uint32_t m = split_mode_now();
    return set.split_opt < SPM_OPTS[m] ? set.split_opt : 0u;
}
/* the bar the two share, in A's samples (B TEMPO, S-040): A's (FIT, KEEP PITCH), B's (B LEADS) or between. 0: as
 * A's, when the other doesn't fit the buffer */
static uint32_t split_len(const bank_slot_t *sa, const bank_slot_t *sb, uint32_t la, uint32_t lb)
{
    float lbr = (float)lb * (float)sa->rate / (float)(sb->rate ? sb->rate : sa->rate);
    uint32_t L = set.split_tempo == SPT_BLEAD ? (uint32_t)lbr : set.split_tempo == SPT_MIDDLE
                 ? (uint32_t)(0.5f * ((float)la + lbr)) : la;
    if (L == la)
        return la;
    if (L < 64u || 2u * L + 8u > CH_PCM_MAX || L + lb + 6u + lb / L > CH_PCM_MAX || lb > 7u * L)
        return la;
    return L;
}
/* the split: bar 1 of break a, then bar 2 of break b repitched to a's bar's length (it plays in a's tempo), in
 * pcm_a; then the MODE's layout (BEAT, ROLES) and B's own pitch, level and tempo. b's bar is decoded to pcm_a's end,
 * then read forwards into place behind a's: the reads stay ahead of the writes (la + lb + 4 <= CH_PCM_MAX). BAR at
 * B's 0 st, FIT: 1.5's split, but for the seams' fades. 0: one isn't in the bank */
static const brk_break_t *split_load(uint32_t a, uint32_t b, brk_break_t *d)
{
    const uint8_t *ka, *kb;
    int16_t *pcm_a = pcm_of(d);
    const bank_slot_t *sa = slot_of(a, &ka), *sb = slot_of(b, &kb);
    uint32_t la, lb, L, fa, fb, o, k, na, nb, sp[17], tp[17], mode = split_mode_now();
    int16_t *raw;
    float r, pos, inc;
    int chop;
    if (!sa || !sb)
        return 0;
    la = sa->len / (sa->bars ? sa->bars : 1u);
    lb = sb->len / (sb->bars ? sb->bars : 1u);
    if (la > (CH_PCM_MAX - 8u) / 2u)
        la = (CH_PCM_MAX - 8u) / 2u;     /* (a few samples off the slowest: nothing to hear, the steps re-cut it) */
    if (la + lb + 6u + lb / la > CH_PCM_MAX)
        lb = CH_PCM_MAX - 6u - la - 2u;
    if (la < 64u || lb < 64u || lb > 7u * la)
        return 0;                        /* (r < 8: the reads stay ahead of the writes to the end) */
    L = split_len(sa, sb, la, lb);
    bar_decode(ka, sa, set.split_bars & 1u, pcm_a, la, &fa);
    raw = pcm_a + CH_PCM_MAX - lb;
    bar_decode(kb, sb, (set.split_bars >> 1) & 1u, raw, lb, &fb);
    if (L < la)
        brk_sp_resample(pcm_a, la, L);   /* (shorter: before B's place covers its end) */
    na = split_slices(sa, set.split_bars & 1u, fa, la, L, 0u, d, 0u, 0);
    nb = split_slices(sb, (set.split_bars >> 1) & 1u, fb, lb, L, L, d, na, sp);
    for (k = 0; k < nb; k++)
        tp[k] = d->slice[na + k] - L;
    sp[nb] = lb;
    tp[nb] = L;
    inc = (set.split_tempo == SPT_KEEP ? (float)sb->rate / (float)sa->rate : (float)lb / (float)L) *
          brk_exp2f_c((float)set.split_pitch * (1.0f / 12.0f));
    chop = set.split_tempo == SPT_KEEP || set.split_pitch;
    for (k = 0; chop && k < nb; k++)     /* (its writes stay below what is still to read) */
        if (L + tp[k + 1u] + 4u > CH_PCM_MAX - lb + sp[k])
            chop = 0;
    if (chop)
        brk_sp_chop(pcm_a + L, raw, sp, tp, nb, inc);
    else {
        r = (float)lb / (float)L;
        for (o = 0, pos = 0.0f; o < L; o++, pos = (float)o * r) {   /* 4-point Hermite, as the voices read */
            int32_t i = (int32_t)pos, y;
            float t = pos - (float)i, xm = (float)raw[i > 0 ? i - 1 : 0], x0 = (float)raw[i];
            float x1 = (float)raw[(uint32_t)i + 1u < lb ? i + 1 : i], x2 = (float)raw[(uint32_t)i + 2u < lb ? i + 2 : i];
            float c1 = 0.5f * (x1 - xm), c2 = xm - 2.5f * x0 + 2.0f * x1 - 0.5f * x2, c3 = 0.5f * (x2 - xm) + 1.5f * (x0 - x1);
            y = (int32_t)(((c3 * t + c2) * t + c1) * t + x0);
            pcm_a[L + o] = (int16_t)(y > 32767 ? 32767 : y < -32768 ? -32768 : y);
        }
    }
    if (L > la)
        brk_sp_resample(pcm_a, la, L);   /* (longer: B is in place behind where A ends) */
    brk_sp_level(pcm_a, L, set.split_gain);   /* B's level: its dB, or AUTO (A's) */
    d->pcm = pcm_a;
    d->len = 2u * L;
    d->rate = sa->rate;
    d->bpm_x100 = split_scale(sa->bpm_x100, la, L);   /* (two bars of the bar they share: A's tempo, or B's) */
    d->bars = 2u;
    d->nslices = na + nb;
    d->slice[na + nb] = 2u * L;
    d->split = na;
    if (mode == SPM_BEAT)
        d->split = brk_sp_beats(pcm_a, d, L, SP_GRID[split_opt_now()]);
    else {
        if (mode == SPM_ROLES) {
            uint8_t ro[BRK_MAX_SLICES];
            roles_hear(d, ro);        /* (the Slice Map of the two bars as they are) */
            brk_sp_roles(pcm_a, d, na, SP_ROLES[split_opt_now()], ro);
        }
        brk_sp_fade(pcm_a + L - BRK_SP_FADE, BRK_SP_FADE, 1);   /* the seams: where A ends, and B round to A */
        brk_sp_fade(pcm_a + 2u * L - BRK_SP_FADE, BRK_SP_FADE, 1);
    }
    for (k = o = 0; o < 5u && sa->name[o] && sa->name[o] != ' '; o++)   /* "AMEN+THINK" */
        d->name[k++] = sa->name[o];
    d->name[k++] = '+';
    for (o = 0; k < 12u && o < 12u && sb->name[o] && sb->name[o] != ' '; o++)
        d->name[k++] = sb->name[o];
    d->name[k] = 0;
    return d;
}
/* the split's PHRASE (S-038) to the render: the half of each bar, with nothing latched; 0 any other mode */
static void split_phrase_apply(void)
{
    uint32_t o = split_opt_now();
    if (set.split && split_mode_now() == SPM_PHRASE)
        brk_phrase_ctx(eng, SP_PHRASE[o][0], SP_PHRASE[o][1]);
    else
        brk_phrase_ctx(eng, 0u, 0u);
}
/* break i (a split: i and its B) into the one of the two that isn't playing, with its Slice Map; 0: no such break */
static const brk_break_t *break_load(uint32_t i)
{
    const uint8_t *bk;
    const bank_slot_t *s = slot_of(i, &bk);
    brk_break_t *d = brk_get_break_ctx(eng) == &brk_cur[0] ? &brk_cur[1] : &brk_cur[0];
    adpcm_state_t st = {0, 0, 0};
    uint32_t k;
    split_phrase_apply();
    if (!s)
        return 0;
    set.brk = (uint8_t)i;
    if (set.split && split_load(i, split_b_of(i), d)) {
        slot_pitch = 0, slot_swing = 0u;
        roles_hear(d, roles_now);
    } else {
        memset(d, 0, sizeof *d);
        adpcm_decode(&st, bk + s->data_off, pcm_of(d), s->len);
        d->pcm = pcm_of(d), d->len = s->len, d->rate = s->rate, d->bpm_x100 = s->bpm_x100, d->bars = s->bars;
        d->nslices = s->nslices;
        for (k = 0; k <= s->nslices; k++)
            d->slice[k] = s->slice[k];
        memcpy(d->name, s->name, 12);
        slot_apply(d, pcm_of(d), i);     /* a pack break's own loop, level, tempo, pitch and swing */
        roles_hear(d, roles_now);
        slot_roles(i, d);
    }
    brk_roles_ctx(eng, roles_now, BRK_MAX_SLICES);
    brk_pitch_ctx(eng, (float)(set.pitch + slot_pitch));
    brk_swing_ctx(eng, (float)(slot_swing ? slot_swing : set.swing) * 0.01f);
    return d;
}
