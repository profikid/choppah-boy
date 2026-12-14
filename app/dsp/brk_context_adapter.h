/* SPDX-License-Identifier: MPL-2.0 */
/* Boy-owned bridge from the firmware's established brk_* call surface to
 * one caller-owned SDK playback context paired with one caller-owned FX context.
 * Include only in the SDK consumer build, after the public engine headers. */
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include "choppah/engine/brk_context.h"
#include "choppah/engine/brk_fx.h"

static brk_engine_context_t *ch_sdk_play;
static brk_fx_context_t *ch_sdk_fx;
static void *ch_sdk_play_raw;
static void *ch_sdk_fx_raw;

static void *ch_sdk_context_memory(size_t bytes, size_t alignment, void **raw)
{
    uintptr_t p, aligned;
    if (!bytes || !alignment)
        return 0;
    *raw = malloc(bytes + alignment - 1u);
    if (!*raw)
        return 0;
    p = (uintptr_t)*raw;
    aligned = ((p + alignment - 1u) / alignment) * alignment;
    return (void *)aligned;
}

/* Called once from app_init, before the audio device is started. */
static int ch_sdk_contexts_init(void)
{
    void *play_mem, *fx_mem;
    if (ch_sdk_play && ch_sdk_fx) {
        /* app_init can run again after a simulated reboot; do not retain engine or FX tails. */
        brk_reset_ctx(ch_sdk_play);
        brk_fx_init_ctx(ch_sdk_fx);
        return 1;
    }

    play_mem = ch_sdk_context_memory(brk_engine_context_size(),
                                     brk_engine_context_alignment(), &ch_sdk_play_raw);
    fx_mem = ch_sdk_context_memory(brk_fx_context_size(), 8u, &ch_sdk_fx_raw);
    if (!play_mem || !fx_mem)
        goto fail;

    ch_sdk_play = brk_engine_context_init(play_mem, brk_engine_context_size());
    ch_sdk_fx = brk_fx_context_init(fx_mem, brk_fx_context_size());
    if (!ch_sdk_play || !ch_sdk_fx)
        goto fail;

    brk_fx_init_ctx(ch_sdk_fx);
    return 1;

fail:
    free(ch_sdk_play_raw);
    free(ch_sdk_fx_raw);
    ch_sdk_play_raw = ch_sdk_fx_raw = 0;
    ch_sdk_play = 0;
    ch_sdk_fx = 0;
    return 0;
}

/* Called only after the FM thread and SDL audio device have stopped. */
static void ch_sdk_contexts_destroy(void)
{
    free(ch_sdk_play_raw);
    free(ch_sdk_fx_raw);
    ch_sdk_play_raw = ch_sdk_fx_raw = 0;
    ch_sdk_play = 0;
    ch_sdk_fx = 0;
}

/* Playback engine: all mutable engine state is scoped to ch_sdk_play. */
#define brk_set_break(...) brk_set_break_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_mute(...) brk_mute_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_change_lead(...) brk_change_lead_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_window(...) brk_window_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_rebase(...) brk_rebase_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_guard(...) brk_guard_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_swap_break(...) brk_swap_break_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_cut_swap(...) brk_cut_swap_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_cut_busy() brk_cut_busy_ctx(ch_sdk_play)
#define brk_get_break() brk_get_break_ctx(ch_sdk_play)
#define brk_play(...) brk_play_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_reset() brk_reset_ctx(ch_sdk_play)
#define brk_tempo(...) brk_tempo_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_get_tempo() brk_get_tempo_ctx(ch_sdk_play)
#define brk_pitch(...) brk_pitch_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_pitch_mode(...) brk_pitch_mode_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_half(...) brk_half_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_get_half() brk_get_half_ctx(ch_sdk_play)
#define brk_phrase(...) brk_phrase_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_swing(...) brk_swing_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_gate(...) brk_gate_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_snap(...) brk_snap_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_key(...) brk_key_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_key_vel(...) brk_key_vel_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_keyset(...) brk_keyset_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_slicefx(...) brk_slicefx_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_sends(...) brk_sends_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_overlay(...) brk_overlay_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_overlay_on(...) brk_overlay_on_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_overlay_out(...) brk_overlay_out_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_shots_out(...) brk_shots_out_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_ly_loop(...) brk_ly_loop_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_ly_loop_cfg(...) brk_ly_loop_cfg_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_ly_want(...) brk_ly_want_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_ly_restart(...) brk_ly_restart_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_ly_shot(...) brk_ly_shot_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_ly_shot_cfg(...) brk_ly_shot_cfg_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_ly_shot_instrument(...) brk_ly_shot_instrument_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_ly_note(...) brk_ly_note_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_ly_hit(...) brk_ly_hit_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_ly_voices(...) brk_ly_voices_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_ly_gain(...) brk_ly_gain_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_ly_stop() brk_ly_stop_ctx(ch_sdk_play)
#define brk_ly_clear() brk_ly_clear_ctx(ch_sdk_play)
#define brk_ly_status(...) brk_ly_status_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_padset(...) brk_padset_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_pad(...) brk_pad_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_jog(...) brk_jog_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_half_mode(...) brk_half_mode_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_half_pitch(...) brk_half_pitch_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_glitch(...) brk_glitch_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_chromatic_sample(...) brk_chromatic_sample_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_chromatic_key(...) brk_chromatic_key_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_random(...) brk_random_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_gen(...) brk_gen_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_seed(...) brk_seed_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_step_set(...) brk_step_set_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_step_get(...) brk_step_get_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_randomize() brk_randomize_ctx(ch_sdk_play)
#define brk_roles(...) brk_roles_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_drum_lanes(...) brk_drum_lanes_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_role_hit(...) brk_role_hit_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_sync(...) brk_sync_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_status(...) brk_status_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_renders() brk_renders_ctx(ch_sdk_play)
#define brk_clock_ticks(...) brk_clock_ticks_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_step_events(...) brk_step_events_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_role_events(...) brk_role_events_ctx(ch_sdk_play, __VA_ARGS__)
#define brk_step_len_samples() brk_step_len_samples_ctx(ch_sdk_play)
#define brk_render(out, n) brk_engine_context_render(ch_sdk_play, (out), (n))

