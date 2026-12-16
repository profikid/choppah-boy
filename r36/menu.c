/* SPDX-License-Identifier: MPL-2.0 */
/* CHOPPAH R36: the R36 menu (SELECT + START held together; Esc on a keyboard), part of main.c's unity build.
 * CHOPPAH keeps playing under it: save in the middle of a set. D-pad to move, A to pick, B back, left / right to
 * change a setting. */

enum { MN_MAIN, MN_SAVE, MN_LOAD, MN_CONFIRM, MN_MAP };
static void mp_open(int kind);
static void mp_press(int p);
static void mp_draw(void);
static int mn_page, mn_sel, mn_top, mn_back_sel;
static int mn_confirm_what, mn_confirm_arg;      /* 1 overwrite slot, 2 load, 3 quit, 4 empty slot load */
static char mn_confirm_text[2][96];
static char **mn_autos;
static int mn_nautos;
static save_info_t mn_slot[USER_SLOTS];
static save_info_t *mn_auto_info;
static const int AS_STEPS[] = {0, 2, 5, 10, 15};

enum { MI_RESUME, MI_SAVE, MI_LOAD, MI_EDITOR, MI_WAV, MI_PADMAP, MI_MIDIMAP, MI_AUTOSAVE, MI_LAYOUT, MI_VOLUME, MI_QUIT, MI_N };

static void mn_scan(void)
{
    char p[1400];
    int i;
    for (i = 0; i < USER_SLOTS; i++) {
        slot_path(p, sizeof p, i);
        save_info(p, &mn_slot[i]);
    }
    list_free(mn_autos, mn_nautos);
    free(mn_auto_info);
    mn_nautos = autosave_list(&mn_autos);
    mn_auto_info = calloc((size_t)(mn_nautos ? mn_nautos : 1), sizeof *mn_auto_info);
    for (i = 0; i < mn_nautos; i++) {
        saves_dir(p, sizeof p);
        snprintf(p + strlen(p), sizeof p - strlen(p), "/%s", mn_autos[i]);
        save_info(p, &mn_auto_info[i]);
    }
}
static void menu_open(void)
{
    release_all();
    ui_mode = 1;
    mn_page = MN_MAIN;
    mn_sel = mn_top = 0;

    mn_scan();
}
static void menu_close(void) { ui_mode = 0; }
static int mn_count(void)
{
    return mn_page == MN_MAIN ? MI_N : mn_page == MN_SAVE ? USER_SLOTS : mn_page == MN_LOAD ? USER_SLOTS + mn_nautos : 0;
}
static void mn_confirm(int what, int arg, const char *a, const char *b)
{
    mn_back_sel = mn_sel;
    mn_confirm_what = what, mn_confirm_arg = arg;
    snprintf(mn_confirm_text[0], sizeof mn_confirm_text[0], "%s", a);
    snprintf(mn_confirm_text[1], sizeof mn_confirm_text[1], "%s", b);
    mn_page = MN_CONFIRM;
}
static void mn_load_path(int i, char *p, size_t n)
{
    if (i < USER_SLOTS)
        slot_path(p, n, i);
    else {
        saves_dir(p, n);
        snprintf(p + strlen(p), n - strlen(p), "/%s", mn_autos[i - USER_SLOTS]);
    }
}
static void mn_change(int d)
{
    if (mn_page != MN_MAIN)
        return;
    if (mn_sel == MI_AUTOSAVE) {
        int k, n = (int)(sizeof AS_STEPS / sizeof AS_STEPS[0]);
        for (k = 0; k < n && AS_STEPS[k] != pref_autosave_min; k++)
            ;
        k = (k + d + n) % n;
        pref_autosave_min = AS_STEPS[k];
        as_last_t = SDL_GetTicks();
    } else if (mn_sel == MI_LAYOUT)
        pref_layout ^= 1;
    else if (mn_sel == MI_VOLUME) {
        int m = (int)master + d * 4096 / 20;
        master = (uint32_t)(m < 0 ? 0 : m > 4096 ? 4096 : m);
    } else
        return;
    prefs_save();
}
static void menu_press(int p)
{
    int n = mn_count();
    if (mn_page == MN_MAP) {
        mp_press(p);
        return;
    }
    if (mn_page == MN_CONFIRM) {
        if (p == P_A) {
            char path[1400];
            mn_page = mn_confirm_what == 1 ? MN_SAVE : MN_LOAD;
            mn_sel = mn_back_sel;
            if (mn_confirm_what == 1) {
                slot_save(mn_confirm_arg);
                menu_close();
            } else if (mn_confirm_what == 2) {
                mn_load_path(mn_confirm_arg, path, sizeof path);
                if (!save_load(path))
                    toast("LOADING...");
            } else if (mn_confirm_what == 3)
                g_quit = 1;
        } else if (p == P_B) {
            mn_page = mn_confirm_what == 1 ? MN_SAVE : mn_confirm_what == 3 ? MN_MAIN : MN_LOAD;
            mn_sel = mn_back_sel;
        }
        return;
    }
    switch (p) {
    case P_UP:
        mn_sel = (mn_sel + n - 1) % n;
        break;
    case P_DOWN:
        mn_sel = (mn_sel + 1) % n;
        break;
    case P_LEFT:
        mn_change(-1);
        break;
    case P_RIGHT:
        mn_change(1);
        break;
    case P_B:
    case P_SELECT:
        if (mn_page == MN_MAIN)
            menu_close();
        else {
            mn_sel = mn_page == MN_SAVE ? MI_SAVE : MI_LOAD;
            mn_page = MN_MAIN;
        }
        break;
    case P_START:
        if (mn_page == MN_MAIN)
            menu_close();
        break;
    case P_A:
        if (mn_page == MN_MAIN) {
            switch (mn_sel) {
            case MI_RESUME:
                menu_close();
                break;
            case MI_SAVE:
                mn_page = MN_SAVE, mn_sel = 0;
                break;
            case MI_LOAD:
                mn_page = MN_LOAD, mn_sel = 0;
                break;
            case MI_EDITOR:
                editor_open();
                break;
            case MI_WAV:
                wav_out_toggle();
                menu_close();
                break;
            case MI_PADMAP:
                mp_open(0);
                break;
            case MI_MIDIMAP:
                mp_open(1);
                break;
            case MI_AUTOSAVE:
            case MI_LAYOUT:
                mn_change(1);
                break;
            case MI_QUIT:
                mn_confirm(3, 0, "QUIT CHOPPAH?", "AN AUTOSAVE KEEPS WHAT IS PLAYING NOW");
                break;
            }
        } else if (mn_page == MN_SAVE) {
            if (mn_slot[mn_sel].ok) {
                char t[96];
                snprintf(t, sizeof t, "OVERWRITE SLOT %d?", mn_sel + 1);
                mn_confirm(1, mn_sel, t, mn_slot[mn_sel].note);
            } else {
                slot_save(mn_sel);
                menu_close();
            }
        } else if (mn_page == MN_LOAD) {
            save_info_t *si = mn_sel < USER_SLOTS ? &mn_slot[mn_sel] : &mn_auto_info[mn_sel - USER_SLOTS];
            if (!si->ok)
                toast("SLOT %d IS EMPTY", mn_sel + 1);
            else {
                char t[96];
                snprintf(t, sizeof t, "LOAD %s?", mn_sel < USER_SLOTS ? si->name : "THIS AUTOSAVE");
                mn_confirm(2, mn_sel, t, "WHAT PLAYS NOW GOES TO AN AUTOSAVE FIRST");
            }
        }
        break;
    }
}

