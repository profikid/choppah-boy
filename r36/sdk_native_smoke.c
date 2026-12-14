/* SPDX-License-Identifier: MPL-2.0 */
/* Native consumer of the public CHOPPAH SDK context APIs.
 * Links no legacy default-instance facade or platform simulator. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "choppah/engine/brk_context.h"
#include "choppah/engine/brk_fx.h"

static void *aligned_storage(size_t bytes, size_t alignment, void **allocation)
{
    uintptr_t address;
    *allocation = malloc(bytes + alignment - 1u);
    if (!*allocation)
        return 0;
    address = (uintptr_t)*allocation;
    address = (address + alignment - 1u) / alignment * alignment;
    return (void *)address;
}

int main(void)
{
    size_t engine_bytes = brk_engine_context_size();
    size_t engine_alignment = brk_engine_context_alignment();
    size_t fx_bytes = brk_fx_context_size();
    size_t fx_alignment = brk_fx_context_alignment();
    void *engine_allocation = 0;
    void *fx_allocation = 0;
    void *engine_memory = aligned_storage(engine_bytes, engine_alignment, &engine_allocation);
    void *fx_memory = aligned_storage(fx_bytes, fx_alignment, &fx_allocation);
    brk_engine_context_t *engine;
    brk_fx_context_t *fx;
    brk_step_t step = {0}, step_read = {0};
    float mono[128] = {0};
    float left[128] = {0};
    float right[128] = {0};
    uint32_t i;
    int result = 1;

    if (!engine_memory || !fx_memory) {
        fputs("SDK native smoke: context allocation failed\n", stderr);
        goto done;
    }

    engine = brk_engine_context_init(engine_memory, engine_bytes);
    fx = brk_fx_context_init(fx_memory, fx_bytes);
    if (!engine || !fx) {
        fputs("SDK native smoke: context initialization failed\n", stderr);
        goto done;
    }

    step.slice = 7; step.on = 1u; step.ratchet = 3u; step.prob = 75u;
    brk_step_set_ctx(engine, 0u, &step);
    brk_step_get_ctx(engine, 0u, &step_read);
    if (step_read.slice != step.slice || step_read.on != step.on || step_read.ratchet != step.ratchet || step_read.prob != step.prob) {
        fputs("SDK native smoke: sequencer context round-trip failed\\n", stderr);
        goto done;
    }

    brk_tempo_ctx(engine, 120.0f);
    brk_play_ctx(engine, 1);
    brk_engine_context_render(engine, mono, 128u);
    brk_fx_process_ctx(fx, mono, 0, 0, 0, 0, left, right, 128u, 0u);

    for (i = 0; i < 128u; i++) {
        if (left[i] != left[i] || right[i] != right[i]) {
            fputs("SDK native smoke: non-finite output\n", stderr);
            goto done;
        }
    }

    puts("SDK native smoke: caller-owned playback + FX contexts rendered successfully");
    result = 0;

done:
    free(engine_allocation);
    free(fx_allocation);
    return result;
}
