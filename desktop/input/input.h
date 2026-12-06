#ifndef POWSCRATE_INPUT_INPUT_H
#define POWSCRATE_INPUT_INPUT_H

#include "../core/state.h"

/* ---------------- Entrées : souris (/dev/input/mice) ---------------- */

static int pointer_fd = -1;
static int pointer_carry_x, pointer_carry_y;
static void pointer_motion(int dx, int dy) {
    pointer_carry_x += dx * S.pointer_speed;
    pointer_carry_y += dy * S.pointer_speed;
    mx = clampi(mx + pointer_carry_x / 100, 0, FB.w - 1);
    my = clampi(my + pointer_carry_y / 100, 0, FB.h - 1);
    pointer_carry_x %= 100; pointer_carry_y %= 100;
}
static int mice_fd = -1;
static uint8_t mice_buf[128];
static int mice_len = 0;
static void mouse_poll(void) {
    if (pointer_fd >= 0) {
        struct input_event ev;
        while (read(pointer_fd, &ev, sizeof(ev)) == sizeof(ev)) {
            needs_redraw = 1;
            if (ev.type == EV_REL) {
                if (ev.code == REL_X) pointer_motion(ev.value, 0);
                if (ev.code == REL_Y) pointer_motion(0, ev.value);
                if (ev.code == REL_WHEEL) wheel_delta += ev.value;
            } else if (ev.type == EV_KEY && ev.code == BTN_LEFT) {
                if (ev.value && !mouse_down) mouse_click = 1;
                mouse_down = ev.value != 0;
            } else if (ev.type == EV_KEY && ev.code == BTN_RIGHT) {
                if (ev.value && !mouse_right_down) mouse_right_click = 1;
                mouse_right_down = ev.value != 0;
            }
        }
        return;
    }
    if (mice_fd < 0) return;
    ssize_t r = read(mice_fd, mice_buf + mice_len, sizeof(mice_buf) - mice_len);
    if (r <= 0) return;
    needs_redraw = 1;
    mice_len += r;
    int i = 0;
    while (mice_len - i >= 3) {
        uint8_t b0 = mice_buf[i];
        /* /dev/input/mice reste en protocole PS/2 à 3 octets. */
        if (!(b0 & 0x08)) { i++; continue; }
        int pkt = 3;
        if (mice_len - i < pkt) break;
        int dx = mice_buf[i + 1] + ((b0 & 0x10) ? 0x100 : 0);
        if (dx & 0x100) dx -= 0x200;
        int dy = mice_buf[i + 2] + ((b0 & 0x20) ? 0x100 : 0);
        if (dy & 0x100) dy -= 0x200;
        if (!(b0 & 0xc0)) pointer_motion(dx, -dy);
        int btn = b0 & 7;
        if (btn & 1) { if (!mouse_down) mouse_click = 1; mouse_down = 1; }
        else mouse_down = 0;
        if (btn & 2) { if (!mouse_right_down) mouse_right_click = 1; mouse_right_down = 1; }
        else mouse_right_down = 0;
        if (pkt == 4) wheel_delta += (int8_t)mice_buf[i + 3];
        i += pkt;
    }
    memmove(mice_buf, mice_buf + i, mice_len - i);
    mice_len -= i;
}

