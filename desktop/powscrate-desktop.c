/* ============================================================
   Powscrate OS — "Powscrate Desktop"
   Bureau graphique ultra-léger pour framebuffer Linux.
   Identité Flux : monogramme ouvert et accent glacier.
   Rendu logiciel sans bibliothèque graphique externe.
   Performances système à mesurer sur cible.

   Compilation : gcc -O2 -o powscrate-desktop powscrate-desktop.c -lm
   Usage : ./powscrate-desktop            (utilise /dev/fb0)
           POWSCRATE_DEMO=1 ./powscrate-desktop   (mode démo/capture)
   ============================================================ */
#include "fb.h"
#include <time.h>
#include <dirent.h>
#include <signal.h>
#include <poll.h>
#include <termios.h>
#include <pty.h>
#include <sys/wait.h>
#include <sys/utsname.h>
#include <linux/input.h>
#include <sys/reboot.h>
#include <linux/kd.h>
#include <sys/stat.h>
#include "editor.h"
#include "cursor.h"
#include "monitor.h"

#define POWSCRATE_VERSION "1.0.0"
#define TASKBAR_H 52
#define TITLE_H 36
#define WIN_R 12

/* ---------------- Thème & réglages ---------------- */
typedef struct {
    uint32_t panel, panel_hi, win_bg, win_border, titlebar, text, text_dim, hover;
    uint32_t accent, accent2;
} theme_t;

static const uint32_t ACCENTS[4] = {
    RGB(103, 213, 232),  /* glacier Flux */
    RGB(139, 92, 246),   /* violet */
    RGB(20, 184, 166),   /* turquoise */
    RGB(249, 115, 22),   /* orange */
};
static const char *ACCENT_NAMES[4] = { "Bleu", "Violet", "Turquoise", "Orange" };

typedef struct {
    int dark;       /* 1 = sombre, 0 = clair */
    int accent;     /* index dans ACCENTS */
    int wall;       /* variante de fond d'écran */
    int anim;       /* animations activées */
    int pointer_speed; /* pourcentage : 50..200 */
    int keyboard_fr; /* AZERTY français de base, sans touches mortes / AltGr */
} settings_t;

static settings_t S = { 1, 0, 0, 1, 100, 0 };
static int settings_saved;
static char settings_path[1024];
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
    } else {
        T.panel = RGB(240, 240, 246);
        T.panel_hi = RGB(255, 255, 255);
        T.win_bg = RGB(250, 250, 253);
        T.win_border = RGB(190, 190, 205);
        T.titlebar = RGB(238, 238, 245);
        T.text = RGB(28, 28, 40);
        T.text_dim = RGB(105, 105, 122);
        T.hover = RGB(20, 20, 30);
    }
}

/* ---------------- État global ---------------- */
static int needs_redraw = 1;
static fb_t FB;
static fb_t VIDEO;
static uint8_t *last_frame;
static int frame_valid;

/* Toutes les primitives dessinent en RAM, jamais dans l'image visible. */
static void present_frame(void) {
    if (!VIDEO.base) return;
    for (int y = 0; y < FB.h; y++) {
        uint8_t *src = FB.base + (size_t)y * FB.stride;
        uint8_t *old = last_frame + (size_t)y * FB.stride;
        if (frame_valid && !memcmp(src, old, (size_t)FB.stride)) continue;
        if (VIDEO.bpp == 32) {
            memcpy(VIDEO.base + (size_t)y * VIDEO.stride, src, (size_t)FB.stride);
        } else {
            for (int x = 0; x < FB.w; x++) fb_put(&VIDEO, x, y, fb_get(&FB, x, y));
        }
        memcpy(old, src, (size_t)FB.stride);
    }
    frame_valid = 1;
}

static void display_cleanup(void) {
    if (!VIDEO.base) return;
    int tty = open("/dev/tty0", O_RDWR);
    if (tty >= 0) { ioctl(tty, KDSETMODE, KD_TEXT); close(tty); }
    fb_close(&VIDEO);
    free(last_frame);
}
static uint32_t *wall = NULL;      /* fond d'écran pré-rendu */
static int demo_mode = 0;

static int mx = 0, my = 0;         /* position souris */
static int mouse_down = 0, mouse_click = 0;
static int wheel_delta = 0;
static int shift_down = 0, ctrl_down = 0, alt_down = 0;

static int start_open = 0, start_anim = 0;
static char search_buf[128] = "";
static int widgets_open = 0;

static int power_action = 0;       /* 1 = éteindre, 2 = redémarrer */

/* ---------------- Fond d'écran "bloom" ---------------- */
static void wallpaper_render(void) {
    if (!wall) wall = malloc((size_t)FB.w * FB.h * sizeof(uint32_t));
    fb_t w;
    memset(&w, 0, sizeof(w));
    w.base = (uint8_t *)wall; w.w = FB.w; w.h = FB.h;
    w.bpp = 32; w.stride = FB.w * 4; w.capture = 1;
    uint32_t top, bot, b1, b2, b3;
    if (S.wall == 1) {          /* Coucher de soleil */
        top = RGB(38, 8, 34); bot = RGB(88, 22, 58);
        b1 = RGB(249, 115, 22); b2 = RGB(219, 39, 119); b3 = RGB(139, 92, 246);
    } else if (S.wall == 2) {   /* Forêt */
        top = RGB(3, 24, 20); bot = RGB(7, 44, 34);
        b1 = RGB(20, 184, 166); b2 = RGB(52, 211, 153); b3 = RGB(34, 211, 238);
    } else {                    /* Bleu Powscrate (défaut) */
        top = RGB(8, 14, 48); bot = RGB(26, 10, 58);
        b1 = RGB(59, 130, 246); b2 = RGB(139, 92, 246); b3 = RGB(34, 211, 238);
    }
    fb_grad_v(&w, 0, 0, FB.w, FB.h, top, bot);
    fb_blob(&w, FB.w * 22 / 100, FB.h * 30 / 100, FB.w * 30 / 100, b1, 150);
    fb_blob(&w, FB.w * 78 / 100, FB.h * 22 / 100, FB.w * 26 / 100, b2, 140);
    fb_blob(&w, FB.w * 62 / 100, FB.h * 72 / 100, FB.w * 34 / 100, b3, 110);
    fb_blob(&w, FB.w * 30 / 100, FB.h * 82 / 100, FB.w * 22 / 100, b1, 80);
    /* Voile sombre bas pour lisibilité de la barre */
    for (int y = FB.h * 3 / 4; y < FB.h; y++) {
        int a = (y - FB.h * 3 / 4) * 60 / (FB.h / 4 + 1);
        for (int x = 0; x < FB.w; x++)
            w.base[(size_t)y * w.stride + x * 4 + 0] =
                (uint8_t)blend(RGB(0, 0, 0), fb_get(&w, x, y), a);
    }
}
static void blit_wall(void) {
    for (int y = 0; y < FB.h; y++)
        memcpy(FB.base + (size_t)y * FB.stride,
               (uint8_t *)(wall + (size_t)y * FB.w), (size_t)FB.w * 4);
}

