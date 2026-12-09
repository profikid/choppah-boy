/* SPDX-License-Identifier: MPL-2.0 */
/* CHOPPAH BOY: breaks into the pack, in the engine's own bank format (part of main.c's unity build).
 *
 * The same steps as tools/prep_breaks.py, the way the built-in breaks were made: the bars, levelled (-16 dBFS RMS of
 * the loud parts, the peaks under a look-ahead limiter), resampled with a windowed sinc to the pack's rate, sixteen
 * slices (placed in the editor), IMA ADPCM, and the bank: header, slot table, data, CRC-32 (app/dsp/brk_bank.h).
 * The pack goes where an FM-1 keeps it: bank 1 (0x97000, 63 sectors), then bank 2 (PLAT_XDATA1, 23 sectors); the
 * firmware reads it at its next start (pk_scan). */

#define PB_MAX 16                        /* breaks in a pack (BANK_SLOTS) */
typedef struct {
    char name[12];                       /* upper case, NUL-padded */
    float bpm;
    uint32_t rate, len;                  /* the pack's rate, samples */
    uint32_t slice[BANK_SLICES + 1];     /* 16 slices: slice[16] = len */
    uint32_t nslices;
    int16_t *pcm;                        /* at rate, levelled (owned) */
    uint8_t *raw;                        /* its ADPCM as the flash had it (owned; 0: encode pcm). Kept as it was
                                          * when untouched: no generation loss from a decode and encode again */
} pb_break_t;
static pb_break_t pack[PB_MAX];
static int pack_n;
static int pack_dirty;                   /* changed in the editor, not yet in CHOPPAH */

static const int16_t ADPCM_STEP[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107,
    118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963,
    1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894,
    6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794,
    32767};
static const int8_t ADPCM_ADJ[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

static void adpcm_enc(const int16_t *x, uint32_t n, uint8_t *out)   /* prep_breaks.py adpcm_encode */
{
    int32_t pred = 0, idx = 0;
    uint32_t i;
    memset(out, 0, (n + 1) / 2);
    for (i = 0; i < n; i++) {
        int32_t d = x[i] - pred, step = ADPCM_STEP[idx], diff = step >> 3, code = 0;
        if (d < 0)
            code = 8, d = -d;
        if (d >= step)
            code |= 4, d -= step, diff += step;
        if (d >= step >> 1)
            code |= 2, d -= step >> 1, diff += step >> 1;
        if (d >= step >> 2)
            code |= 1, diff += step >> 2;
        pred = code & 8 ? pred - diff : pred + diff;
        pred = pred < -32768 ? -32768 : pred > 32767 ? 32767 : pred;
        idx += ADPCM_ADJ[code & 7];
        idx = idx < 0 ? 0 : idx > 88 ? 88 : idx;
        out[i >> 1] |= (uint8_t)(code << (4 * (i & 1)));
    }
}
static void adpcm_dec(const uint8_t *in, uint32_t n, int16_t *x)
{
    int32_t pred = 0, idx = 0;
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t code = in[i >> 1] >> (4 * (i & 1)) & 15, step = ADPCM_STEP[idx], diff = step >> 3;
        if (code & 4)
            diff += step;
        if (code & 2)
            diff += step >> 1;
        if (code & 1)
            diff += step >> 2;
        pred = code & 8 ? pred - diff : pred + diff;
        pred = pred < -32768 ? -32768 : pred > 32767 ? 32767 : pred;
        idx += ADPCM_ADJ[code & 7];
        idx = idx < 0 ? 0 : idx > 88 ? 88 : idx;
        x[i] = (int16_t)pred;
    }
}

