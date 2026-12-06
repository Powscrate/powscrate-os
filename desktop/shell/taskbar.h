#ifndef POWSCRATE_SHELL_TASKBAR_H
#define POWSCRATE_SHELL_TASKBAR_H

#include "../core/state.h"

/* ---------------- Barre des tâches ---------------- */

static int taskbar_start_rect[4];
static int taskbar_icon_rects[MAX_WIN][4];
static int taskbar_widgets_rect[4];
static void draw_taskbar(void) {
    int y = FB.h - TASKBAR_H;
    fb_rect_alpha(&FB, 0, y, FB.w, TASKBAR_H, T.panel, 225);
    fb_rect(&FB, 0, y, FB.w, 1, T.panel_hi);
    /* groupe centré : Démarrer + fenêtres */
    int n = 0;
    for (int i = 0; i < MAX_WIN; i++) if (wins[i].used) n++;
    int gw = 52 + n * 52;
    int gx = FB.w / 2 - gw / 2;
    /* bouton Démarrer */
    taskbar_start_rect[0] = gx; taskbar_start_rect[1] = y + 4;
    taskbar_start_rect[2] = 48; taskbar_start_rect[3] = TASKBAR_H - 8;
    if (mx >= gx && mx < gx + 48 && my >= y && my < y + TASKBAR_H)
        fb_rrect(&FB, gx, y + 4, 48, TASKBAR_H - 8, 10, T.hover, 55);
    icon_logo(&FB, gx + 10, y + 13, 28, T.accent);
    gx += 52;
    for (int i = 0; i < MAX_WIN; i++) {
        if (!wins[i].used) continue;
        win_t *w = &wins[i];
        taskbar_icon_rects[i][0] = gx; taskbar_icon_rects[i][1] = y + 4;
        taskbar_icon_rects[i][2] = 48; taskbar_icon_rects[i][3] = TASKBAR_H - 8;
        if (w->focused && w->state != 2)
            fb_rrect(&FB, gx, y + 4, 48, TASKBAR_H - 8, 10, T.hover, 70);
        else if (mx >= gx && mx < gx + 48 && my >= y && my < y + TASKBAR_H)
            fb_rrect(&FB, gx, y + 4, 48, TASKBAR_H - 8, 10, T.hover, 40);
        draw_icon(&FB, w->app, gx + 10, y + 12, 28);
        if (w->state != 2) fb_rrect(&FB, gx + 14, y + TASKBAR_H - 5, 20, 3, 2, T.accent, 255);
        gx += 52;
    }
    /* zone de notification à droite */
    time_t now = time(NULL);
    struct tm tmv; localtime_r(&now, &tmv);
    char tb[32], db[32];
    strftime(tb, sizeof(tb), "%H:%M", &tmv);
    strftime(db, sizeof(db), "%d/%m/%Y", &tmv);
    int rx = FB.w - 16;
    int clock_w = 118;
    taskbar_widgets_rect[0] = rx - clock_w; taskbar_widgets_rect[1] = y;
    taskbar_widgets_rect[2] = clock_w; taskbar_widgets_rect[3] = TASKBAR_H;
    if (widgets_open || (mx >= rx - clock_w && mx < rx && my >= y && my < y + TASKBAR_H))
        fb_rrect(&FB, rx - clock_w, y + 4, clock_w, TASKBAR_H - 8, 10, T.hover, widgets_open ? 60 : 35);
    fb_text(&FB, rx - fb_text_w(tb, 1), y + 10, tb, 1, T.text);
    fb_text(&FB, rx - fb_text_w(db, 1), y + 28, db, 1, T.text_dim);
    fb_text(&FB, rx - clock_w - 86, y + 19, "F1  Aide", 1, T.text_dim);
}