/* ---------------- Applications ---------------- */
enum { APP_TERM = 0, APP_FILES = 1, APP_SETTINGS = 2, APP_ABOUT = 3, APP_EDITOR = 4, APP_MONITOR = 5, APP_COUNT = 6 };
static const char *APP_NAMES[APP_COUNT] = { "Terminal", "Fichiers", "Paramètres", "À propos", "Notes", "Système" };

/* ---------------- Icônes dessinées en code ---------------- */
static void icon_logo(fb_t *f, int x, int y, int s, uint32_t c) {
    /* Monogramme P ouvert et point satellite, signature Flux. */
    int t = s / 7 + 1;
    fb_rrect(f, x + s/8, y + s/8, t, s*3/4, t/2, c, 255);
    fb_rrect(f, x + s/8, y + s/8, s*3/4, t, t/2, c, 255);
    fb_rrect(f, x + s*3/4, y + s/8, t, s/2, t/2, c, 255);
    fb_rrect(f, x + s/3, y + s/2, s/2, t, t/2, c, 255);
    fb_circle(f, x + s*3/4, y + s*7/8, t/2, RGB(167,243,208), 255);
}
static void icon_term(fb_t *f, int x, int y, int s, uint32_t bg, uint32_t fg) {
    fb_rrect(f, x, y, s, s, s / 5, bg, 255);
    fb_text(f, x + s / 5, y + s / 4, ">_", s >= 40 ? 2 : 1, fg);
}
static void icon_files(fb_t *f, int x, int y, int s) {
    uint32_t c = RGB(245, 178, 60);
    fb_rrect(f, x, y + s / 5, s, s * 3 / 4, 4, c, 255);
    fb_rect(f, x + 2, y, s / 2, s / 4, c);
    fb_rect(f, x + 2, y + s / 5 - 2, s / 2, 4, c);
}
static void icon_settings(fb_t *f, int x, int y, int s, uint32_t c) {
    int cx = x + s / 2, cy = y + s / 2, r = s / 3;
    fb_circle(f, cx, cy, r, c, 255);
    fb_circle(f, cx, cy, r - s / 8, RGB(30, 30, 42), 255);
    fb_rect(f, cx - 2, cy - r - 3, 4, 7, c);
    fb_rect(f, cx - 2, cy + r - 4, 4, 7, c);
    fb_rect(f, cx - r - 3, cy - 2, 7, 4, c);
    fb_rect(f, cx + r - 4, cy - 2, 7, 4, c);
    fb_circle(f, cx, cy, 3, c, 255);
}
static void icon_about(fb_t *f, int x, int y, int s, uint32_t c) {
    int cx = x + s / 2, cy = y + s / 2, r = s / 2 - 2;
    fb_circle(f, cx, cy, r, c, 255);
    fb_circle(f, cx, cy, r - 3, RGB(30, 30, 42), 255);
    fb_circle(f, cx, cy - r / 2, 2, c, 255);
    fb_rect(f, cx - 2, cy - r / 4, 4, r / 2, c);
}
static void icon_search(fb_t *f, int x, int y, int s, uint32_t c) {
    int cx = x + s / 3, cy = y + s / 3, r = s / 4;
    fb_circle(f, cx, cy, r, c, 255);
    fb_circle(f, cx, cy, r - 2, RGB(30, 30, 42), 255);
    for (int i = 0; i < s / 3; i++) fb_rect(f, cx + r + i, cy + r + i, 3, 3, c);
}
static void icon_power(fb_t *f, int x, int y, int s, uint32_t c) {
    int cx = x + s / 2, cy = y + s / 2 + 2, r = s / 3;
    fb_circle(f, cx, cy, r, c, 255);
    fb_circle(f, cx, cy, r - 3, RGB(30, 30, 42), 255);
    fb_rect(f, cx - 2, cy - r - 4, 4, r + 2, c);
}
static void icon_user(fb_t *f, int x, int y, int s, uint32_t c) {
    int cx = x + s / 2;
    fb_circle(f, cx, y + s / 4, s / 6, c, 255);
    fb_circle(f, cx, y + s + s / 6, s / 3, c, 255);
}
static void draw_icon(fb_t *f, int app, int x, int y, int s) {
    switch (app) {
    case APP_TERM: icon_term(f, x, y, s, RGB(20, 20, 30), RGB(120, 255, 160)); break;
    case APP_FILES: icon_files(f, x, y, s); break;
    case APP_SETTINGS: icon_settings(f, x, y, s, RGB(200, 200, 215)); break;
    case APP_MONITOR:
        fb_rrect(f,x,y,s,s,s/5,RGB(17,46,54),255);
        for (int i=0;i<3;i++) fb_rrect(f,x+s/5+i*s/5,y+s*(4-i)/6,s/8,s*(i+1)/6,2,RGB(103,213,232),255);
        break;
    case APP_EDITOR:
        fb_rrect(f, x + s/6, y, s*2/3, s, s/8, RGB(167,243,208), 255);
        for (int i = 0; i < 3; i++) fb_rrect(f,x+s/3,y+s/3+i*s/6,s/3,2,1,RGB(14,65,68),255);
        break;
    case APP_ABOUT: icon_about(f, x, y, s, T.accent); break;
    }
}

/* ---------------- Applications ---------------- */

typedef struct {
    int master; pid_t pid;
    char raw[65536]; int rawlen;
    char lines[600][220]; int nlines;
    int scroll, cols, rows;
} term_t;

typedef struct {
    char path[512];
    char names[300][256]; int isdir[300]; int n, sel, scroll;
    char message[160];
    long long last_select_ms;
} files_t;

static void term_push_line(term_t *t, const char *line) {
    if (t->nlines == 600) {
        memmove(t->lines, t->lines + 1, 599 * sizeof(t->lines[0]));
        t->nlines = 599;
    }
    snprintf(t->lines[t->nlines++], sizeof(t->lines[0]), "%s", line);
}
/* Terminal texte borné : retour chariot, effacement de ligne, CSI de base.
 * Pas encore un émulateur VT complet pour vim/top ou les écrans alternatifs. */