/* ---------------- Entrées : clavier (evdev) ---------------- */
static int kbd_fd = -1;
static void key_handle(int code, int val);
static void kbd_poll(void) {
    if (kbd_fd < 0) return;
    struct input_event ev;
    while (read(kbd_fd, &ev, sizeof(ev)) == sizeof(ev)) {
        needs_redraw = 1;
        if (ev.type == EV_KEY) key_handle(ev.code, ev.value);
    }
}
static char key_map(int code, int *handled) {
    *handled = 1;
    const char *low = "1234567890";
    const char *up = "!@#$%^&*()";
    switch (code) {
    case KEY_Q: return shift_down ? 'Q' : 'q';
    case KEY_W: return shift_down ? 'W' : 'w';
    case KEY_E: return shift_down ? 'E' : 'e';
    case KEY_R: return shift_down ? 'R' : 'r';
    case KEY_T: return shift_down ? 'T' : 't';
    case KEY_Y: return shift_down ? 'Y' : 'y';
    case KEY_U: return shift_down ? 'U' : 'u';
    case KEY_I: return shift_down ? 'I' : 'i';
    case KEY_O: return shift_down ? 'O' : 'o';
    case KEY_P: return shift_down ? 'P' : 'p';
    case KEY_A: return shift_down ? 'A' : 'a';
    case KEY_S: return shift_down ? 'S' : 's';
    case KEY_D: return shift_down ? 'D' : 'd';
    case KEY_F: return shift_down ? 'F' : 'f';
    case KEY_G: return shift_down ? 'G' : 'g';
    case KEY_H: return shift_down ? 'H' : 'h';
    case KEY_J: return shift_down ? 'J' : 'j';
    case KEY_K: return shift_down ? 'K' : 'k';
    case KEY_L: return shift_down ? 'L' : 'l';
    case KEY_Z: return shift_down ? 'Z' : 'z';
    case KEY_X: return shift_down ? 'X' : 'x';
    case KEY_C: return shift_down ? 'C' : 'c';
    case KEY_V: return shift_down ? 'V' : 'v';
    case KEY_B: return shift_down ? 'B' : 'b';
    case KEY_N: return shift_down ? 'N' : 'n';
    case KEY_M: return shift_down ? 'M' : 'm';
    case KEY_SPACE: return ' ';
    case KEY_MINUS: return shift_down ? '_' : '-';
    case KEY_EQUAL: return shift_down ? '+' : '=';
    case KEY_SLASH: return shift_down ? '?' : '/';
    case KEY_DOT: return shift_down ? '>' : '.';
    case KEY_COMMA: return shift_down ? '<' : ',';
    case KEY_SEMICOLON: return shift_down ? ':' : ';';
    case KEY_APOSTROPHE: return shift_down ? '"' : '\'';
    case KEY_LEFTBRACE: return shift_down ? '{' : '[';
    case KEY_RIGHTBRACE: return shift_down ? '}' : ']';
    case KEY_BACKSLASH: return shift_down ? '|' : '\\';
    case KEY_GRAVE: return shift_down ? '~' : '`';
    default:
        if (code >= KEY_1 && code <= KEY_0) {
            int i = code - KEY_1;
            return shift_down ? up[i] : low[i];
        }
        *handled = 0;
        return 0;
    }
}
static const char *key_text(int code, char out[8]) {
    if (S.keyboard_fr) {
        if (code >= KEY_1 && code <= KEY_0 && !shift_down) {
            const char *digits[] = {"&","é","\"","'","(","-","è","_","ç","à"};
            return digits[code-KEY_1];
        }
        if (code >= KEY_1 && code <= KEY_0 && shift_down) { out[0] = "1234567890"[code-KEY_1]; out[1]=0; return out; }
        if (code == KEY_A) code = KEY_Q;
        else if (code == KEY_Q) code = KEY_A;
        else if (code == KEY_W) code = KEY_Z;
        else if (code == KEY_Z) code = KEY_W;
        else if (code == KEY_SEMICOLON) return shift_down ? "M" : "m";
        else if (code == KEY_M) return shift_down ? "?" : ",";
        else if (code == KEY_COMMA) return shift_down ? "." : ";";
        else if (code == KEY_DOT) return shift_down ? "/" : ":";
        else if (code == KEY_SLASH) return shift_down ? "§" : "!";
        else if (code == KEY_MINUS) return shift_down ? "°" : ")";
        else if (code == KEY_EQUAL) return shift_down ? "+" : "=";
        else if (code == KEY_APOSTROPHE) return shift_down ? "%" : "ù";
        else if (code == KEY_LEFTBRACE) return shift_down ? "¨" : "^";
        else if (code == KEY_RIGHTBRACE) return shift_down ? "£" : "$";
        else if (code == KEY_BACKSLASH) return shift_down ? "µ" : "*";
        else if (code == KEY_GRAVE) return "²";
    }
    int handled; out[0] = key_map(code,&handled); out[1] = 0;
    return handled ? out : NULL;
}
static void key_handle(int code, int val) {
    if (code == KEY_LEFTSHIFT || code == KEY_RIGHTSHIFT) { shift_down = val > 0; return; }
    if (code == KEY_LEFTALT || code == KEY_RIGHTALT) { alt_down = val > 0; return; }
    if (code == KEY_LEFTCTRL || code == KEY_RIGHTCTRL) { ctrl_down = val > 0; return; }
    if (val == 0) return;
    if (prompt_open) {
        if (code == KEY_ESC) { prompt_open = 0; return; }
        if (code == KEY_ENTER) { prompt_apply(); return; }
        if (code == KEY_BACKSPACE) {
            int l=(int)strlen(prompt_buf);
            if (l>0) { l--; while(l>0 && ((unsigned char)prompt_buf[l]&0xC0)==0x80) l--; prompt_buf[l]=0; }
            return;
        }
        char out[8]; const char *text = key_text(code,out);
        if (text && strlen(prompt_buf)+strlen(text) < sizeof(prompt_buf)-1) strcat(prompt_buf,text);
        return;
    }
    if ((ctrl_down && code == KEY_W) || (alt_down && code == KEY_F4)) {
        for (int i=0; i<MAX_WIN; i++) if (wins[i].used && wins[i].focused) { win_close(&wins[i]); return; }
    }
    if (alt_down && code == KEY_TAB) {
        win_t *candidate = NULL;
        for (int i=0; i<MAX_WIN; i++) if (wins[i].used && !wins[i].focused &&
            (!candidate || wins[i].z < candidate->z)) candidate = &wins[i];
        if (candidate) win_focus(candidate);
        return;
    }
    if (code == KEY_LEFTMETA) { start_open = !start_open; if (start_open) { start_anim = 0; search_buf[0] = 0; } return; }
    if (code == KEY_ESC) { start_open = 0; widgets_open = 0; return; }
    if (ctrl_down && code == KEY_N) {
        int in_files = 0;
        for (int i=0; i<MAX_WIN; i++) if (wins[i].used && wins[i].focused && wins[i].app == APP_FILES) in_files=1;
        if (!in_files) { win_open(APP_EDITOR); return; }
    }
    if (ctrl_down && code == KEY_T) { win_open(APP_TERM); return; }
    if (ctrl_down && code == KEY_COMMA) { win_open(APP_SETTINGS); return; }
    if (code == KEY_F3) { win_open(APP_MONITOR); return; }
    if (code == KEY_F6) { S.keyboard_fr = !S.keyboard_fr; if (!demo_mode) settings_saved = settings_save() ? 1 : -1; return; }
    if (code == KEY_F1) { win_open(APP_ABOUT); return; }
    if (code == KEY_F2) { widgets_open = !widgets_open; return; }
    if (start_open) {
        if (code == KEY_BACKSPACE) { int l = strlen(search_buf); if (l > 0) { l--; while (l > 0 && ((unsigned char)search_buf[l] & 0xc0) == 0x80) l--; search_buf[l] = 0; } return; }
        if (code == KEY_ENTER) {
            char q[128]; strcpy(q, search_buf);
            for (char *p = q; *p; p++) if (*p >= 'A' && *p <= 'Z') *p += 32;
            for (int i = 0; i < APP_COUNT; i++) {
                char nm[64]; strcpy(nm, APP_NAMES[i]);
                for (char *p = nm; *p; p++) if (*p >= 'A' && *p <= 'Z') *p += 32;
                if (!q[0] || strstr(nm, q)) { win_open(i); start_open = 0; return; }
            }
            return;
        }
        char out[8]; const char *text = key_text(code,out);
        if (text && strlen(search_buf)+strlen(text) < sizeof(search_buf)) strcat(search_buf,text);
        return;
    }
    /* fenêtre terminal focalisée ? */
    win_t *fw = NULL;
    for (int i = 0; i < MAX_WIN; i++) if (wins[i].used && wins[i].focused) fw = &wins[i];
    if (fw && fw->app == APP_EDITOR) {
        editor_t *e = fw->st;
        if (ctrl_down && code == KEY_S) { editor_save(e); return; }
        if (ctrl_down && code == KEY_Z) { editor_undo(e); return; }
        if (ctrl_down && code == KEY_C) {
            size_t n = e->len < sizeof(clipboard_text)-1 ? e->len : sizeof(clipboard_text)-1;
            memcpy(clipboard_text, e->text, n); clipboard_text[n] = 0;
            snprintf(e->message,sizeof(e->message),"Texte copié.");
            return;
        }
        if (ctrl_down && code == KEY_V) {
            if (clipboard_text[0]) { editor_insert(e,clipboard_text); snprintf(e->message,sizeof(e->message),"Texte collé."); }
            return;
        }
        if (ctrl_down && code == KEY_A) {
            e->pos = e->len; snprintf(e->message,sizeof(e->message),"Curseur en fin de document (Ctrl+C copie tout)."); return;
        }
        if (ctrl_down) return;
        if (code == KEY_LEFT) e->pos = editor_prev(e,e->pos);
        else if (code == KEY_RIGHT) e->pos = editor_next(e,e->pos);
        else if (code == KEY_HOME) e->pos = editor_line_start(e,e->pos);
        else if (code == KEY_END) e->pos = editor_line_end(e,e->pos);
        else if (code == KEY_UP || code == KEY_DOWN || code == KEY_PAGEUP || code == KEY_PAGEDOWN) {
            int direction = (code == KEY_UP || code == KEY_PAGEUP) ? -1 : 1;
            int amount = (code == KEY_PAGEUP || code == KEY_PAGEDOWN) ? 12 : 1;
            int row = editor_line(e) + direction*amount;
            e->pos = editor_at(e,row > 0 ? row : 0,editor_column(e));
        } else if (code == KEY_BACKSPACE) editor_delete(e,1);
        else if (code == KEY_DELETE) editor_delete(e,0);
        else if (code == KEY_ENTER) editor_insert(e,"\n");
        else if (code == KEY_TAB) editor_insert(e,"    ");
        else { char out[8]; const char *text = key_text(code,out); if (text) editor_insert(e,text); }
        e->follow = 1;
        return;
    }
    if (fw && (fw->app == APP_SETTINGS || fw->app == APP_ABOUT) &&
        (code == KEY_PAGEDOWN || code == KEY_PAGEUP)) {
        int limit = (fw->app == APP_SETTINGS ? 660 : 420) - (fw->h - TITLE_H - 2);
        fw->content_scroll = clampi(fw->content_scroll + (code == KEY_PAGEDOWN ? 120 : -120),
                                   0, limit > 0 ? limit : 0);
        return;
    }
    if (fw && fw->app == APP_TERM) {
        term_t *t = fw->st;
        if (ctrl_down && shift_down && code == KEY_V) {
            if (clipboard_text[0]) term_write(t, clipboard_text);
            return;
        }
        if (ctrl_down && shift_down && code == KEY_C) {
            /* copie la dernière ligne visible du terminal */
            if (t->nlines > 0) snprintf(clipboard_text,sizeof(clipboard_text),"%s",t->lines[t->nlines-1]);
            return;
        }
        if (ctrl_down && code == KEY_BACKSPACE) { term_write(t, "\x17"); return; }
        if (ctrl_down && code >= KEY_A && code <= KEY_Z) {
            static const char letters[] = "abcdefghijklmnopqrstuvwxyz";
            char c = letters[code - KEY_A];
            char ctl[2] = { (char)(c - 'a' + 1), 0 };
            term_write(t, ctl);
            return;
        }
        if (code == KEY_ENTER) { term_write(t, "\r"); return; }
        if (code == KEY_BACKSPACE) { term_write(t, "\x7f"); return; }
        if (code == KEY_TAB) { term_write(t, "\t"); return; }
        if (code == KEY_UP) { term_write(t, "\x1b[A"); return; }
        if (code == KEY_DOWN) { term_write(t, "\x1b[B"); return; }
        if (code == KEY_RIGHT) { term_write(t, "\x1b[C"); return; }
        if (code == KEY_LEFT) { term_write(t, "\x1b[D"); return; }
        if (code == KEY_HOME) { term_write(t, "\x1b[H"); return; }
        if (code == KEY_END) { term_write(t, "\x1b[F"); return; }
        if (code == KEY_DELETE) { term_write(t, "\x1b[3~"); return; }
        if (code == KEY_PAGEUP) { term_write(t, "\x1b[5~"); return; }
        if (code == KEY_PAGEDOWN) { term_write(t, "\x1b[6~"); return; }
        char out[8]; const char *text = key_text(code,out);
        if (text) term_write(t,text);
        return;
    }
    if (fw && fw->app == APP_FILES) {
        files_t *fs = fw->st;
        if (code == KEY_UP && fs->sel > 0) fs->sel--;
        if (code == KEY_DOWN && fs->sel < fs->n - 1) fs->sel++;
        if (code == KEY_ENTER) files_open_selected(fs);
        if (code == KEY_F5) files_refresh(fs);
        if (ctrl_down && code == KEY_N) files_new(fs,shift_down);
        if (code == KEY_F2 && fs->sel>=0 && fs->sel<fs->n) prompt_begin(1,(int)(fw-wins),"Renommer",fs->names[fs->sel]);
        if (code == KEY_DELETE && fs->sel>=0 && fs->sel<fs->n) {
            confirm_action=3; confirm_target_win=(int)(fw-wins);
            snprintf(confirm_path,sizeof(confirm_path),"%s/%s",fs->path,fs->names[fs->sel]);
            snprintf(confirm_label,sizeof(confirm_label),"Supprimer \"%s\" ?", fs->names[fs->sel]);
        }
        if (ctrl_down && code == KEY_C && fs->sel>=0 && fs->sel<fs->n && !fs->isdir[fs->sel]) {
            snprintf(clipboard_path,sizeof(clipboard_path),"%s/%s",fs->path,fs->names[fs->sel]);
            clipboard_cut = 0; snprintf(fs->message,sizeof(fs->message),"Copié: %s",fs->names[fs->sel]);
        }
        if (ctrl_down && code == KEY_V && clipboard_path[0]) {
            const char *base=strrchr(clipboard_path,'/'); base=base?base+1:clipboard_path;
            char dst[1600]; snprintf(dst,sizeof(dst),"%s/%s",fs->path,base);
            int ok = copy_file_simple(clipboard_path,dst);
            if (ok && clipboard_cut) { unlink(clipboard_path); clipboard_path[0]=0; clipboard_cut=0; }
            files_refresh(fs); snprintf(fs->message,sizeof(fs->message), ok ? "Collé." : "Collage impossible.");
        }
        if (code == KEY_BACKSPACE) {
            char *p = strrchr(fs->path, '/');
            if (p) { if (p == fs->path) p[1] = 0; else *p = 0; }
            files_refresh(fs);
        }
    }
}