/* ------------------------------------------------------------------------------------- level (prep_breaks.py) --- */
static double loudness_db(const float *x, uint32_t n, uint32_t rate)
{
    uint32_t w = rate / 20u ? rate / 20u : 1u, i, k, nw = 0, nl = 0;
    double sum = 0, mean, loud = 0;
    double *win = malloc(sizeof(double) * (n / w + 2));
    if (!win)
        return -100.0;
    for (i = 0; i + w <= n || (i == 0 && n); i += w) {
        double e = 0;
        uint32_t m = i + w <= n ? w : n - i;
        for (k = 0; k < m; k++)
            e += (double)x[i + k] * x[i + k];
        win[nw++] = e / w;
        sum += e / w;
        if (i + w > n)
            break;
    }
    mean = nw ? sum / nw : 0;
    for (i = 0; i < nw; i++)
        if (win[i] > mean * 0.01)
            loud += win[i], nl++;
    if (!nl)
        loud = sum, nl = nw ? nw : 1;
    free(win);
    return 10.0 * log10(fmax(1e-12, loud / nl));
}
/* a look-ahead limiter (2 ms ahead, 40 ms release, no clipping) on y in place: -> its most gain off (a factor) */
static float limit(float *y, uint32_t n, uint32_t rate, float ceiling)
{
    uint32_t la = rate / 500u ? rate / 500u : 1u, i, h = 0, qn = 0;
    float *req = malloc(n * sizeof(float)), *ahead = malloc(n * sizeof(float)), most = 1.f, env = 1.f, acc;
    uint32_t *q = malloc(n * sizeof(uint32_t));
    double rel = 1.0 - exp(-1.0 / (rate * 0.04));
    if (!req || !ahead || !q) {
        free(req), free(ahead), free(q);
        return 1.f;
    }
    for (i = 0; i < n; i++)
        req[i] = y[i] != 0.f ? fminf(1.f, ceiling / fabsf(y[i])) : 1.f;
    for (i = n; i-- > 0;) {                      /* the least gain any sample in the next la wants */
        while (qn > h && req[q[qn - 1]] >= req[i])
            qn--;
        q[qn++] = i;
        while (q[h] > i + la - 1)
            h++;
        ahead[i] = req[q[h]];
    }
    for (i = 0; i < n; i++) {
        env = ahead[i] < env ? ahead[i] : env + (1.f - env) * (float)rel;
        ahead[i] = env;                          /* (held) */
    }
    acc = (float)la;
    for (i = 0; i < n; i++) {
        float gi;
        acc += ahead[i] - (i >= la ? ahead[i - la] : 1.f);
        gi = fminf(acc / la, req[i]);
        most = fminf(most, gi);
        y[i] *= gi;
    }
    free(req), free(ahead), free(q);
    return most;
}
static void level(float *x, uint32_t n, uint32_t rate, float target_db)
{
    double g = pow(10.0, (target_db - loudness_db(x, n, rate)) / 20.0);
    float *t = malloc(n * sizeof(float));
    int it;
    uint32_t i;
    if (!t)
        return;
    for (it = 0; it < 5; it++) {
        double err;
        for (i = 0; i < n; i++)
            t[i] = (float)(x[i] * g);
        limit(t, n, rate, 0.98f);
        err = target_db - loudness_db(t, n, rate);
        if (fabs(err) < 0.2)
            break;
        g *= pow(10.0, err / 20.0);
    }
    memcpy(x, t, n * sizeof(float));
    free(t);
}

/* windowed sinc, 8 zero crossings each side, low-passed at the lower Nyquist (prep_breaks.py resample) */
static float *resample(const float *x, uint32_t n, uint32_t src, uint32_t dst, uint32_t *n_out)
{
    double ratio = (double)dst / src, cut = ratio < 1.0 ? ratio : 1.0;
    uint32_t m = (uint32_t)(n * ratio), i;
    int half = 8, reach = (int)(half / cut);
    float *out = malloc((m ? m : 1) * sizeof(float));
    *n_out = m;
    if (!out)
        return 0;
    if (src == dst) {
        memcpy(out, x, n * sizeof(float));
        *n_out = n;
        return out;
    }
    for (i = 0; i < m; i++) {
        double t = i / ratio, acc = 0, norm = 0;
        int c = (int)t, k;
        for (k = c - reach; k <= c + reach; k++) {
            double d, s, w;
            if (k < 0 || k >= (int)n)
                continue;
            d = (t - k) * cut;
            s = d == 0 ? 1.0 : sin(M_PI * d) / (M_PI * d);
            w = fabs(d) < half ? 0.5 + 0.5 * cos(M_PI * d / half) : 0.0;
            acc += x[k] * s * w;
            norm += s * w;
        }
        out[i] = norm != 0 ? (float)(acc / norm) : 0.f;
    }
    return out;
}

/* the rate a break of that many seconds gets in the pack: the pack's quality, lower when two bars would not fit
 * the firmware's buffer (CH_PCM_MAX), as the site's breakRate */
static uint32_t break_rate(double seconds, uint32_t quality)
{
    uint32_t r = quality;
    if (seconds * r > CH_PCM_MAX)
        r = (uint32_t)(CH_PCM_MAX / seconds);
    return r < 8000u ? 8000u : r;
}