static void term_parse(term_t *t) {
    t->nlines = 0;
    char cur[220] = {0}; int cursor = 0, length = 0;
    int width = clampi(t->cols, 1, 219);
    for (int i = 0; i < t->rawlen; i++) {
        unsigned char c = t->raw[i];
        if (c == 27) {
            if (i + 1 >= t->rawlen) break;
            if (t->raw[i+1] == '[') {
                int j = i + 2;
                while (j < t->rawlen && !((unsigned char)t->raw[j] >= 0x40 && (unsigned char)t->raw[j] <= 0x7e)) j++;
                if (j == t->rawlen) break;
                if (t->raw[j] == 'K') { length = cursor; cur[length] = 0; }
                if (t->raw[j] == 'J' && i + 2 < j && t->raw[i+2] == '2') {
                    t->nlines = 0; cursor = length = 0; cur[0] = 0;
                }
                i = j;
            } else i++;
            continue;
        }
        if (c == '\n') {
            cur[length] = 0; term_push_line(t, cur);
            cursor = length = 0; cur[0] = 0;
        } else if (c == '\r') cursor = 0;
        else if (c == '\b' || c == 127) { if (cursor > 0) cursor--; }
        else if (c >= 32 || c == '\t') {
            int count = c == '\t' ? 4 - cursor % 4 : 1;
            while (count--) {
                if (cursor >= width) {
                    cur[length] = 0; term_push_line(t, cur);
                    cursor = length = 0; cur[0] = 0;
                }
                cur[cursor++] = c == '\t' ? ' ' : (char)c;
                if (cursor > length) length = cursor;
                cur[length] = 0;
            }
        }
    }
    cur[length] = 0;
    term_push_line(t, cur);
}
static void term_spawn(term_t *t, int cols, int rows) {
    memset(t, 0, sizeof(*t));
    t->cols = cols; t->rows = rows;
    t->master = -1;
    if (demo_mode) {
        const char *script =
            "Powscrate OS " POWSCRATE_VERSION " — shell\n"
            "Tapez 'help' pour voir les commandes.\n"
            "\n"
            "powscrate@os:~$ neofetch\n"
            "    ____     powscrate@os\n"
            "   / __ \\     -------------\n"
            "  / /_/ /    OS: Powscrate OS 1.0\n"
            "  \\  __/     Noyau: Linux framebuffer\n"
            "   / /       Shell: powscrate-sh\n"
            "  /_/        RAM: exemple de capture\n"
            "             Bureau: Powscrate Desktop\n"
            "\n"
            "powscrate@os:~$ ";
        strncpy(t->raw, script, sizeof(t->raw) - 1);
        t->rawlen = strlen(t->raw);
        term_parse(t);
        return;
    }
    int m = posix_openpt(O_RDWR | O_NOCTTY);
    if (m < 0) return;
    if (grantpt(m) != 0 || unlockpt(m) != 0) { close(m); return; }
    fcntl(m, F_SETFD, FD_CLOEXEC);
    char *slave = ptsname(m);
    if (!slave) { close(m); return; }
    pid_t pid = fork();
    if (pid < 0) { close(m); return; }
    if (pid == 0) {
        signal(SIGCHLD, SIG_DFL);
        setsid();
        int s = open(slave, O_RDWR);
        if (s >= 0) {
            ioctl(s, TIOCSCTTY, 1);
            dup2(s, 0); dup2(s, 1); dup2(s, 2);
            if (s > 2) close(s);
        }
        close(m);
        execlp("sh", "sh", "-l", NULL);
        _exit(1);
    }
    t->master = m; t->pid = pid;
    struct winsize ws = { rows, cols, 0, 0 };
    ioctl(m, TIOCSWINSZ, &ws);
    fcntl(m, F_SETFL, O_NONBLOCK);
}
static void term_poll(term_t *t) {
    if (t->master < 0) return;
    char buf[4096];
    ssize_t r = read(t->master, buf, sizeof(buf));
    if (r > 0) {
        needs_redraw = 1;
        if (t->rawlen + r < (int)sizeof(t->raw) - 1) {
            memcpy(t->raw + t->rawlen, buf, r);
            t->rawlen += r;
        } else {
            size_t keep = sizeof(t->raw) - 1 - (size_t)r;
            if (keep > (size_t)t->rawlen) keep = t->rawlen;
            memmove(t->raw, t->raw + t->rawlen - keep, keep);
            memcpy(t->raw + keep, buf, r);
            t->rawlen = keep + r;
        }
        t->raw[t->rawlen] = 0;
        term_parse(t);
    }
}
static void term_write(term_t *t, const char *s) {
    if (t->master >= 0) { ssize_t r = write(t->master, s, strlen(s)); (void)r; }
}

static void files_refresh(files_t *fs) {
    fs->n = 0; fs->sel = -1; fs->scroll = 0;
    DIR *d = opendir(fs->path);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)) && fs->n < 300) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        snprintf(fs->names[fs->n], sizeof(fs->names[fs->n]), "%s", e->d_name);
        fs->isdir[fs->n] = (e->d_type == DT_DIR);
        fs->n++;
    }
    closedir(d);
    /* tri simple : dossiers d'abord, puis alpha */
    for (int i = 0; i < fs->n; i++)
        for (int j = i + 1; j < fs->n; j++) {
            int swap = 0;
            if (fs->isdir[j] && !fs->isdir[i]) swap = 1;
            else if (fs->isdir[j] == fs->isdir[i] && strcmp(fs->names[j], fs->names[i]) < 0) swap = 1;
            if (swap) {
                char tmp[256]; strcpy(tmp, fs->names[i]);
                strcpy(fs->names[i], fs->names[j]); strcpy(fs->names[j], tmp);
                int td = fs->isdir[i]; fs->isdir[i] = fs->isdir[j]; fs->isdir[j] = td;
            }
        }
}
static void files_init(files_t *fs) {
    memset(fs, 0, sizeof(*fs));
    snprintf(fs->path, sizeof(fs->path), "%s", getenv("HOME") ? getenv("HOME") : "/");
    files_refresh(fs);
}

/* ---------------- Fenêtres ---------------- */
#define MAX_WIN 16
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

/* Ouvre un vrai document sans remplacer silencieusement un document déjà ouvert. */
static void open_document(const char *path) {
    win_t *w = win_open(APP_EDITOR);
    if (w) {
        editor_t *e = w->st;
        memset(e,0,sizeof(*e));
        editor_load(e,path);
    }
}
static void files_open_selected(files_t *fs) {
    if (fs->sel < 0 || fs->sel >= fs->n) return;
    char path[1024];
    snprintf(path,sizeof(path),"%s%s%s",fs->path,!strcmp(fs->path,"/") ? "" : "/",fs->names[fs->sel]);
    if (fs->isdir[fs->sel]) {
        if (strlen(path) >= sizeof(fs->path)) { snprintf(fs->message,sizeof(fs->message),"Chemin trop long."); return; }
        strcpy(fs->path,path); files_refresh(fs);
    } else open_document(path);
}
static void files_new(files_t *fs, int directory) {
    for (int i = 1; i < 10000; i++) {
        char path[1024];
        snprintf(path,sizeof(path),"%s/%s-%d%s",fs->path,directory ? "Dossier" : "Note",i,directory ? "" : ".txt");
        int ok;
        if (directory) ok = mkdir(path,0700) == 0;
        else {
            int fd = open(path,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);
            ok = fd >= 0;
            if (fd >= 0) close(fd);
        }
        if (ok) { files_refresh(fs); snprintf(fs->message,sizeof(fs->message),"%s créé.",directory ? "Dossier" : "Document"); if (!directory) open_document(path); return; }
        if (errno != EEXIST) { snprintf(fs->message,sizeof(fs->message),"Création : %s",strerror(errno)); return; }
    }
    snprintf(fs->message,sizeof(fs->message),"Trop de noms existants.");
}
static void draw_editor(win_t *w, int cx, int cy, int cw, int ch) {
    editor_t *e = w->st;
    fb_rect(&FB,cx,cy,cw,ch,T.win_bg);
    fb_rect(&FB,cx,cy,cw,34,T.titlebar);
    fb_rrect(&FB,cx+8,cy+5,92,24,6,T.accent,255);
    fb_text_c(&FB,cx+54,cy+9,"Enregistrer",1,T.text);
    fb_clip_t clip = fb_clip_save(&FB);
    fb_clip_intersect(&FB,cx+110,cy,cw-120,34);
    fb_text(&FB,cx+110,cy+9,e->path,1,T.text_dim);
    fb_clip_restore(&FB,clip);
    int rows = (ch-72)/18, cols = (cw-32)/8;
    if (rows < 1) rows = 1;
    if (cols < 1) cols = 1;
    int row = editor_line(e), col = editor_column(e);
    if (e->follow) {
        if (row < e->top) e->top = row;
        if (row >= e->top+rows) e->top = row-rows+1;
        if (col < e->left) e->left = col;
        if (col >= e->left+cols) e->left = col-cols+1;
        e->follow = 0;
    }
    fb_clip_intersect(&FB,cx+12,cy+38,cw-24,rows*18);
    size_t p = editor_at(e,e->top,0);
    for (int i = 0; i < rows && p <= e->len; i++) {
        size_t end = editor_line_end(e,p), start = p;
        for (int j = 0; j < e->left && start < end; j++) start = editor_next(e,start);
        size_t finish = start;
        for (int j = 0; j < cols && finish < end; j++) finish = editor_next(e,finish);
        char line[4096]; size_t n = finish-start;
        if (n >= sizeof(line)) n = sizeof(line)-1;
        memcpy(line,e->text+start,n); line[n] = 0;
        fb_text_mono(&FB,cx+14,cy+40+i*18,line,T.text);
        if (end == e->len) break;
        p = end+1;
    }
    if (w->focused && row >= e->top && row < e->top+rows && col >= e->left)
        fb_rect(&FB,cx+14+(col-e->left)*8,cy+40+(row-e->top)*18,2,16,T.accent);
    fb_clip_restore(&FB,clip);
    fb_rect(&FB,cx,cy+ch-28,cw,28,T.titlebar);
    char status[256];
    snprintf(status,sizeof(status),"%s L%d C%d | %s",e->dirty ? "*" : "",row+1,col+1,e->message);
    fb_text(&FB,cx+10,cy+ch-21,status,1,T.text_dim);
}