/* ---------------- Menu Démarrer ---------------- */
static int start_rect[4];
static int start_app_rects[APP_COUNT][4];
static int start_power_rect[2][4];
static int start_search_rect[4];
static void draw_start(void) {
    int w = 620, h = 460;
    int x = FB.w / 2 - w / 2;
    int off = S.anim ? (8 - start_anim) * 3 : 0;
    int y = FB.h - TASKBAR_H - h - 12 + off;
    start_rect[0] = x; start_rect[1] = y; start_rect[2] = w; start_rect[3] = h;
    fb_rrect(&FB, x + 4, y + 10, w, h, 16, RGB(0, 0, 0), 70);
    fb_rrect(&FB, x, y, w, h, 16, T.panel, 242);
    fb_rrect(&FB, x, y, w, h, 16, T.panel_hi, 255);
    fb_rrect(&FB, x + 1, y + 1, w - 2, h - 2, 15, T.panel, 242);
    /* recherche */
    start_search_rect[0] = x + 24; start_search_rect[1] = y + 20;
    start_search_rect[2] = w - 48; start_search_rect[3] = 40;
    fb_rrect(&FB, x + 24, y + 20, w - 48, 40, 20, T.win_bg, 255);
    icon_search(&FB, x + 40, y + 30, 20, T.text_dim);
    if (search_buf[0]) fb_text(&FB, x + 72, y + 32, search_buf, 1, T.text);
    else fb_text(&FB, x + 72, y + 32, "Rechercher une application...", 1, T.text_dim);
    /* applications épinglées */
    fb_text(&FB, x + 24, y + 84, "Épinglé", 1, T.text_dim);
    char q[128]; strcpy(q, search_buf);
    for (char *p = q; *p; p++) if (*p >= 'A' && *p <= 'Z') *p += 32;
    memset(start_app_rects,0,sizeof(start_app_rects));
    int col = 0, row = 0;
    for (int i = 0; i < APP_COUNT; i++) {
        char nm[64]; strcpy(nm, APP_NAMES[i]);
        for (char *p = nm; *p; p++) if (*p >= 'A' && *p <= 'Z') *p += 32;
        if (q[0] && !strstr(nm, q)) continue;
        int tx = x + 24 + col * 140, ty = y + 112 + row * 96;
        start_app_rects[i][0] = tx; start_app_rects[i][1] = ty;
        start_app_rects[i][2] = 132; start_app_rects[i][3] = 88;
        if (mx >= tx && mx < tx + 132 && my >= ty && my < ty + 88)
            fb_rrect(&FB, tx, ty, 132, 88, 12, T.hover, 35);
        draw_icon(&FB, i, tx + 44, ty + 8, 44);
        fb_text_c(&FB, tx + 66, ty + 62, APP_NAMES[i], 1, T.text);
        if (++col == 4) { col = 0; row++; }
    }
    /* barre du bas : utilisateur + alimentation */
    fb_rect(&FB, x + 1, y + h - 62, w - 2, 1, T.panel_hi);
    icon_user(&FB, x + 24, y + h - 46, 30, T.accent);
    fb_text(&FB, x + 64, y + h - 38, "Powscrate", 1, T.text);
    start_power_rect[0][0] = x + w - 216; start_power_rect[0][1] = y + h - 52;
    start_power_rect[0][2] = 104; start_power_rect[0][3] = 40;
    start_power_rect[1][0] = x + w - 108; start_power_rect[1][1] = y + h - 52;
    start_power_rect[1][2] = 100; start_power_rect[1][3] = 40;
    int ph = (mx >= start_power_rect[0][0] && mx < start_power_rect[0][0]+start_power_rect[0][2] && my >= start_power_rect[0][1] && my < start_power_rect[0][1]+start_power_rect[0][3]);
    int rh = (mx >= start_power_rect[1][0] && mx < start_power_rect[1][0]+start_power_rect[1][2] && my >= start_power_rect[1][1] && my < start_power_rect[1][1]+start_power_rect[1][3]);
    fb_rrect(&FB, x + w - 216, y + h - 52, 104, 40, 10, ph ? T.hover_bg : T.panel_hi, 255);
    icon_power(&FB, x + w - 208, y + h - 44, 24, T.text);
    fb_text(&FB, x + w - 178, y + h - 38, "Éteindre", 1, T.text);
    fb_rrect(&FB, x + w - 108, y + h - 52, 100, 40, 10, rh ? T.hover_bg : T.panel_hi, 255);
    fb_text(&FB, x + w - 96, y + h - 38, "Redémarrer", 1, T.text);
}