/* ---------------- Clics souris ---------------- */
/* drag state moved to shell/wm.h */

static int in_rect(int x, int y, int *r) { return x >= r[0] && x < r[0] + r[2] && y >= r[1] && y < r[1] + r[3]; }

static void app_click_impl(win_t *w, int lx, int ly) {
    ly += w->content_scroll;
    if (w->app == APP_EDITOR) {
        editor_t *e = w->st;
        if (ly >= 5 && ly < 29 && lx >= 8 && lx < 100) { editor_save(e); return; }
        if (ly >= 38 && ly < w->h-TITLE_H-30) {
            e->pos = editor_at(e,e->top+(ly-40 > 0 ? ly-40 : 0)/18,
                              e->left+(lx-14 > 0 ? lx-14 : 0)/8);
            e->follow = 1;
        }
    } else if (w->app == APP_FILES) {
        files_t *fs = w->st;
        if (ly >= 6 && ly < 32) {
            if (lx >= 8 && lx < 92) {
                char *p = strrchr(fs->path, '/');
                if (p) { if (p == fs->path) p[1] = 0; else *p = 0; }
                files_refresh(fs); return;
            }
            if (lx >= 98 && lx < 182) { files_new(fs,0); return; }
            if (lx >= 188 && lx < 272) { files_new(fs,1); return; }
            if (lx >= 278 && lx < 362) { fs->view = 0; return; }
            if (lx >= 368 && lx < 452) { fs->view = 1; return; }
        }
        int idx = -1;
        if (fs->view == 1) {
            int cellW=104, cellH=96, cols=(w->w-20)/cellW; if(cols<1) cols=1;
            int rows=(w->h-TITLE_H-116)/cellH; if(rows<1) rows=1;
            int start=(fs->scroll/cols)*cols;
            int relY = ly - 82;
            int relX = lx - 10;
            if (relY >= 0 && relX >= 0) {
                int r = relY / cellH, c = relX / cellW;
                if (c >= 0 && c < cols && r >= 0 && r < rows) idx = start + r*cols + c;
            }
        } else {
            idx = fs->scroll + (ly - 100) / 28;
            if (!(ly >= 100 && ly < w->h-TITLE_H-30)) idx = -1;
        }
        if (idx >= 0 && idx < fs->n) {
            struct timespec ts; clock_gettime(CLOCK_MONOTONIC,&ts);
            long long tick = (long long)ts.tv_sec*1000+ts.tv_nsec/1000000;
            if (fs->sel == idx && tick-fs->last_select_ms <= 400) files_open_selected(fs);
            else fs->sel = idx;
            fs->last_select_ms = tick;
        }
    } else if (w->app == APP_SETTINGS) {
        if (ly >= 112 && ly < 142) {
            if (lx >= 170 && lx < 266) { S.dark = 1; theme_apply(); return; }
            if (lx >= 276 && lx < 372) { S.dark = 0; theme_apply(); return; }
        }
        for (int i=0; i<4; i++) if (lx >= 170+i*48 && lx < 202+i*48 && ly >= 152 && ly < 188) { S.accent=i; theme_apply(); return; }
        for (int i=0; i<3; i++) if (lx >= 24+i*136 && lx < 144+i*136 && ly >= 304 && ly < 374) { S.wall=i; wallpaper_render(); return; }
        if (lx >= 280 && lx < 332 && ly >= 442 && ly < 470) { S.anim = !S.anim; return; }
        if (ly >= 488 && ly < 518) {
            for (int i=0; i<3; i++) if (lx >= 170+i*92 && lx < 254+i*92) { S.pointer_speed = (i+1)*50; return; }
        }
        if (ly >= 600 && ly < 630) {
            if (lx >= 276 && lx < 372) { S.keyboard_fr=0; return; }
            if (lx >= 382 && lx < 478) { S.keyboard_fr=1; return; }
        }
    }
}