/* ---------------- Dessin des applications ---------------- */
static void draw_term(win_t *w, int cx, int cy, int cw, int ch) {
    term_t *t = w->st;
    fb_rect(&FB, cx, cy, cw, ch, RGB(16, 16, 24));
    int lh = 18, rows = (ch - 12) / lh;
    int cols = (cw - 20) / 8;
    if (cols < 1) cols = 1;
    if (rows < 1) rows = 1;
    if (cols != t->cols || rows != t->rows) {
        t->cols = cols; t->rows = rows;
        if (t->master >= 0) {
            struct winsize ws = {.ws_row = rows, .ws_col = cols};
            ioctl(t->master, TIOCSWINSZ, &ws);
        }
        term_parse(t);
    }
    int start = t->nlines - rows - t->scroll;
    if (start < 0) start = 0;
    for (int i = 0; i < rows; i++) {
        int li = start + i;
        if (li >= t->nlines) break;
        uint32_t col = RGB(220, 225, 235);
        const char *s = t->lines[li];
        if (strstr(s, "powscrate@os")) col = RGB(120, 200, 255);
        fb_text_mono(&FB, cx + 10, cy + 6 + i * lh, s, col);
    }
    /* curseur bloc */
    if (t->nlines > 0 && t->scroll == 0) {
        int li = t->nlines - 1;
        int row = li - start;
        if (row >= 0 && row < rows) {
            int col = (int)strlen(t->lines[li]);
            fb_rect(&FB, cx + 10 + col * 8, cy + 6 + row * lh, 8, 9, T.accent2);
        }
    }
}
static void draw_files(win_t *w, int cx, int cy, int cw, int ch) {
    files_t *fs = w->st;
    fb_rect(&FB, cx, cy, cw, ch, T.win_bg);
    /* barre d'outils */
    fb_rect(&FB, cx, cy, cw, 68, T.titlebar);
    fb_rrect(&FB, cx + 8, cy + 5, 90, 24, 6, T.panel_hi, 255);
    fb_text(&FB, cx + 20, cy + 13, "< Haut", 1, T.text);
    fb_rrect(&FB,cx+104,cy+5,88,24,6,T.panel_hi,255);
    fb_text_c(&FB,cx+148,cy+9,"+ Note",1,T.text);
    fb_rrect(&FB,cx+198,cy+5,88,24,6,T.panel_hi,255);
    fb_text_c(&FB,cx+242,cy+9,"+ Dossier",1,T.text);
    fb_text(&FB,cx+12,cy+42,fs->path,1,T.text_dim);
    int rh = 26, rows = (ch - 108) / rh;
    for (int i = 0; i < rows; i++) {
        int idx = fs->scroll + i;
        if (idx >= fs->n) break;
        int ry = cy + 74 + i * rh;
        if (idx == fs->sel) fb_rrect(&FB, cx + 6, ry, cw - 12, rh - 2, 6, T.accent, 90);
        if (fs->isdir[idx]) icon_files(&FB, cx + 14, ry + 4, 18);
        else fb_rrect(&FB, cx + 16, ry + 5, 14, 16, 3, T.text_dim, 255);
        fb_text(&FB, cx + 44, ry + 8, fs->names[idx], 1, idx == fs->sel ? T.text : T.text);
    }
    if (fs->n == 0) fb_text(&FB, cx + 20, cy + 82, "(dossier vide)", 1, T.text_dim);
    fb_rect(&FB,cx,cy+ch-28,cw,28,T.titlebar);
    char status[256]; snprintf(status,sizeof(status),"%d éléments | %s",fs->n,fs->message[0] ? fs->message : "Entrée : ouvrir | F5 : actualiser | Ctrl+N : note");
    fb_text(&FB,cx+10,cy+ch-21,status,1,T.text_dim);
}
static void draw_settings(win_t *w, int cx, int cy, int cw, int ch) {
    (void)w;
    fb_rect(&FB, cx, cy, cw, ch, T.win_bg);
    fb_text(&FB, cx + 24, cy + 20, "Paramètres", 2, T.text);
    int y = cy + 64;
    fb_text(&FB, cx + 24, y, "Thème", 1, T.text_dim);
    y += 22;
    fb_rrect(&FB, cx + 24, y, 110, 30, 8, S.dark ? T.accent : T.panel_hi, 255);
    fb_text_c(&FB, cx + 24 + 55, y + 10, "Sombre", 1, S.dark ? RGB(255, 255, 255) : T.text);
    fb_rrect(&FB, cx + 146, y, 110, 30, 8, !S.dark ? T.accent : T.panel_hi, 255);
    fb_text_c(&FB, cx + 146 + 55, y + 10, "Clair", 1, !S.dark ? RGB(255, 255, 255) : T.text);
    y += 52;
    fb_text(&FB, cx + 24, y, "Couleur d'accentuation", 1, T.text_dim);
    y += 22;
    for (int i = 0; i < 4; i++) {
        int bx = cx + 24 + i * 52;
        fb_circle(&FB, bx + 16, y + 16, 16, ACCENTS[i], 255);
        if (S.accent == i) fb_circle(&FB, bx + 16, y + 16, 20, T.text, 255), fb_circle(&FB, bx + 16, y + 16, 17, ACCENTS[i], 255);
        fb_text_c(&FB, bx + 16, y + 40, ACCENT_NAMES[i], 1, T.text_dim);
    }
    y += 84;
    fb_text(&FB, cx + 24, y, "Fond d'écran", 1, T.text_dim);
    y += 22;
    const char *wnames[3] = { "Bleu", "Soleil", "Forêt" };
    for (int i = 0; i < 3; i++) {
        int bx = cx + 24 + i * 120;
        if (S.wall == i) fb_rrect(&FB,bx-2,y-2,108,66,10,T.accent,255);
        fb_rrect(&FB, bx, y, 104, 62, 8, T.panel_hi, 255);
        int save = S.wall; S.wall = i;
        /* mini aperçu : dégradé + halo */
        uint32_t top = i == 1 ? RGB(38, 8, 34) : i == 2 ? RGB(3, 24, 20) : RGB(8, 14, 48);
        uint32_t bot = i == 1 ? RGB(88, 22, 58) : i == 2 ? RGB(7, 44, 34) : RGB(26, 10, 58);
        fb_grad_v(&FB, bx + 4, y + 4, 96, 40, top, bot);
        fb_circle(&FB, bx + 30, y + 22, 14, ACCENTS[i], 160);
        fb_circle(&FB, bx + 72, y + 18, 11, T.accent2, 140);
        S.wall = save;
        fb_text_c(&FB, bx + 52, y + 48, wnames[i], 1, T.text);

    }
    y += 92;
    fb_text(&FB, cx + 24, y, "Animations", 1, T.text_dim);
    fb_rrect(&FB, cx + 24, y + 22, 52, 26, 13, S.anim ? T.accent : T.panel_hi, 255);
    fb_circle(&FB, cx + 24 + (S.anim ? 39 : 13), y + 35, 10, RGB(255, 255, 255), 255);
    fb_text(&FB, cx + 90, y + 28, S.anim ? "Activées" : "Désactivées", 1, T.text);
    y += 70;
    fb_text(&FB, cx + 24, y, "Vitesse du pointeur", 1, T.text_dim);
    const char *speeds[] = {"Lente", "Normale", "Rapide"};
    for (int i = 0; i < 3; i++) {
        int bx = cx + 24 + i * 100;
        fb_rrect(&FB, bx, y + 24, 90, 30, 7,
                 S.pointer_speed == (i + 1) * 50 ? T.accent : T.panel_hi, 255);
        fb_text_c(&FB, bx + 45, y + 30, speeds[i], 1, T.text);
    }
    fb_text(&FB, cx + 24, y + 76, "VirtualBox : Ctrl droite libère la souris.", 1, T.text_dim);
    fb_text(&FB, cx + 24, y + 102,
            settings_saved < 0 ? "Erreur : réglages non enregistrés." : "Réglages enregistrés automatiquement dans HOME.", 1, T.text_dim);
    fb_text(&FB, cx + 24, y + 126,
            getenv("POWSCRATE_PERSISTENT") ? "Disque de données persistant monté." : "Session live : perdus à l'arrêt sans disque de données.", 1, T.text_dim);
    fb_text(&FB,cx+24,y+150,"Clavier — F6 pour basculer",1,T.text_dim);
    fb_rrect(&FB,cx+24,y+174,110,30,7,!S.keyboard_fr ? T.accent : T.panel_hi,255);
    fb_text_c(&FB,cx+79,y+181,"QWERTY US",1,T.text);
    fb_rrect(&FB,cx+146,y+174,110,30,7,S.keyboard_fr ? T.accent : T.panel_hi,255);
    fb_text_c(&FB,cx+201,y+181,"AZERTY FR",1,T.text);
}
static void draw_about(win_t *w, int cx, int cy, int cw, int ch) {
    (void)w;
    fb_rect(&FB, cx, cy, cw, ch, T.win_bg);
    icon_logo(&FB, cx + cw / 2 - 40, cy + 50, 80, T.accent);
    fb_text_c(&FB, cx + cw / 2, cy + 150, "Powscrate OS", 3, T.text);
    fb_text_c(&FB, cx + cw / 2, cy + 190, "Version " POWSCRATE_VERSION, 1, T.text_dim);
    struct utsname un; uname(&un);
    char buf[256];
    snprintf(buf, sizeof(buf), "Noyau : %s %s (%s)", un.sysname, un.release, un.machine);
    fb_text_c(&FB, cx + cw / 2, cy + 224, buf, 1, T.text_dim);
    /* CPU / RAM */
    FILE *f = fopen("/proc/cpuinfo", "r");
    char cpu[128] = "CPU inconnu";
    if (f) {
        char line[256];
        while (fgets(line, sizeof(line), f)) {
            if (!strncmp(line, "model name", 10)) {
                char *p = strchr(line, ':');
                if (p) { strncpy(cpu, p + 2, sizeof(cpu) - 1); cpu[strcspn(cpu, "\n")] = 0; }
                break;
            }
        }
        fclose(f);
    }
    fb_text_c(&FB, cx + cw / 2, cy + 252, cpu, 1, T.text_dim);
    long ram = 0;
    f = fopen("/proc/meminfo", "r");
    if (f) { if (fscanf(f, "MemTotal: %ld kB", &ram) != 1) ram = 0; fclose(f); }
    snprintf(buf, sizeof(buf), "RAM : %ld Mo", ram / 1024);
    fb_text_c(&FB, cx + cw / 2, cy + 276, buf, 1, T.text_dim);
    fb_text_c(&FB, cx + cw / 2, cy + 320, "Léger. Rapide. Beau.", 1, T.accent2);
    fb_text_c(&FB, cx + cw / 2, cy + 344, "VirtualBox : Ctrl droite libère souris et clavier.", 1, T.text_dim);
    fb_text_c(&FB, cx + cw / 2, cy + 370, "Ctrl+N : Notes | Ctrl+T : terminal | Alt+Tab : changer", 1, T.text_dim);
}
static void draw_monitor(win_t *w,int cx,int cy,int cw,int ch) {
    monitor_t *m = w->st; monitor_sample(m);
    fb_rect(&FB,cx,cy,cw,ch,T.win_bg);
    fb_text(&FB,cx+20,cy+16,"Système — mesures Linux",2,T.text);
    char line[256];
    if (m->available) snprintf(line,sizeof(line),"CPU : %d%% | RAM : %ld / %ld Mio",m->cpu_percent,
        (m->mem_total-m->mem_available)/1024,m->mem_total/1024);
    else snprintf(line,sizeof(line),"CPU : mesure en cours | RAM : %ld Mio",m->mem_total/1024);
    fb_text(&FB,cx+20,cy+54,line,1,T.text_dim);
    snprintf(line,sizeof(line),"Uptime : %.0f s | %d processus affichables (limite 256)",m->uptime,m->count);
    fb_text(&FB,cx+20,cy+78,line,1,T.text_dim);
    fb_rect(&FB,cx+12,cy+106,cw-24,26,T.titlebar);
    fb_text(&FB,cx+20,cy+111,"PID",1,T.text_dim);
    fb_text(&FB,cx+88,cy+111,"Processus",1,T.text_dim);
    fb_text(&FB,cx+cw-110,cy+111,"RSS (Kio)",1,T.text_dim);
    int rows = (ch-166)/24;
    for (int i=0;i<rows && i+w->content_scroll<m->count;i++) {
        process_row_t *p = &m->processes[i+w->content_scroll]; int y=cy+140+i*24;
        snprintf(line,sizeof(line),"%d",p->pid); fb_text(&FB,cx+20,y,line,1,T.text_dim);
        fb_clip_t clip=fb_clip_save(&FB); fb_clip_intersect(&FB,cx+88,y,cw-210,22);
        fb_text(&FB,cx+88,y,p->name,1,T.text); fb_clip_restore(&FB,clip);
        snprintf(line,sizeof(line),"%ld",p->rss_kib); fb_text(&FB,cx+cw-110,y,line,1,T.text);
    }
    fb_text(&FB,cx+20,cy+ch-24,"Lecture seule | tri RSS | molette pour défiler",1,T.text_dim);
}
static void draw_app(win_t *w, int cx, int cy, int cw, int ch) {
    switch (w->app) {
    case APP_MONITOR: draw_monitor(w,cx,cy,cw,ch); break;
    case APP_EDITOR: draw_editor(w,cx,cy,cw,ch); break;
    case APP_TERM: draw_term(w, cx, cy, cw, ch); break;
    case APP_FILES: draw_files(w, cx, cy, cw, ch); break;
    case APP_SETTINGS: draw_settings(w, cx, cy, cw, ch); break;
    case APP_ABOUT: draw_about(w, cx, cy, cw, ch); break;
    }
}

