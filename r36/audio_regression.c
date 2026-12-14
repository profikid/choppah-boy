/* SPDX-License-Identifier: MPL-2.0 */
/* Deterministic end-to-end audio regression through the real SDK playback and FX contexts. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "choppah/engine/brk_context.h"
#include "choppah/engine/brk_fx.h"

#define RATE 44100u
#define BLOCK 256u
#define FRAMES 8192u
#define SAMPLE_FRAMES 88200u
#define PI 3.14159265358979323846

static int failures;

#define CHECK(condition, message) do { \
    if (!(condition)) { \
        fprintf(stderr, "FAIL: %s\n", message); \
        failures++; \
    } \
} while (0)

static void *aligned_storage(size_t bytes, size_t alignment, void **raw)
{
    uintptr_t address;
    *raw = malloc(bytes + alignment - 1u);
    if (!*raw)
        return 0;
    address = (uintptr_t)*raw;
    address = (address + alignment - 1u) / alignment * alignment;
    return (void *)address;
}

static void make_fixture(int16_t *pcm, brk_break_t *sample)
{
    uint32_t i;
    memset(sample, 0, sizeof(*sample));
    for (i = 0; i < SAMPLE_FRAMES; i++) {
        double t = (double)i / (double)RATE;
        double value = 8500.0 * sin(2.0 * PI * 110.0 * t)
                     + 3100.0 * sin(2.0 * PI * 440.0 * t);
        /* A deterministic transient gives the renderer a useful broadband edge. */
        if ((i % 11025u) < 24u)
            value += 5000.0 * (1.0 - (double)(i % 11025u) / 24.0);
        if (value > 30000.0) value = 30000.0;
        if (value < -30000.0) value = -30000.0;
        pcm[i] = (int16_t)value;
    }
    sample->pcm = pcm;
    sample->len = SAMPLE_FRAMES;
    sample->rate = RATE;
    sample->bpm_x100 = 12000u;
    sample->bars = 1u;
    sample->nslices = 16u;
    for (i = 0; i <= 16u; i++)
        sample->slice[i] = (uint32_t)(((uint64_t)SAMPLE_FRAMES * i) / 16u);
    memcpy(sample->name, "regression", sizeof("regression"));
}

static int render_once(const brk_break_t *sample, float *mono, float *left, float *right)
{
    size_t engine_bytes = brk_engine_context_size();
    size_t engine_align = brk_engine_context_alignment();
    size_t fx_bytes = brk_fx_context_size();
    size_t fx_align = brk_fx_context_alignment();
    void *engine_raw = 0, *fx_raw = 0;
    void *engine_memory = aligned_storage(engine_bytes, engine_align, &engine_raw);
    void *fx_memory = aligned_storage(fx_bytes, fx_align, &fx_raw);
    brk_engine_context_t *engine = 0;
    brk_fx_context_t *fx = 0;
    brk_fx_t settings;
    uint32_t block;
    int ok = 0;

    if (!engine_memory || !fx_memory)
        goto done;
    engine = brk_engine_context_init(engine_memory, engine_bytes);
    fx = brk_fx_context_init(fx_memory, fx_bytes);
    if (!engine || !fx)
        goto done;

    brk_set_break_ctx(engine, sample);
    brk_tempo_ctx(engine, 120.0f);
    brk_seed_ctx(engine, 0x43484f50u);
    brk_play_ctx(engine, 1);

    brk_fx_defaults(&settings);
    brk_fx_slot_defaults(&settings.slot[0], FXT_DRIVE);
    settings.slot[0].on = 1u;
    settings.slot[0].p[0] = 0.35f;
    settings.slot[0].p[1] = 0.55f;
    settings.slot[0].p[2] = 0.75f;
    settings.slot[0].mix = 1.0f;
    settings.wet = 1.0f;
    brk_fx_tempo_ctx(fx, 120.0f);
    brk_fx_set_ctx(fx, &settings);

    for (block = 0; block < FRAMES / BLOCK; block++) {
        float echo[BLOCK], verb[BLOCK];
        brk_engine_context_render(engine, mono + block * BLOCK, BLOCK);
        brk_sends_ctx(engine, echo, verb);
        brk_fx_process_ctx(
            fx, mono + block * BLOCK, 0, echo, verb, 0,
            left + block * BLOCK, right + block * BLOCK, BLOCK, 0u
        );
    }
    ok = 1;

done:
    free(engine_raw);
    free(fx_raw);
    return ok;
}