static void app_click(win_t *w, int lx, int ly) {
    settings_t previous = S;
    app_click_impl(w, lx, ly);
    if (!demo_mode && memcmp(&previous, &S, sizeof(S))) settings_saved = settings_save() ? 1 : -1;
}

static int confirm_click(void);
static int ctx_click(void);
static int prompt_click(void);
static void mouse_event(void) {
    if (!mouse_click) return;
    mouse_click = 0;
    if (prompt_open) { prompt_click(); return; }
    if (confirm_action) { confirm_click(); return; }
    if (ctx_open) { if (ctx_click()) return; }
    struct timespec click_time;
    clock_gettime(CLOCK_MONOTONIC, &click_time);
    long long now = (long long)click_time.tv_sec * 1000 + click_time.tv_nsec / 1000000;
    /* 1. menu Démarrer */
    if (start_open) {
        if (in_rect(mx, my, start_search_rect)) return;
        for (int i = 0; i < APP_COUNT; i++)
            if (in_rect(mx, my, start_app_rects[i])) { win_open(i); start_open = 0; return; }
        if (in_rect(mx, my, start_power_rect[0])) { start_open=0; confirm_action = 1; return; }
        if (in_rect(mx, my, start_power_rect[1])) { start_open=0; confirm_action = 2; return; }
        if (!in_rect(mx, my, start_rect)) start_open = 0;
        return;
    }
    /* 2. barre des tâches */
    if (my >= FB.h - TASKBAR_H) {
        if (in_rect(mx, my, taskbar_start_rect)) { start_open = 1; start_anim = 0; search_buf[0] = 0; return; }
        if (in_rect(mx, my, taskbar_widgets_rect)) { widgets_open = !widgets_open; return; }
        for (int i = 0; i < MAX_WIN; i++)
            if (wins[i].used && in_rect(mx, my, taskbar_icon_rects[i])) {
                win_t *w = &wins[i];
                if (w->focused && w->state != 2) w->state = 2;
                else win_focus(w);
                return;
            }
        return;
    }
    /* 3. fenêtres */
    win_t *w = win_at(mx, my);
    if (w) {
        win_focus(w);
        int lx = mx - w->x, ly = my - w->y;
        int bw = 46, bx = w->w - 1 - bw * 3;
        if (ly < TITLE_H) {
            if (lx >= bx + bw * 2) { win_close(w); return; }              /* fermer */
            if (lx >= bx + bw && lx < bx + bw * 2) {                       /* agrandir */
                if (w->state == 1) { w->x = w->sx; w->y = w->sy; w->w = w->sw; w->h = w->sh; w->state = 0; }
                else { w->sx = w->x; w->sy = w->y; w->sw = w->w; w->sh = w->h;
                       w->x = 0; w->y = 0; w->w = FB.w; w->h = FB.h - TASKBAR_H; w->state = 1; }
                return;
            }
            if (lx >= bx && lx < bx + bw) { w->state = 2; return; }        /* réduire */
            drag_mode = 1; drag_win = w; drag_dx = lx; drag_dy = ly;
            return;
        }
        if (lx > w->w - 14 && ly > w->h - 14) { drag_mode = 2; drag_win = w; return; }
        app_click(w, lx, ly - TITLE_H);
        return;
    }
    /* 4. icônes du bureau (double-clic = ouvrir) */
    for (int i = 0; i < APP_COUNT; i++) {
        if (in_rect(mx, my, desk_rects[i])) {
            if (desk_sel == i && now - last_click_t <= 400 && last_click_target == i) {
                win_open(i); desk_sel = -1;
            } else desk_sel = i;
            last_click_t = now; last_click_target = i;
            return;
        }
    }
    desk_sel = -1;
    widgets_open = 0;
}
/* context menu/dialog helpers moved to shell/menus_dialogs.h */
static void mouse_right_event(void) {
    if (!mouse_right_click) return;
    mouse_right_click = 0;
    if (confirm_action) { confirm_action = 0; return; }
    if (ctx_open) { ctx_clear(); return; }
    if (start_open) { start_open = 0; return; }
    if (widgets_open) { widgets_open = 0; return; }
    for (int i = 0; i < MAX_WIN; i++) {
        if (wins[i].used && in_rect(mx,my,taskbar_icon_rects[i])) {
            ctx_open_at(mx,my,3,i); return;
        }
    }
    for (int i = 0; i < APP_COUNT; i++) {
        if (in_rect(mx, my, desk_rects[i])) { desk_sel = i; ctx_open_at(mx,my,1,i); return; }
    }
    win_t *w = win_at(mx, my);
    if (w) {
        win_focus(w);
        if (w->app == APP_FILES) {
            files_t *fs = w->st;
            int ly = my - w->y - TITLE_H + w->content_scroll;
            int idx = -1;
            if (fs->view == 1) {
                int cellW=104, cellH=96, colsCount=(w->w-20)/cellW; if(colsCount<1) colsCount=1;
                int rowsCount=(w->h-TITLE_H-116)/cellH; if(rowsCount<1) rowsCount=1;
                int start=(fs->scroll/colsCount)*colsCount;
                int relY = ly - 82;
                int relX = (mx - w->x) - 10;
                if (relY >= 0 && relX >= 0) {
                    int r = relY / cellH, c = relX / cellW;
                    if (c >= 0 && c < colsCount && r >= 0 && r < rowsCount) idx = start + r*colsCount + c;
                }
            } else {
                idx = fs->scroll + (ly - 100) / 28;
                if (!(ly >= 100 && ly < w->h-TITLE_H-30)) idx = -1;
            }
            if (idx >= 0 && idx < fs->n) fs->sel = idx;
            ctx_open_at(mx,my,2,(int)(w-wins)); return;
        }
        ctx_open_at(mx,my,3,(int)(w-wins));
        return;
    }
    ctx_open_at(mx,my,1,-1);
}
/* drag_update moved to shell/wm.h */
/* ---------------- Boucle principale ---------------- */
static void open_inputs(void) {
    mice_fd = open("/dev/input/mice", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    for (int i = 0; i < 32; i++) {
        char p[64]; snprintf(p, sizeof(p), "/dev/input/event%d", i);
        int fd = open(p, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) continue;
        unsigned char keys[(KEY_MAX + 8) / 8] = {0};
        if (kbd_fd < 0 && ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keys)), keys) >= 0 &&
            (keys[KEY_A / 8] & (1 << (KEY_A % 8))) &&
            (keys[KEY_ENTER / 8] & (1 << (KEY_ENTER % 8)))) {
            kbd_fd = fd;
            ioctl(fd, EVIOCGRAB, 1);
        } else {
            unsigned char rel[(REL_MAX + 8) / 8] = {0};
            if (pointer_fd < 0 && ioctl(fd, EVIOCGBIT(EV_REL, sizeof(rel)), rel) >= 0 &&
                (rel[REL_X / 8] & (1 << (REL_X % 8))) &&
                (rel[REL_Y / 8] & (1 << (REL_Y % 8)))) pointer_fd = fd;
            else close(fd);
        }
    }
    mx = FB.w / 2; my = FB.h / 2;
}

#endif