/* ---------------- Dessin d'une fenêtre ---------------- */
static void draw_window(win_t *w) {
    int x = w->x, y = w->y, ww = w->w, hh = w->h;
    /* Pas de mise à l'échelle tant que le contenu n'a pas de clipping dédié. */
    /* ombre */
    fb_rrect(&FB, x + 5, y + 12, ww, hh, WIN_R, RGB(0, 0, 0), 70);
    fb_rrect(&FB, x + 2, y + 6, ww, hh, WIN_R, RGB(0, 0, 0), 50);
    /* cadre + fond */
    fb_rrect(&FB, x, y, ww, hh, WIN_R, w->focused ? T.accent : T.win_border, 255);
    fb_rrect(&FB, x + 1, y + 1, ww - 2, hh - 2, WIN_R - 1, T.win_bg, 255);
    fb_clip_t outer_clip = fb_clip_save(&FB);
    fb_clip_intersect(&FB, x + 1, y + 1, ww - 2, hh - 2);
    if (w->app == APP_EDITOR) snprintf(w->title,sizeof(w->title),"Notes%s",((editor_t*)w->st)->dirty ? " — modifié" : "");
    /* barre de titre */
    fb_rect(&FB, x + 1, y + 1, ww - 2, TITLE_H, w->focused ? T.titlebar : T.win_bg);
    draw_icon(&FB, w->app, x + 12, y + 8, 20);
    fb_clip_t title_clip = fb_clip_save(&FB);
    fb_clip_intersect(&FB, x + 40, y, ww - 184, TITLE_H);
    fb_text(&FB, x + 42, y + 10, w->title, 1, T.text);
    fb_clip_restore(&FB, title_clip);
    /* boutons fenêtre (style Windows : — ▢ ✕) */
    int bw = 46;
    int bx = x + ww - 1 - bw * 3;
    /* réduire */
    fb_rect(&FB, bx + 18, y + TITLE_H / 2 - 1, 12, 2, T.text_dim);
    /* agrandir */
    fb_rrect(&FB, bx + bw + 17, y + 11, 12, 12, 2, T.text_dim, 255);
    fb_rrect(&FB, bx + bw + 19, y + 13, 8, 8, 1, w->focused ? T.titlebar : T.win_bg, 255);
    /* fermer */
    int cxb = bx + bw * 2;
    if (mx >= cxb && mx < cxb + bw && my >= y && my < y + TITLE_H)
        fb_rect(&FB, cxb, y + 1, bw, TITLE_H - 1, RGB(232, 17, 35));
    for (int i = 0; i < 8; i++) {
        fb_put(&FB, cxb + 17 + i, y + 13 + i, T.text);
        fb_put(&FB, cxb + 24 - i, y + 13 + i, T.text);
        fb_put(&FB, cxb + 17 + i, y + 13 + i, T.text);
    }
    /* contenu */
    if (w->app == APP_SETTINGS || w->app == APP_ABOUT) {
        int limit = (w->app == APP_SETTINGS ? 660 : 420) - (hh - TITLE_H - 2);
        w->content_scroll = clampi(w->content_scroll, 0, limit > 0 ? limit : 0);
    }
    fb_clip_intersect(&FB, x + 1, y + TITLE_H + 1, ww - 2, hh - TITLE_H - 2);
    int pixel_scroll = (w->app == APP_SETTINGS || w->app == APP_ABOUT) ? w->content_scroll : 0;
    draw_app(w, x + 1, y + TITLE_H + 1 - pixel_scroll,
             ww - 2, hh - TITLE_H - 2 + pixel_scroll);
    if (w->app == APP_SETTINGS || w->app == APP_ABOUT) {
        int total = w->app == APP_SETTINGS ? 660 : 420;
        int view = hh - TITLE_H - 2;
        if (total > view) {
            int thumb = view * view / total;
            int top = w->content_scroll * (view - thumb) / (total - view);
            fb_rrect(&FB, x + ww - 7, y + TITLE_H + 1 + top, 4, thumb, 2, T.text_dim, 180);
        }
    }
    if (w->state == 0) {
        for (int line = 0; line < 3; line++) for (int dot = 0; dot <= line; dot++)
            fb_circle(&FB, x + ww - 5 - line * 4 + dot * 4,
                      y + hh - 5 - dot * 4, 1, T.text_dim, 180);
    }
    fb_clip_restore(&FB, outer_clip);

}

