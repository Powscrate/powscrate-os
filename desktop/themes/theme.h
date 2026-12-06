#ifndef POWSCRATE_THEME_H
#define POWSCRATE_THEME_H

#include "../core/state.h"

static void settings_load(void) {
    const char *home = getenv("HOME");
    if (!home || snprintf(settings_path, sizeof(settings_path), "%s/.config/powscrate.conf", home) >= (int)sizeof(settings_path)) {
        settings_path[0] = 0; return;
    }
    FILE *f = fopen(settings_path, "r");
    if (!f) return;
    settings_t value = {0};
    int fields = fscanf(f, "POWSCRATE1 %d %d %d %d %d %d", &value.dark, &value.accent, &value.wall,
               &value.anim, &value.pointer_speed, &value.keyboard_fr);
    if (fields >= 5 && (value.keyboard_fr == 0 || value.keyboard_fr == 1) &&
        (value.dark == 0 || value.dark == 1) && value.accent >= 0 && value.accent < 4 &&
        value.wall >= 0 && value.wall < 3 && (value.anim == 0 || value.anim == 1) &&
        value.pointer_speed >= 50 && value.pointer_speed <= 200) S = value;
    fclose(f);
}
static int settings_save(void) {
    if (!settings_path[0]) return 0;
    char dir[1024], tmp[1100];
    snprintf(dir, sizeof(dir), "%s/.config", getenv("HOME") ? getenv("HOME") : "/root");
    if (mkdir(dir, 0700) != 0 && errno != EEXIST) return 0;
    snprintf(tmp, sizeof(tmp), "%s.tmp", settings_path);
    FILE *f = fopen(tmp, "w");
    if (!f) return 0;
    int ok = fprintf(f, "POWSCRATE1 %d %d %d %d %d %d\n", S.dark, S.accent, S.wall, S.anim, S.pointer_speed, S.keyboard_fr) > 0;
    if (fflush(f) != 0 || fsync(fileno(f)) != 0) ok = 0;
    if (fclose(f) != 0) ok = 0;
    if (ok && rename(tmp, settings_path) == 0) return 1;
    unlink(tmp); return 0;
}
static theme_t T;

static void theme_apply(void) {
    T.accent = ACCENTS[S.accent];
    T.accent2 = blend(T.accent, RGB(255, 255, 255), 90);
    if (S.dark) {
        T.panel = RGB(24, 24, 34);
        T.panel_hi = RGB(52, 52, 68);
        T.win_bg = RGB(30, 30, 42);
        T.win_border = RGB(70, 70, 92);
        T.titlebar = RGB(38, 38, 52);
        T.text = RGB(242, 242, 248);
        T.text_dim = RGB(158, 158, 176);
        T.hover = RGB(255, 255, 255);
        T.hover_bg = RGB(58, 62, 78);
    } else {
        T.panel = RGB(240, 240, 246);
        T.panel_hi = RGB(255, 255, 255);
        T.win_bg = RGB(250, 250, 253);
        T.win_border = RGB(190, 190, 205);
        T.titlebar = RGB(238, 238, 245);
        T.text = RGB(28, 28, 40);
        T.text_dim = RGB(105, 105, 122);
        T.hover = RGB(20, 20, 30);
        T.hover_bg = RGB(226, 230, 240);
    }
}

#endif
