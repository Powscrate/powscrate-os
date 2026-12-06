#ifndef POWSCRATE_SHELL_WM_H
#define POWSCRATE_SHELL_WM_H

#include "../core/state.h"

/* ---------------- Fenêtres ---------------- */

typedef struct {
    int used, app, x, y, w, h, state; /* state: 0 normal, 1 max, 2 min */
    int sx, sy, sw, sh, z, focused, anim, content_scroll;
    void *st;
    char title[64];
} win_t;
static win_t wins[MAX_WIN];
static int ztop = 1, win_seq = 0;

static win_t *win_open(int app) {
    for (int i = 0; i < MAX_WIN; i++) if (!wins[i].used) {
        win_t *w = &wins[i];
        memset(w, 0, sizeof(*w));
        w->used = 1; w->app = app; w->anim = S.anim ? 0 : 8;
        int n = win_seq++;
        w->w = 660; w->h = 440;
        w->x = 90 + (n % 5) * 34; w->y = 50 + (n % 5) * 30;
        if (w->x + w->w > FB.w - 20) w->x = 60;
        if (w->y + w->h > FB.h - TASKBAR_H - 20) w->y = 40;
        strncpy(w->title, APP_NAMES[app], sizeof(w->title) - 1);
        if (app == APP_TERM) { w->st = calloc(1, sizeof(term_t)); if (w->st) term_spawn(w->st, 80, 24); }
        if (app == APP_FILES) { w->st = calloc(1, sizeof(files_t)); if (w->st) files_init(w->st); }
        if (app == APP_MONITOR) w->st = calloc(1,sizeof(monitor_t));
        if (app == APP_EDITOR) {
            w->st = calloc(1,sizeof(editor_t));
            if (w->st) {
                char path[1024];
                snprintf(path,sizeof(path),"%s/Documents/Notes.txt",getenv("HOME") ? getenv("HOME") : "/root");
                editor_load(w->st,path);
            }
        }
        if ((app == APP_TERM || app == APP_FILES || app == APP_EDITOR || app == APP_MONITOR) && !w->st) { w->used = 0; return NULL; }
        w->w = w->w < FB.w - 20 ? w->w : FB.w - 20;
        w->h = w->h < FB.h - TASKBAR_H - 20 ? w->h : FB.h - TASKBAR_H - 20;
        w->x = clampi(w->x,0,FB.w-w->w); w->y = clampi(w->y,0,FB.h-TASKBAR_H-w->h);
        w->z = ztop++;
        for (int j = 0; j < MAX_WIN; j++) wins[j].focused = 0;
        w->focused = 1;
        return w;
    }
    return NULL;
}
static void win_focus(win_t *w);
static void win_close(win_t *w) {
    if (w->app == APP_EDITOR && w->st) {
        editor_t *e = w->st;
        if (e->dirty && !e->close_armed) {
            e->close_armed = 1;
            snprintf(e->message,sizeof(e->message),"Non enregistré : Ctrl+S pour sauver ; refermer pour abandonner.");
            return;
        }
    }
    if (w->app == APP_TERM && w->st) {
        term_t *t = w->st;
        if (t->pid > 0) { kill(t->pid, SIGTERM); }
        if (t->master >= 0) close(t->master);
    }
    int was_focused = w->focused;
    free(w->st);
    memset(w, 0, sizeof(*w));
    if (was_focused) {
        win_t *next = NULL;
        for (int i=0; i<MAX_WIN; i++) if (wins[i].used && wins[i].state != 2 && (!next || wins[i].z>next->z)) next=&wins[i];
        if (next) win_focus(next);
    }
}
static void win_focus(win_t *w) {
    w->z = ztop++;
    for (int j = 0; j < MAX_WIN; j++) wins[j].focused = 0;
    w->focused = 1;
    if (w->state == 2) w->state = 0;
}
static win_t *win_at(int x, int y) {
    win_t *best = NULL;
    for (int i = 0; i < MAX_WIN; i++) {
        win_t *w = &wins[i];
        if (!w->used || w->state == 2) continue;
        if (x >= w->x && x < w->x + w->w && y >= w->y && y < w->y + w->h)
            if (!best || w->z > best->z) best = w;
    }
    return best;
}



static int drag_mode = 0; /* 1 = déplacer, 2 = redimensionner */
static win_t *drag_win = NULL;
static int drag_dx = 0, drag_dy = 0;
static long long last_click_t;
static int last_click_target = -1;

static void drag_update(void) {
    if (!drag_win || !mouse_down) { drag_mode = 0; drag_win = NULL; return; }
    if (drag_mode == 1 && drag_win->state == 0) {
        drag_win->x = clampi(mx - drag_dx, -drag_win->w + 80, FB.w - 80);
        drag_win->y = clampi(my - drag_dy, 0, FB.h - TASKBAR_H - 30);
    } else if (drag_mode == 2) {
        drag_win->w = clampi(mx - drag_win->x, drag_win->app == APP_SETTINGS ? 400 : 320, FB.w - drag_win->x);
        drag_win->h = clampi(my - drag_win->y, 220, FB.h - TASKBAR_H - drag_win->y);
    }
}

#endif