/* ---------------- Barre des tâches ---------------- */
static int taskbar_start_rect[4];
static int taskbar_icon_rects[MAX_WIN][4];
static int taskbar_widgets_rect[4];
static void draw_taskbar(void) {
    int y = FB.h - TASKBAR_H;
    fb_rect_alpha(&FB, 0, y, FB.w, TASKBAR_H, T.panel, 205);
    fb_rect(&FB, 0, y, FB.w, 1, T.panel_hi);
    /* météo à gauche */
    fb_text(&FB, 16, y + 12, "Flux", 2, T.text);
    fb_text(&FB, 16, y + 34, "Widgets", 1, T.text_dim);
    /* groupe centré : Démarrer + fenêtres */
    int n = 0;
    for (int i = 0; i < MAX_WIN; i++) if (wins[i].used) n++;
    int gw = 52 + n * 52;
    int gx = FB.w / 2 - gw / 2;
    /* bouton Démarrer */
    taskbar_start_rect[0] = gx; taskbar_start_rect[1] = y + 4;
    taskbar_start_rect[2] = 48; taskbar_start_rect[3] = TASKBAR_H - 8;
    if (mx >= gx && mx < gx + 48 && my >= y && my < y + TASKBAR_H)
        fb_rrect(&FB, gx, y + 4, 48, TASKBAR_H - 8, 10, T.hover, 40);
    icon_logo(&FB, gx + 10, y + 13, 28, T.accent);
    gx += 52;
    for (int i = 0; i < MAX_WIN; i++) {
        if (!wins[i].used) continue;
        win_t *w = &wins[i];
        taskbar_icon_rects[i][0] = gx; taskbar_icon_rects[i][1] = y + 4;
        taskbar_icon_rects[i][2] = 48; taskbar_icon_rects[i][3] = TASKBAR_H - 8;
        if (w->focused && w->state != 2)
            fb_rrect(&FB, gx, y + 4, 48, TASKBAR_H - 8, 10, T.hover, 55);
        else if (mx >= gx && mx < gx + 48 && my >= y && my < y + TASKBAR_H)
            fb_rrect(&FB, gx, y + 4, 48, TASKBAR_H - 8, 10, T.hover, 30);
        draw_icon(&FB, w->app, gx + 10, y + 12, 28);
        if (w->state != 2) fb_circle(&FB, gx + 24, y + TASKBAR_H - 4, 2, T.accent, 255);
        gx += 52;
    }
    /* zone de notification à droite */
    time_t now = time(NULL);
    struct tm tmv; localtime_r(&now, &tmv);
    char tb[32], db[32];
    strftime(tb, sizeof(tb), "%H:%M", &tmv);
    strftime(db, sizeof(db), "%d/%m/%Y", &tmv);
    int rx = FB.w - 16;
    fb_text(&FB, rx - fb_text_w(tb, 1), y + 10, tb, 1, T.text);
    fb_text(&FB, rx - fb_text_w(db, 1), y + 28, db, 1, T.text_dim);
    fb_text(&FB, rx - 175, y + 19, "F1 : aide", 1, T.text_dim);
    taskbar_widgets_rect[0] = rx - 140; taskbar_widgets_rect[1] = y;
    taskbar_widgets_rect[2] = 140; taskbar_widgets_rect[3] = TASKBAR_H;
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
    icon_user(&FB, x + 24, y + h - 50, 36, T.accent);
    fb_text(&FB, x + 70, y + h - 38, "Utilisateur", 1, T.text);
    start_power_rect[0][0] = x + w - 216; start_power_rect[0][1] = y + h - 52;
    start_power_rect[0][2] = 104; start_power_rect[0][3] = 40;
    start_power_rect[1][0] = x + w - 108; start_power_rect[1][1] = y + h - 52;
    start_power_rect[1][2] = 100; start_power_rect[1][3] = 40;
    fb_rrect(&FB, x + w - 216, y + h - 52, 104, 40, 10, T.panel_hi, 255);
    icon_power(&FB, x + w - 208, y + h - 44, 24, T.text);
    fb_text(&FB, x + w - 178, y + h - 38, "Éteindre", 1, T.text);
    fb_rrect(&FB, x + w - 108, y + h - 52, 100, 40, 10, T.panel_hi, 255);
    fb_text(&FB, x + w - 96, y + h - 38, "Redémarrer", 1, T.text);
}