/* Effects processor: its delay, pad pool, meters and tails belong to ch_sdk_fx. */
#define brk_fx_init() brk_fx_init_ctx(ch_sdk_fx)
#define brk_fx_delay_buffer(...) brk_fx_delay_buffer_ctx(ch_sdk_fx, __VA_ARGS__)
#define brk_fx_pad_buffer(...) brk_fx_pad_buffer_ctx(ch_sdk_fx, __VA_ARGS__)
#define brk_fx_set(...) brk_fx_set_ctx(ch_sdk_fx, __VA_ARGS__)
#define brk_fx_set_wet_override(...) brk_fx_set_wet_override_ctx(ch_sdk_fx, __VA_ARGS__)
#define brk_fx_set_ext(...) brk_fx_set_ext_ctx(ch_sdk_fx, __VA_ARGS__)
#define brk_fx_set_fxx(...) brk_fx_set_fxx_ctx(ch_sdk_fx, __VA_ARGS__)
#define brk_fx_set_mbc(...) brk_fx_set_mbc_ctx(ch_sdk_fx, __VA_ARGS__)
#define brk_fx_meter(...) brk_fx_meter_ctx(ch_sdk_fx, __VA_ARGS__)
#define brk_fx_watch(...) brk_fx_watch_ctx(ch_sdk_fx, __VA_ARGS__)
#define brk_fx_overload() brk_fx_overload_ctx(ch_sdk_fx)
#define brk_fx_shed() brk_fx_shed_ctx(ch_sdk_fx)
#define brk_fx_hits(...) brk_fx_hits_ctx(ch_sdk_fx, __VA_ARGS__)
#define brk_fx_set_pad(...) brk_fx_set_pad_ctx(ch_sdk_fx, __VA_ARGS__)
#define brk_fx_pad_busy() brk_fx_pad_busy_ctx(ch_sdk_fx)
#define brk_fx_layer(...) brk_fx_layer_ctx(ch_sdk_fx, __VA_ARGS__)
#define brk_fx_sources(...) brk_fx_sources_ctx(ch_sdk_fx, __VA_ARGS__)
#define brk_fx_route(...) brk_fx_route_ctx(ch_sdk_fx, __VA_ARGS__)
#define brk_fx_set_dub(...) brk_fx_set_dub_ctx(ch_sdk_fx, __VA_ARGS__)
#define brk_fx_dub_available(...) brk_fx_dub_available_ctx(ch_sdk_fx, __VA_ARGS__)
#define brk_fx_dub_level(...) brk_fx_dub_level_ctx(ch_sdk_fx, __VA_ARGS__)
#define brk_fx_dub_capped_ms(...) brk_fx_dub_capped_ms_ctx(ch_sdk_fx, __VA_ARGS__)
#define brk_fx_tempo(...) brk_fx_tempo_ctx(ch_sdk_fx, __VA_ARGS__)
#define brk_fx_dj_now() brk_fx_dj_now_ctx(ch_sdk_fx)
#define brk_fx_mb_meter(...) brk_fx_mb_meter_ctx(ch_sdk_fx, __VA_ARGS__)
#define brk_fx_process(...) brk_fx_process_ctx(ch_sdk_fx, __VA_ARGS__)