/* ---------------- Widgets ---------------- */
/* draw_boot_splash() moved to graphics/render.h */

static void draw_widgets(void) {
    int w = 330;
    int x = FB.w - w, y = 0, h = FB.h - TASKBAR_H;
    fb_rect_alpha(&FB, x, y, w, h, T.panel, 215);
    fb_rect(&FB, x, y, 1, h, T.panel_hi);
    time_t now = time(NULL);
    struct tm tmv; localtime_r(&now, &tmv);
    char tb[16], db[64];
    strftime(tb, sizeof(tb), "%H:%M", &tmv);
    strftime(db, sizeof(db), "%A %d %B", &tmv);
    fb_text(&FB, x + 24, y + 24, "Widgets", 2, T.text);
    fb_text(&FB, x + 24, y + 64, tb, 4, T.text);
    fb_text(&FB, x + 24, y + 104, db, 1, T.text_dim);
    /* calendrier */
    int cy = y + 140;
    fb_text(&FB, x + 24, cy, "Calendrier", 1, T.text);
    char mb[32]; strftime(mb, sizeof(mb), "%B %Y", &tmv);
    fb_text(&FB, x + 24, cy + 20, mb, 1, T.accent2);
    struct tm first = tmv; first.tm_mday = 1;
    mktime(&first);
    int dim = 31, mdays[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
    dim = mdays[tmv.tm_mon];
    if (tmv.tm_mon == 1 && ((tmv.tm_year + 1900) % 4 == 0)) dim = 29;
    const char *jd[7] = { "L", "M", "M", "J", "V", "S", "D" };
    for (int i = 0; i < 7; i++) fb_text_c(&FB, x + 24 + i * 40 + 12, cy + 44, jd[i], 1, T.text_dim);
    for (int d = 1; d <= dim; d++) {
        struct tm t2 = tmv; t2.tm_mday = d; mktime(&t2);
        int wd = (t2.tm_wday + 6) % 7;
        int cell = (first.tm_wday + 6) % 7 + d - 1;
        int px = x + 24 + (cell % 7) * 40, py = cy + 66 + (cell / 7) * 26;
        if (d == tmv.tm_mday) fb_circle(&FB, px + 12, py + 8, 11, T.accent, 255);
        fb_text_c(&FB, px + 12, py + 3, (char[]){ '0' + d / 10, '0' + d % 10, 0 }, 1, d == tmv.tm_mday ? RGB(255, 255, 255) : T.text);
        (void)wd;
    }
    /* système */
    int sy = cy + 66 + 6 * 26 + 16;
    fb_text(&FB, x + 24, sy, "Système", 1, T.text);
    long ramT = 0, ramA = 0;
    FILE *f = fopen("/proc/meminfo", "r");
    if (f) {
        char line[128];
        while (fgets(line, sizeof(line), f)) {
            if (!strncmp(line, "MemTotal:", 9)) sscanf(line, "%*s %ld", &ramT);
            if (!strncmp(line, "MemAvailable:", 13)) sscanf(line, "%*s %ld", &ramA);
        }
        fclose(f);
    }
    int ramP = ramT ? (int)((ramT - ramA) * 100 / ramT) : 0;
    char rb[64];
    snprintf(rb, sizeof(rb), "RAM : %d%% (%ld Mo)", ramP, (ramT - ramA) / 1024);
    fb_text(&FB, x + 24, sy + 24, rb, 1, T.text_dim);
    fb_rrect(&FB, x + 24, sy + 44, w - 48, 10, 5, T.panel_hi, 255);
    fb_rrect(&FB, x + 24, sy + 44, (w - 48) * ramP / 100, 10, 5, T.accent, 255);
    snprintf(rb, sizeof(rb), "Météo : service non disponible");
    fb_text(&FB, x + 24, sy + 72, rb, 1, T.text_dim);
}


#endif
