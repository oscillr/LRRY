# SPDX-License-Identifier: GPL-3.0-only
import os

NAMES = ["lrry_voice"]
TWOCORE_NAMES = ["tc_c1_init"]
TWOCORE = os.environ.get("LRRY_TWOCORE") == "1"
if "-O2" in os.environ.get("LRRY_OPT", "").split():
    TWOCORE_NAMES = [n for n in TWOCORE_NAMES if n != "tc_ctx_hash"]
if TWOCORE:
    NAMES = NAMES + TWOCORE_NAMES
CORE0_RAM = os.environ.get("LRRY_CORE0_RAM", "1") == "1"
if CORE0_RAM:
    NAMES = NAMES + ["part_voice", "events_block", "mod_begin", "morph_begin", "lfo_tick", "mix_gather", "mix_sends", "mix_master", "blk_snap", "master_dac", "click_render"]
    if os.environ.get("LRRY_BENCH") == "1":
        NAMES = NAMES + ["bench_cal_alu_r", "bench_cal_mem_r"]
    NAMES = NAMES + ["track_render", "warm_stage", "warm_nums", "warm_lines", "warm_move", "warm_drive", "drift_voice", "track_desc", "cho_write",
                     "esync_one", "esync_coefs", "esync_coef", "esync2_coef", "mod_depth", "mod_blk_add", "mod_lock_virt", "mod_gain", "mod_pd", "mod_tsrc", "mr_get", "mx_slew",
                     "xdesc", "ch_take", "ch_scale", "cho_zrun", "rev_stage", "atgt_bits",
                     "lfo_sync_inc", "lfo_wave_of"]
    NAMES = NAMES + [
        "sk_taken", "sense_gate", "sense_at_value", "midi_channel", "midi_track", "midi_targets", "midi_expression", "midi_expression_channel", "div_samples", "step_samples",
        "rec_release", "mono_remove", "mono_pick", "voice_trim", "voices_busy", "voice_victim", "voice_room", "glide_set", "wv_isqrt", "cycle_start", "voice_start",
        "mono_play", "trk_note_off_1", "midi_out_event", "arp_note_off", "arp_chord_off", "arp_off", "seq_release", "motion_setp", "motion_restore", "seq_stop",
        "clock_choice", "motion_begin", "seq_start", "cin_block", "midi_clock_transport", "cin_begin", "midi_forget_track", "atg_release", "trk_all_off_1", "mo_flush",
        "stop_all", "mchord_of", "midi_local_held", "midi_note_held", "hold_all_keys", "atgt_bits", "input_off", "midi_release", "morph_dip", "morph_apply", "trk_note_on_now",
        "trk_note_on_1", "arp_silence", "vs_block", "cin_keep", "rec_nudge", "step_set_nudge", "rec_note", "arp_add", "input_on", "key_tone", "strum_acts", "strum_blocks",
        "mchord_tone", "strum_block", "note_snap_to", "chord_make", "mod_midi", "velo_at_block", "chord_build", "kb_lat", "clock_rescale", "midi_clock_pulse", "map_line",
        "midi_glob_act", "midi_map_global", "midi_note_event", "morph_push", "midi_pedal_up", "param_desc_of", "midi_cc_set", "midi_morph", "midi_map_cc", "midi_pc",
        "midi_event", "midi_in_take", "clock_unlock", "midi_clock_advance", "arp_note_on", "seq_step", "seq_audition", "seq_mods_off", "motion_unlock", "motion_step",
        "seq_play", "seq_nd_due", "seq_nudge", "seq_nd_start", "cin_record", "arp_list", "arp_seq_notes", "arp_pick", "atg_fire", "arp_seq", "arp_chord", "arp_fire",
        "duck_pump",
    ]
    NAMES = [n for n in NAMES if n not in ("midi_track", "midi_targets", "midi_expression", "wv_isqrt", "atgt_bits", "duck_pump")]
    NAMES = NAMES + ["fm1_input_tick", "fm1__sr_bits", "sense_update", "sense_want_drive", "sk_driven", "sk_finish", "sk_range", "sk_land", "sk_publish",
                     "sk_final_depth", "sc_pow12", "sc_log2q8", "sc_ev_push"]
    if os.environ.get("LRRY_NOLIMIT") == "1":
        NAMES = [n for n in NAMES if n != "voice_trim"]
    if os.environ.get("LRRY_FX_SENDS", "1") != "1":
        NAMES = [n for n in NAMES if n != "mix_sends"]
NAMES = NAMES + ["fl_erase4k_led", "fl_led_col"]
HI = 0x01C74000