/* ------------------------------------------------------------------------------------------------ the banks --- */
static uint32_t bank_bytes(int from, int to)     /* the bank breaks from..to-1 make */
{
    uint32_t n = 16u + 168u * (uint32_t)(to - from), d = 0;
    int i;
    for (i = from; i < to; i++)
        d = ((d + 3u) & ~3u) + (pack[i].len + 1u) / 2u;
    return n + d;
}
static uint32_t pack_cap(int k) { return (k ? 23u : 63u) * 4096u; }
static int pack_split(void)                      /* how many go into bank 1 (the rest into bank 2), -1 no fit */
{
    int a;
    for (a = pack_n; a >= 0; a--)
        if (bank_bytes(0, a) <= pack_cap(0) && (a == pack_n || bank_bytes(a, pack_n) <= pack_cap(1)))
            return a;
    return -1;
}
static uint32_t pack_used(void)
{
    int a = pack_split();
    if (a < 0)
        return bank_bytes(0, pack_n);
    return bank_bytes(0, a) + (a < pack_n ? bank_bytes(a, pack_n) : 0u);
}
static uint8_t *bank_make(int from, int to, uint32_t *size)
{
    uint32_t n = bank_bytes(from, to), off = 16u + 168u * (uint32_t)(to - from), d = 0;
    uint8_t *b = calloc(1, n);
    int i;
    if (!b)
        return 0;
    for (i = from; i < to; i++) {
        bank_slot_t s;
        pb_break_t *p = &pack[i];
        uint32_t k;
        d = (d + 3u) & ~3u;
        memset(&s, 0, sizeof s);
        memcpy(s.name, p->name, sizeof s.name);
        s.bpm_x100 = (uint32_t)lround(p->bpm * 100.0);
        s.rate = p->rate;
        s.len = p->len;
        s.data_off = off + d;
        s.data_len = (p->len + 1u) / 2u;
        s.bars = 2;
        s.nslices = (uint8_t)p->nslices;
        for (k = 0; k <= BANK_SLICES; k++)
            s.slice[k] = k <= p->nslices ? p->slice[k] : p->len;
        memcpy(b + 16u + 168u * (uint32_t)(i - from), &s, sizeof s);
        if (p->raw)
            memcpy(b + off + d, p->raw, s.data_len);
        else
            adpcm_enc(p->pcm, p->len, b + off + d);
        d += s.data_len;
    }
    {
        bank_header_t h = {BANK_MAGIC, BANK_VERSION, (uint16_t)(to - from), n - 16u, 0};
        h.crc32 = crc32_buf(0, b + 16, n - 16u);
        memcpy(b, &h, 16);
    }
    *size = n;
    return b;
}
/* bank 2 lives in PLAT_XDATA1, where the update loader reads bytes 0xF00..0xF07 of each sector: "AT" never at 0xF06
 * (the firmware refuses it, the site nudges it out): a sample's lowest bit moved there, before the CRC */
static void bank_no_at(uint8_t *b, uint32_t n)
{
    uint32_t s;
    for (s = 0xF06u; s + 1u < n; s += 0x1000u)
        if (b[s] == 'A' && b[s + 1] == 'T' && s >= 16u) {
            bank_header_t h;
            b[s + 1] ^= 1u;
            memcpy(&h, b, 16);
            h.crc32 = crc32_buf(0, b + 16, n - 16u);
            memcpy(b, &h, 16);
        }
}
static int flash_write(uint32_t base, uint32_t sectors, const uint8_t *b, uint32_t n)
{
    uint32_t s;
    for (s = 0; s < sectors; s++)
        if (plat_data_erase(base + s * 0x1000u))
            return -1;
    return n ? plat_data_write(base, b, n) : 0;
}
/* the pack into the flash: 0 done (CHOPPAH reads it at its next start), -1 doesn't fit */
static int pack_write(void)
{
    int a = pack_split();
    uint8_t *b1 = 0, *b2 = 0;
    uint32_t n1 = 0, n2 = 0;
    if (a < 0)
        return -1;
    if (pack_n && !(b1 = bank_make(0, a, &n1)))
        return -1;
    if (a < pack_n) {
        if (!(b2 = bank_make(a, pack_n, &n2))) {
            free(b1);
            return -1;
        }
        bank_no_at(b2, n2);
    }
    /* (an empty bank 1 with an empty pack: erased, CHOPPAH's own breaks only) */
    if (flash_write(0x97000u, 63u, b1, n1) || flash_write(PLAT_XDATA1_LO, 23u, b2, n2)) {
        free(b1), free(b2);
        return -1;
    }
    free(b1), free(b2);
    pack_dirty = 0;
    return 0;
}
/* the pack as the flash has it (the editor's start): each break decoded back */
static void pack_free(void)
{
    int i;
    for (i = 0; i < pack_n; i++)
        free(pack[i].pcm), free(pack[i].raw);
    pack_n = 0;
}
static void pack_read(void)
{
    uint32_t k, i;
    pack_free();
    for (k = 0; k < PK_BANKS; k++) {
        const uint8_t *p = plat_data(PK_BASE[k]);
        const bank_header_t *h = (const bank_header_t *)p;
        if (!p || h->magic != BANK_MAGIC || h->nslots > BANK_SLOTS || h->data_size > PK_CAP(k) - 16u ||
            crc32_of(p + 16, h->data_size) != h->crc32)
            continue;
        for (i = 0; i < h->nslots && pack_n < PB_MAX; i++) {
            const bank_slot_t *s = bank_check(p, 16u + h->data_size, i);
            pb_break_t *b = &pack[pack_n];
            uint32_t j;
            if (!s)
                break;
            memset(b, 0, sizeof *b);
            memcpy(b->name, s->name, 12);
            b->bpm = s->bpm_x100 / 100.f;
            b->rate = s->rate;
            b->len = s->len;
            b->nslices = s->nslices;
            for (j = 0; j <= BANK_SLICES; j++)
                b->slice[j] = s->slice[j];
            if (!(b->pcm = malloc(s->len * sizeof(int16_t))))
                break;
            adpcm_dec(p + s->data_off, s->len, b->pcm);
            if ((b->raw = malloc(s->data_len)))
                memcpy(b->raw, p + s->data_off, s->data_len);
            pack_n++;
        }
    }
    pack_dirty = 0;
}