static void measure(const float *samples, uint32_t count, float *peak, double *energy)
{
    uint32_t i;
    *peak = 0.0f;
    *energy = 0.0;
    for (i = 0; i < count; i++) {
        float value = samples[i];
        float magnitude;
        if (!isfinite(value)) {
            failures++;
            fprintf(stderr, "FAIL: non-finite sample at frame %u\n", i);
            return;
        }
        magnitude = fabsf(value);
        if (magnitude > *peak)
            *peak = magnitude;
        *energy += (double)value * (double)value;
    }
}

int main(void)
{
    int16_t *pcm = (int16_t *)malloc((size_t)SAMPLE_FRAMES * sizeof(int16_t));
    brk_break_t sample;
    float *mono_a = (float *)calloc(FRAMES, sizeof(float));
    float *mono_b = (float *)calloc(FRAMES, sizeof(float));
    float *left_a = (float *)calloc(FRAMES, sizeof(float));
    float *right_a = (float *)calloc(FRAMES, sizeof(float));
    float *left_b = (float *)calloc(FRAMES, sizeof(float));
    float *right_b = (float *)calloc(FRAMES, sizeof(float));
    float mono_peak, left_peak, right_peak;
    double mono_energy, left_energy, right_energy;
    float worst = 0.0f;
    uint32_t i;

    if (!pcm || !mono_a || !mono_b || !left_a || !right_a || !left_b || !right_b) {
        fputs("audio regression: fixture allocation failed\n", stderr);
        failures++;
        goto done;
    }
    make_fixture(pcm, &sample);
    CHECK(render_once(&sample, mono_a, left_a, right_a),
          "first real SDK playback + FX render completed");
    CHECK(render_once(&sample, mono_b, left_b, right_b),
          "second real SDK playback + FX render completed");

    measure(mono_a, FRAMES, &mono_peak, &mono_energy);
    measure(left_a, FRAMES, &left_peak, &left_energy);
    measure(right_a, FRAMES, &right_peak, &right_energy);
    CHECK(mono_peak > 0.01f && mono_energy > 0.01,
          "playback renderer produces non-silent audio");
    CHECK(left_peak > 0.01f && left_energy > 0.01,
          "left FX output contains rendered signal");
    CHECK(right_peak > 0.01f && right_energy > 0.01,
          "right FX output contains rendered signal");
    CHECK(left_peak < 4.0f && right_peak < 4.0f,
          "FX output remains within the regression safety envelope");

    for (i = 0; i < FRAMES; i++) {
        float delta = fabsf(mono_a[i] - mono_b[i]);
        if (delta > worst) worst = delta;
        delta = fabsf(left_a[i] - left_b[i]);
        if (delta > worst) worst = delta;
        delta = fabsf(right_a[i] - right_b[i]);
        if (delta > worst) worst = delta;
    }
    CHECK(worst <= 1e-7f,
          "fresh contexts produce sample-identical playback and stereo FX output");

done:
    free(pcm);
    free(mono_a);
    free(mono_b);
    free(left_a);
    free(right_a);
    free(left_b);
    free(right_b);
    if (failures) {
        fprintf(stderr, "audio regression: %d check(s) failed\n", failures);
        return 1;
    }
    puts("audio regression passed: deterministic SDK playback -> stereo FX, finite bounded non-silent output");
    return 0;
}