/* ---------------- Widgets ---------------- */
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

/* ---------------- Icônes du bureau ---------------- */
static int desk_rects[APP_COUNT][4];
static int desk_sel = -1;
static void draw_desktop_icons(void) {
    for (int i = 0; i < APP_COUNT; i++) {
        int rows = (FB.h-TASKBAR_H-28)/100; if (rows < 1) rows=1;
        int x = 18+(i/rows)*100, y = 18 + (i%rows)*100;
        desk_rects[i][0] = x; desk_rects[i][1] = y;
        desk_rects[i][2] = 84; desk_rects[i][3] = 88;
        if (i == desk_sel) fb_rrect(&FB, x, y, 84, 88, 10, T.hover, 45);
        draw_icon(&FB, i, x + 18, y + 6, 48);
        fb_text_c(&FB, x + 42, y + 62, APP_NAMES[i], 1, T.text);
    }
}

/* ---------------- Curseur ---------------- */
static void draw_cursor(void) {
    cursor_paint(&FB,mx,my,T.accent);
}

/* ---------------- Rendu complet ---------------- */
static void render(void) {
    blit_wall();
    draw_desktop_icons();
    /* Trier les fenêtres actives, sans limite arbitraire de 64 changements de focus. */
    win_t *ordered[MAX_WIN]; int count = 0;
    for (int i = 0; i < MAX_WIN; i++) if (wins[i].used && wins[i].state != 2) {
        int j = count++;
        while (j > 0 && ordered[j-1]->z > wins[i].z) { ordered[j] = ordered[j-1]; j--; }
        ordered[j] = &wins[i];
    }
    for (int i = 0; i < count; i++) draw_window(ordered[i]);
    if (widgets_open) draw_widgets();
    if (start_open) draw_start();
    draw_taskbar();
    draw_cursor();
    present_frame();
}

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
        if (ctrl_down && code == KEY_C) { term_write(t, "\x03"); return; }
        if (ctrl_down && code == KEY_D) { term_write(t, "\x04"); return; }
        if (code == KEY_ENTER) { term_write(t, "\r"); return; }
        if (code == KEY_BACKSPACE) { term_write(t, "\x7f"); return; }
        if (code == KEY_TAB) { term_write(t, "\t"); return; }
        if (code == KEY_UP) { term_write(t, "\x1b[A"); return; }
        if (code == KEY_DOWN) { term_write(t, "\x1b[B"); return; }
        if (code == KEY_RIGHT) { term_write(t, "\x1b[C"); return; }
        if (code == KEY_LEFT) { term_write(t, "\x1b[D"); return; }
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
        if (code == KEY_BACKSPACE) {
            char *p = strrchr(fs->path, '/');
            if (p) { if (p == fs->path) p[1] = 0; else *p = 0; }
            files_refresh(fs);
        }
    }
}

/* ---------------- Clics souris ---------------- */
static int drag_mode = 0; /* 1 = déplacer, 2 = redimensionner */
static win_t *drag_win = NULL;
static int drag_dx = 0, drag_dy = 0;
static long long last_click_t;
static int last_click_target = -1;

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
        if (ly >= 5 && ly < 29) {
            if (lx >= 104 && lx < 192) { files_new(fs,0); return; }
            if (lx >= 198 && lx < 286) { files_new(fs,1); return; }
        }
        if (lx >= 8 && lx < 98 && ly >= 5 && ly < 29) {
            char *p = strrchr(fs->path, '/');
            if (p) { if (p == fs->path) p[1] = 0; else *p = 0; }
            files_refresh(fs);
            return;
        }
        int idx = fs->scroll + (ly - 74) / 26;
        if (idx >= 0 && idx < fs->n && ly >= 74 && ly < w->h-TITLE_H-30) {
            struct timespec ts; clock_gettime(CLOCK_MONOTONIC,&ts);
            long long tick = (long long)ts.tv_sec*1000+ts.tv_nsec/1000000;
            if (fs->sel == idx && tick-fs->last_select_ms <= 400) files_open_selected(fs);
            else fs->sel = idx;
            fs->last_select_ms = tick;
        }
    } else if (w->app == APP_SETTINGS) {
        if (ly >= 86 && ly < 116) {
            if (lx >= 24 && lx < 134) S.dark = 1;
            if (lx >= 146 && lx < 256) S.dark = 0;
            theme_apply(); return;
        }
        for (int i=0; i<4; i++) if (lx >= 24+i*52 && lx < 56+i*52 && ly >= 160 && ly < 192) { S.accent=i; theme_apply(); return; }
        for (int i=0; i<3; i++) if (lx >= 24+i*120 && lx < 128+i*120 && ly >= 266 && ly < 328) { S.wall=i; wallpaper_render(); return; }
        if (lx >= 24 && lx < 76 && ly >= 380 && ly < 406) S.anim = !S.anim;
        if (ly >= 452 && ly < 482 && lx >= 24 && lx < 314 && (lx-24)%100 < 90) S.pointer_speed = ((lx-24)/100+1)*50;
        if (ly >= 602 && ly < 632) {
            if (lx >= 24 && lx < 134) S.keyboard_fr=0;
            if (lx >= 146 && lx < 256) S.keyboard_fr=1;
        }
    }
}