/* ---------------------------------------------------------------------------------------------------- drawing --- */
static void menu_row(int x, int y, int w, int h, int sel, const char *a, const char *b, const char *c, int dim)
{
    int si = fsize(h * 50 / 100), ss = fsize(h * 34 / 100);
    if (sel)
        fill(x, y, w, h, COL_HI);
    if (c && c[0]) {
        text_fit(1, si, x + h / 3, y + (h - font_of(1, si)->h) / 2 - h / 7, w * 55 / 100, a, sel ? COL_BG : dim ? COL_DIM : COL_WHITE, 0);
        text_fit(0, ss, x + h / 3, y + h * 58 / 100, w - h, c, sel ? mixc(COL_BG, COL_HI, 0.3f) : COL_GRAY, 0);
    } else
        text_fit(1, si, x + h / 3, y + (h - font_of(1, si)->h) / 2, w * 55 / 100, a, sel ? COL_BG : dim ? COL_DIM : COL_WHITE, 0);
    if (b && b[0])
        text_fit(1, si, x + w - h / 3, y + (h - font_of(1, si)->h) / 2 - (c && c[0] ? h / 7 : 0), w * 45 / 100 - h / 2,
                 b, sel ? COL_BG : COL_AMB, 2);
}
static void menu_draw(void)                /* a page of its own, under the transport (CHOPPAH plays on) */
{
    int W = g_w, x = UX(12), w = W - UX(24), y = UY(60), rows, rh = UY(50), h, i, n = mn_count(), ts = FS(22);
    char t[96], v[64];
    if (mn_page == MN_MAP) {
        mp_draw();
        return;
    }
    fill(0, y, W, UY(36), COL_HI);
    text(1, FS(19), UX(14), y + (UY(36) - font_of(1, FS(19))->h) / 2, "R36 MENU", COL_BG, 0);
    {   /* the help, as much of it as there is room for */
        static const char *const HELP = "D-PAD MOVE   A PICK   LEFT / RIGHT CHANGE   B BACK";
        int room = W - UX(40) - txt_w(1, FS(19), "R36 MENU");
        const char *hs = txt_w(1, 0, HELP) <= room ? HELP : "A PICK  B BACK";
        if (txt_w(1, 0, hs) <= room)
            text_fit(1, FS(15), W - UX(14), y + (UY(36) - font_of(1, FS(15))->h) / 2, room, hs, COL_BG, 2);
    }
    y += UY(44);
    h = g_h - y - UY(8);
    rows = h / rh - 1;
    if (rows < 1)
        rows = 1;
    if (mn_page == MN_CONFIRM) {
        text_fit(1, ts, W / 2, y + h / 2 - rh, w - 20, mn_confirm_text[0], COL_WHITE, 1);
        text_fit(0, FS(18), W / 2, y + h / 2 - rh / 4, w - 20, mn_confirm_text[1], COL_GRAY, 1);
        text_fit(1, FS(20), W / 2, y + h / 2 + rh / 2, w - 20, "A  YES        B  NO", COL_HI, 1);
        return;
    }
    snprintf(t, sizeof t, "%s", mn_page == MN_MAIN ? "CHOPPAH R36" : mn_page == MN_SAVE ? "SAVE TO SLOT" : "LOAD");
    text(1, ts, x + rh / 3, y + (rh - font_of(1, ts)->h) / 2, t, COL_HI, 0);
    text(0, FS(16), x + w - rh / 3, y + (rh - font_of(0, FS(16))->h) / 2,
         mn_page == MN_MAIN ? "CHOPPAH BOY " R36_VERSION : "", COL_GRAY, 2);
    fill(x, y + rh - 1, w, 1, COL_LINE);
    if (mn_sel < mn_top)
        mn_top = mn_sel;
    if (mn_sel >= mn_top + rows)
        mn_top = mn_sel - rows + 1;
    for (i = 0; i < rows && mn_top + i < n; i++) {
        int k = mn_top + i, ry = y + rh * (i + 1);
        v[0] = 0;
        if (mn_page == MN_MAIN) {
            static const char *const NM[MI_N] = {"RESUME", "SAVE TO SLOT", "LOAD", "SAMPLE EDITOR",
                                                 "RECORD TO WAV",                                                 "BUTTON MAPPING", "MIDI MAPPING", "AUTOSAVE",
                                                 "CHEAT SHEET", "VOLUME", "QUIT"};
            const char *sub = "";
            if (k == MI_AUTOSAVE)
                snprintf(v, sizeof v, pref_autosave_min ? "< EVERY %d MIN >" : "< OFF >", pref_autosave_min);
            else if (k == MI_LAYOUT)
                snprintf(v, sizeof v, "< %s >", pref_layout ? "ONLY WHILE HOLDING" : "ALWAYS");
            else if (k == MI_VOLUME)
                snprintf(v, sizeof v, "< %u%% >", master * 100u / 4096u);
            else if (k == MI_LOAD && mn_nautos)
                snprintf(v, sizeof v, "%d AUTOSAVES", mn_nautos);
            else if (k == MI_EDITOR)
                sub = "CUT YOUR OWN SAMPLES INTO BREAKS";
            else if (k == MI_WAV) {
                sub = wo_f ? "PICK IT AGAIN TO STOP" : "WHAT YOU HEAR, INTO THE RECORDINGS FOLDER";
                if (wo_f)
                    snprintf(v, sizeof v, "ON  %u:%02u", wo_frames / 44100u / 60u, wo_frames / 44100u % 60u);
            } else if (k == MI_PADMAP)
                sub = "EVERY BUTTON IN EVERY LAYER, THE TAPS OF START AND SELECT";
            else if (k == MI_MIDIMAP) {
                sub = "LEARN A CONTROLLER'S NOTES AND KNOBS";
                snprintf(v, sizeof v, "%s", midi_fd >= 0 ? midi_name : "NO CONTROLLER");
            }
            menu_row(x + 4, ry, w - 8, rh, k == mn_sel, NM[k], v, rh >= 44 ? sub : "", 0);
        } else {
            save_info_t *si = k < USER_SLOTS ? &mn_slot[k] : &mn_auto_info[k - USER_SLOTS];
            char nm[96], when[40] = "";
            if (si->ok)
                fmt_time(when, sizeof when, si->time);
            if (k < USER_SLOTS)
                snprintf(nm, sizeof nm, "SLOT %d", k + 1);
            else
                snprintf(nm, sizeof nm, "%s", si->ok ? si->name : "AUTOSAVE (DAMAGED)");
            menu_row(x + 4, ry, w - 8, rh, k == mn_sel, nm, k < USER_SLOTS ? (si->ok ? when : "EMPTY") : "",
                     si->ok ? si->note : "", !si->ok);
        }
    }
}