static void app_click(win_t *w, int lx, int ly) {
    settings_t previous = S;
    app_click_impl(w, lx, ly);
    if (!demo_mode && memcmp(&previous, &S, sizeof(S))) settings_saved = settings_save() ? 1 : -1;
}

static void mouse_event(void) {
    if (!mouse_click) return;
    mouse_click = 0;
    struct timespec click_time;
    clock_gettime(CLOCK_MONOTONIC, &click_time);
    long long now = (long long)click_time.tv_sec * 1000 + click_time.tv_nsec / 1000000;
    /* 1. menu Démarrer */
    if (start_open) {
        if (in_rect(mx, my, start_search_rect)) return;
        for (int i = 0; i < APP_COUNT; i++)
            if (in_rect(mx, my, start_app_rects[i])) { win_open(i); start_open = 0; return; }
        if (in_rect(mx, my, start_power_rect[0])) { power_action = 1; return; }
        if (in_rect(mx, my, start_power_rect[1])) { power_action = 2; return; }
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
static int documents_ready_for_power(void) {
    for (int i=0; i<MAX_WIN; i++) if (wins[i].used && wins[i].app == APP_EDITOR && ((editor_t*)wins[i].st)->dirty) {
        snprintf(((editor_t*)wins[i].st)->message,160,"Arrêt bloqué : enregistrez ou fermez ce document explicitement.");
        win_focus(&wins[i]); needs_redraw = 1; return 0;
    }
    return 1;
}
static void do_power(int action) {
    if (demo_mode) { power_action = 0; return; }
    if (!documents_ready_for_power()) { power_action = 0; return; }
    sync();
    if (action == 1) reboot(RB_POWER_OFF);
    else if (action == 2) reboot(RB_AUTOBOOT);
    _exit(0);
}

int main(void) {
    signal(SIGCHLD, SIG_IGN);
    const char *fbpath = getenv("POWSCRATE_FB");
    if (!fbpath) fbpath = "/dev/fb0";
    int cw = getenv("POWSCRATE_W") ? atoi(getenv("POWSCRATE_W")) : 1280;
    int ch = getenv("POWSCRATE_H") ? atoi(getenv("POWSCRATE_H")) : 800;
    demo_mode = getenv("POWSCRATE_DEMO") && getenv("POWSCRATE_DEMO")[0] == '1';
    const char *shot = getenv("POWSCRATE_SHOT");

    if (demo_mode || shot) {
        if (fb_open(&FB, NULL, cw, ch) != 0) { fprintf(stderr, "fb capture impossible\n"); return 1; }
    } else {
        if (fb_open(&FB, fbpath, cw, ch) != 0) { fprintf(stderr, "Impossible d'ouvrir %s\n", fbpath); return 1; }
        if (FB.capture) { fprintf(stderr, "Pas de framebuffer utilisable\n"); fb_close(&FB); return 1; }
    }
    if (!demo_mode) {
        VIDEO = FB;
        if (fb_open(&FB, NULL, VIDEO.w, VIDEO.h) != 0) {
            fb_close(&VIDEO); return 1;
        }
        last_frame = malloc(FB.maplen);
        if (!last_frame) { fb_close(&FB); fb_close(&VIDEO); return 1; }
        atexit(display_cleanup);
    }
    if (!demo_mode) settings_load();
    theme_apply();
    wallpaper_render();
    if (!demo_mode) {
        open_inputs();
        int tty = open("/dev/tty0", O_RDWR);
        if (tty >= 0) { ioctl(tty, KDSETMODE, KD_GRAPHICS); close(tty); }
    }

    if (demo_mode) {
        /* Scénario de démo déterministe : 3 captures */
        render();
        if (shot) { char p[512]; snprintf(p, sizeof(p), "%s1.ppm", shot); fb_dump_ppm(&FB, p); }
        win_open(APP_FILES);
        win_open(APP_TERM);
        render();
        if (shot) { char p[512]; snprintf(p, sizeof(p), "%s2.ppm", shot); fb_dump_ppm(&FB, p); }
        start_open = 1; start_anim = 8;
        render();
        if (shot) { char p[512]; snprintf(p, sizeof(p), "%s3.ppm", shot); fb_dump_ppm(&FB, p); }
        fprintf(stderr, "Démo terminée : captures écrites.\n");
        fb_close(&FB);
        return 0;
    }

    render();
    fprintf(stderr, "POWSCRATE: desktop ready %dx%d\n", FB.w, FB.h);
    fflush(stderr);

    /* Ne pas recomposer un bureau inactif 30 fois par seconde. */
    time_t last_refresh = 0;
    while (1) {
        mouse_poll();
        kbd_poll();
        mouse_event();
        drag_update();
        if (power_action) do_power(power_action);
        /* animations */
        for (int i = 0; i < MAX_WIN; i++)
            if (wins[i].used && wins[i].anim < 8) wins[i].anim++;
        if (start_open && start_anim < 8) { start_anim++; needs_redraw = 1; }
        /* terminal : lecture asynchrone */
        for (int i = 0; i < MAX_WIN; i++)
            if (wins[i].used && wins[i].app == APP_TERM) term_poll(wins[i].st);
        /* molette */
        if (wheel_delta) {
            win_t *w = win_at(mx, my);
            if (w && w->app == APP_TERM) {
                term_t *t = w->st;
                t->scroll = clampi(t->scroll + wheel_delta * 2, 0, t->nlines);
            } else if (w && w->app == APP_FILES) {
                files_t *fs = w->st;
                fs->scroll = clampi(fs->scroll + wheel_delta, 0, fs->n);
            } else if (w && w->app == APP_MONITOR) {
                monitor_t *m=w->st;
                w->content_scroll=clampi(w->content_scroll-wheel_delta*3,0,m->count > 0 ? m->count-1 : 0);
            } else if (w && w->app == APP_EDITOR) {
                editor_t *e = w->st;
                e->top = clampi(e->top-wheel_delta*3,0,editor_lines(e)-1); e->follow = 0;
            } else if (w && (w->app == APP_SETTINGS || w->app == APP_ABOUT)) {
                int content_height = w->app == APP_SETTINGS ? 660 : 420;
                int limit = content_height - (w->h - TITLE_H - 2);
                w->content_scroll = clampi(w->content_scroll - wheel_delta * 32, 0, limit > 0 ? limit : 0);
            }
            wheel_delta = 0;
        }
        time_t refresh = time(NULL);
        if (needs_redraw || refresh != last_refresh) {
            render(); needs_redraw = 0; last_refresh = refresh;
        }
        usleep(16000);
    }
    return 0;
}
