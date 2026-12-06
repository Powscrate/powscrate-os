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
#include <errno.h>
#include "editor.h"
#include "cursor.h"
#include "monitor.h"

#include "core/types.h"
#include "core/state.h"
#include "themes/theme.h"

#include "graphics/render.h"


/* ---------------- Applications ---------------- */
enum { APP_TERM = 0, APP_FILES = 1, APP_SETTINGS = 2, APP_ABOUT = 3, APP_EDITOR = 4, APP_MONITOR = 5, APP_COUNT = 6 };
static const char *APP_NAMES[APP_COUNT] = { "Terminal", "Fichiers", "Paramètres", "À propos", "Notes", "Système" };

/* ---------------- Icônes dessinées en code ---------------- */
static void icon_logo(fb_t *f, int x, int y, int s, uint32_t c) {
    /* Marque P simple et lisible. */
    int t = s / 7 + 1;
    fb_rrect(f, x + s/5, y + s/6, t, s*2/3, t/2, c, 255);
    fb_rrect(f, x + s/5, y + s/6, s/2, t, t/2, c, 255);
    fb_rrect(f, x + s/5, y + s/2 - t/2, s/2, t, t/2, c, 255);
    fb_rrect(f, x + s/5 + s/2 - t, y + s/6, t, s/3 + t, t/2, c, 255);
    fb_circle(f, x + s*3/4, y + s*3/4, t, RGB(167,243,208), 255);
}
static void icon_term(fb_t *f, int x, int y, int s, uint32_t bg, uint32_t fg) {
    fb_rrect(f, x, y, s, s, s/4, bg, 255);
    fb_rrect(f, x, y, s, s/5, s/4, RGB(48,54,68), 255);
    fb_circle(f, x + s/6, y + s/10, s/18 + 1, RGB(255,95,86), 255);
    fb_circle(f, x + s/6 + s/6, y + s/10, s/18 + 1, RGB(255,189,46), 255);
    fb_circle(f, x + s/6 + s/3, y + s/10, s/18 + 1, RGB(39,201,63), 255);
    fb_text(f, x + s/6, y + s/2 - 2, ">_", s >= 40 ? 2 : 1, fg);
}
static void icon_files(fb_t *f, int x, int y, int s) {
    uint32_t back = RGB(224, 158, 48);
    uint32_t front = RGB(250, 198, 90);
    fb_rrect(f, x + 2, y + s/5, s - 4, s*3/4, s/8, back, 255);
    fb_rrect(f, x + s/8, y + s/8, s/3, s/5, 3, back, 255);
    fb_rrect(f, x + 2, y + s/3, s - 4, s*3/5, s/8, front, 255);
    fb_rect(f, x + 2, y + s/3, s - 4, s/8, front);
}
static void icon_settings(fb_t *f, int x, int y, int s, uint32_t c) {
    int cx = x + s / 2, cy = y + s / 2, r = s / 3;
    int t = s/6 > 2 ? s/6 : 2;
    fb_circle(f, cx, cy, r, c, 255);
    fb_rect(f, cx - t/2, y + 1, t, s - 2, c);
    fb_rect(f, x + 1, cy - t/2, s - 2, t, c);
    fb_rect(f, cx - t/2, y + 1, t, s - 2, c);
    fb_rrect(f, x + s/6, y + s/6, s*2/3, s*2/3, 2, c, 255);
    fb_circle(f, cx, cy, r, c, 255);
    fb_circle(f, cx, cy, r - s/8, RGB(72, 82, 100), 255);
    fb_circle(f, cx, cy, s/9 + 1, c, 255);
}
static void icon_search(fb_t *f, int x, int y, int s, uint32_t c) {
    int r = s / 4;
    int cx = x + s/3, cy = y + s/3;
    fb_circle(f, cx, cy, r, c, 255);
    fb_circle(f, cx, cy, r - 2, T.win_bg, 255);
    for (int i = 0; i < s/3; i++) fb_rrect(f, cx + r - 2 + i, cy + r - 2 + i, 3, 3, 1, c, 255);
}
static void icon_power(fb_t *f, int x, int y, int s, uint32_t c) {
    int cx = x + s / 2, cy = y + s / 2 + 2, r = s / 3;
    fb_circle(f, cx, cy, r, c, 255);
    fb_circle(f, cx, cy, r - 2, T.panel_hi, 255);
    fb_rrect(f, cx - 2, y + s/6, 4, s/2, 2, c, 255);
    fb_rect(f, cx - 3, cy - r/2, 6, r/2, T.panel_hi);
}
static void icon_user(fb_t *f, int x, int y, int s, uint32_t c) {
    int cx = x + s / 2;
    fb_circle(f, cx, y + s/3, s/6, c, 255);
    fb_rrect(f, x + s/6, y + s*3/5, s*2/3, s/3, s/6, c, 255);
}
static void draw_icon(fb_t *f, int app, int x, int y, int s) {
    switch (app) {
    case APP_TERM:
        icon_term(f, x, y, s, RGB(28, 32, 42), RGB(116, 238, 156));
        break;
    case APP_FILES:
        icon_files(f, x, y, s);
        break;
    case APP_SETTINGS:
        fb_rrect(f, x, y, s, s, s/4, RGB(86, 98, 118), 255);
        icon_settings(f, x + s/6, y + s/6, s*2/3, RGB(230, 236, 245));
        break;
    case APP_MONITOR:
        fb_rrect(f, x, y, s, s, s/4, RGB(24, 64, 74), 255);
        for (int i = 0; i < 4; i++) {
            int bh = s/6 + i * s/8;
            fb_rrect(f, x + s/6 + i*(s/6), y + s - s/5 - bh, s/8, bh, 2, RGB(120, 226, 214), 255);
        }
        break;
    case APP_EDITOR:
        fb_rrect(f, x, y, s, s, s/4, RGB(236, 244, 250), 255);
        fb_rrect(f, x, y, s, s/5, s/4, RGB(86, 170, 232), 255);
        for (int i = 0; i < 4; i++) fb_rrect(f, x + s/5, y + s/3 + i*s/8, s*3/5 - (i==3?s/5:0), 2, 1, RGB(120, 136, 156), 255);
        break;
    case APP_ABOUT:
        fb_rrect(f, x, y, s, s, s/4, RGB(40, 86, 170), 255);
        fb_text_c(f, x + s/2, y + s/4 - (s>=40?2:0), "i", s >= 40 ? 2 : 1, RGB(240, 246, 255));
        break;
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
    int view; /* 0 liste, 1 grille */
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
        else if (c == '\b' || c == 127) {
            if (cursor > 0) {
                cursor--;
                if (cursor == length - 1) { cur[cursor] = 0; length = cursor; }
            }
        } else if (c >= 32 || c == '\t') {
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

#include "shell/wm.h"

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
    fb_rect(&FB, cx, cy, cw, ch, RGB(18, 22, 30));
    int lh = 19, rows = (ch - 16) / lh;
    int cols = (cw - 24) / 8;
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
        uint32_t col = RGB(214, 220, 228);
        const char *s = t->lines[li];
        if (strstr(s, "powscrate@os") || strstr(s, "$ ")) col = RGB(126, 214, 198);
        else if (strstr(s, "ERREUR") || strstr(s, "error") || strstr(s, "Erreur") || strstr(s, "not found") || strstr(s, "No such"))
            col = RGB(255, 140, 140);
        else if (strstr(s, "OK") || strstr(s, "done") || strstr(s, "réussi"))
            col = RGB(170, 235, 170);
        else if (s[0] == '#') col = RGB(150, 160, 175);
        fb_text_mono(&FB, cx + 12, cy + 8 + i * lh, s, col);
    }
    /* curseur bloc */
    if (t->nlines > 0 && t->scroll == 0) {
        int li = t->nlines - 1;
        int row = li - start;
        if (row >= 0 && row < rows) {
            int col = (int)strlen(t->lines[li]);
            fb_rrect(&FB, cx + 12 + col * 8, cy + 8 + row * lh, 8, 16, 2, T.accent, 220);
        }
    }
}
static void draw_files(win_t *w, int cx, int cy, int cw, int ch) {
    files_t *fs = w->st;
    fb_rect(&FB, cx, cy, cw, ch, T.win_bg);
    /* barre d'outils */
    fb_rect(&FB, cx, cy, cw, 74, T.titlebar);
    fb_rrect(&FB, cx + 8, cy + 6, 84, 26, 7, T.panel_hi, 255);
    fb_text(&FB, cx + 20, cy + 13, "< Haut", 1, T.text);
    fb_rrect(&FB,cx+98,cy+6,84,26,7,T.panel_hi,255);
    fb_text_c(&FB,cx+140,cy+13,"+ Note",1,T.text);
    fb_rrect(&FB,cx+188,cy+6,84,26,7,T.panel_hi,255);
    fb_text_c(&FB,cx+230,cy+13,"+ Dossier",1,T.text);
    fb_rrect(&FB,cx+278,cy+6,84,26,7,fs->view==0?T.accent:T.panel_hi,255);
    fb_text_c(&FB,cx+320,cy+13,"Liste",1,fs->view==0?RGB(255,255,255):T.text);
    fb_rrect(&FB,cx+368,cy+6,84,26,7,fs->view==1?T.accent:T.panel_hi,255);
    fb_text_c(&FB,cx+410,cy+13,"Grille",1,fs->view==1?RGB(255,255,255):T.text);
    fb_text(&FB,cx+12,cy+46,fs->path,1,T.text_dim);

    if (fs->view == 1) {
        int cellW = 104, cellH = 96;
        int cols = (cw - 20) / cellW; if (cols < 1) cols = 1;
        int rows = (ch - 116) / cellH; if (rows < 1) rows = 1;
        int visible = cols * rows;
        int start = (fs->scroll / cols) * cols;
        for (int i = 0; i < visible; i++) {
            int idx = start + i;
            if (idx >= fs->n) break;
            int gx = cx + 10 + (i % cols) * cellW;
            int gy = cy + 82 + (i / cols) * cellH;
            if (idx == fs->sel) fb_rrect(&FB, gx+2, gy+2, cellW-8, cellH-8, 10, T.accent, 60);
            if (fs->isdir[idx]) icon_files(&FB, gx + cellW/2 - 20, gy + 8, 40);
            else {
                fb_rrect(&FB, gx + cellW/2 - 16, gy + 10, 32, 40, 6, RGB(230,236,244), 255);
                fb_rrect(&FB, gx + cellW/2 - 16, gy + 10, 32, 10, 6, RGB(120,170,220), 255);
            }
            char name[64]; snprintf(name,sizeof(name),"%.*s",(int)(sizeof(name)-1),fs->names[idx]);
            int maxw = cellW - 14;
            if (fb_text_w(name,1) > maxw) {
                size_t l = strlen(name);
                while (l > 4 && fb_text_w(name,1) > maxw-12) { name[l-1]=0; l--; }
                strcat(name,"...");
            }
            fb_text_c(&FB, gx + cellW/2 - 2, gy + 60, name, 1, T.text);
        }
        if (fs->n == 0) fb_text(&FB, cx + 20, cy + 96, "(dossier vide)", 1, T.text_dim);
    } else {
        /* en-tête liste */
        fb_rect(&FB,cx,cy+74,cw,24,T.panel);
        fb_text(&FB,cx+44,cy+80,"Nom",1,T.text_dim);
        fb_text(&FB,cx+cw-140,cy+80,"Type",1,T.text_dim);
        int rh = 28, rows = (ch - 140) / rh;
        for (int i = 0; i < rows; i++) {
            int idx = fs->scroll + i;
            if (idx >= fs->n) break;
            int ry = cy + 100 + i * rh;
            if (idx == fs->sel) fb_rrect(&FB, cx + 6, ry, cw - 12, rh - 2, 7, T.accent, 70);
            if (fs->isdir[idx]) icon_files(&FB, cx + 14, ry + 5, 18);
            else fb_rrect(&FB, cx + 16, ry + 6, 14, 16, 3, RGB(210,220,232), 255);
            fb_text(&FB, cx + 44, ry + 8, fs->names[idx], 1, T.text);
            fb_text(&FB, cx + cw - 140, ry + 8, fs->isdir[idx] ? "Dossier" : "Fichier", 1, T.text_dim);
        }
        if (fs->n == 0) fb_text(&FB, cx + 20, cy + 110, "(dossier vide)", 1, T.text_dim);
    }

    fb_rect(&FB,cx,cy+ch-28,cw,28,T.titlebar);
    char status[256];
    if (fs->message[0]) snprintf(status,sizeof(status),"%d éléments | %s",fs->n,fs->message);
    else if (fs->sel>=0 && fs->sel<fs->n) {
        char path[1280]; struct stat st; snprintf(path,sizeof(path),"%s/%s",fs->path,fs->names[fs->sel]);
        if (stat(path,&st)==0 && !fs->isdir[fs->sel]) snprintf(status,sizeof(status),"%d éléments | %s (%ld o) | F2 renommer | Suppr supprimer",fs->n,fs->names[fs->sel],(long)st.st_size);
        else snprintf(status,sizeof(status),"%d éléments | %s | F2 renommer | Suppr supprimer",fs->n,fs->names[fs->sel]);
    } else snprintf(status,sizeof(status),"%d éléments | Entrée ouvrir | F2 renommer | Ctrl+C/V copier-coller",fs->n);
    fb_text(&FB,cx+10,cy+ch-21,status,1,T.text_dim);
}
static void draw_settings(win_t *w, int cx, int cy, int cw, int ch) {
    (void)w;
    fb_rect(&FB, cx, cy, cw, ch, T.win_bg);
    fb_text(&FB, cx + 24, cy + 20, "Paramètres", 2, T.text);
    fb_text(&FB, cx + 24, cy + 48, "Personnalisez Powscrate pour votre usage.", 1, T.text_dim);

    /* Carte Apparence */
    int y = cy + 78;
    fb_rrect(&FB, cx + 16, y, cw - 32, 150, 12, T.panel, 255);
    fb_rrect(&FB, cx + 16, y, cw - 32, 150, 12, T.win_border, 255);
    fb_rrect(&FB, cx + 17, y + 1, cw - 34, 148, 11, T.panel, 255);
    fb_text(&FB, cx + 28, y + 16, "Apparence", 1, T.text);
    fb_text(&FB, cx + 28, y + 42, "Thème", 1, T.text_dim);
    fb_rrect(&FB, cx + 170, y + 34, 96, 30, 8, S.dark ? T.accent : T.panel_hi, 255);
    fb_text_c(&FB, cx + 218, y + 42, "Sombre", 1, S.dark ? RGB(255,255,255) : T.text);
    fb_rrect(&FB, cx + 276, y + 34, 96, 30, 8, !S.dark ? T.accent : T.panel_hi, 255);
    fb_text_c(&FB, cx + 324, y + 42, "Clair", 1, !S.dark ? RGB(255,255,255) : T.text);
    fb_text(&FB, cx + 28, y + 84, "Couleur d'accent", 1, T.text_dim);
    for (int i = 0; i < 4; i++) {
        int bx = cx + 170 + i * 48;
        fb_circle(&FB, bx + 16, y + 92, 14, ACCENTS[i], 255);
        if (S.accent == i) {
            fb_circle(&FB, bx + 16, y + 92, 18, T.text, 255);
            fb_circle(&FB, bx + 16, y + 92, 15, ACCENTS[i], 255);
        }
    }
    fb_text(&FB, cx + 170, y + 118, ACCENT_NAMES[S.accent], 1, T.text_dim);

    /* Carte Fond d'écran */
    y = cy + 240;
    fb_rrect(&FB, cx + 16, y, cw - 32, 150, 12, T.panel, 255);
    fb_rrect(&FB, cx + 16, y, cw - 32, 150, 12, T.win_border, 255);
    fb_rrect(&FB, cx + 17, y + 1, cw - 34, 148, 11, T.panel, 255);
    fb_text(&FB, cx + 28, y + 16, "Fond d'écran", 1, T.text);
    fb_text(&FB, cx + 28, y + 38, "Choisissez l'ambiance du bureau.", 1, T.text_dim);
    const char *wnames[3] = { "Bleu", "Soleil", "Forêt" };
    for (int i = 0; i < 3; i++) {
        int bx = cx + 24 + i * 136;
        int by = y + 64;
        if (S.wall == i) fb_rrect(&FB, bx - 2, by - 2, 124, 74, 10, T.accent, 255);
        fb_rrect(&FB, bx, by, 120, 70, 8, T.panel_hi, 255);
        uint32_t top = i == 1 ? RGB(38, 8, 34) : i == 2 ? RGB(3, 24, 20) : RGB(8, 14, 48);
        uint32_t bot = i == 1 ? RGB(88, 22, 58) : i == 2 ? RGB(7, 44, 34) : RGB(26, 10, 58);
        fb_grad_v(&FB, bx + 2, by + 2, 116, 46, top, bot);
        fb_circle(&FB, bx + 36, by + 24, 14, ACCENTS[S.accent], 150);
        fb_circle(&FB, bx + 84, by + 20, 10, T.accent2, 130);
        fb_text_c(&FB, bx + 60, by + 54, wnames[i], 1, T.text);
    }

    /* Carte Interface */
    y = cy + 402;
    fb_rrect(&FB, cx + 16, y, cw - 32, 150, 12, T.panel, 255);
    fb_rrect(&FB, cx + 16, y, cw - 32, 150, 12, T.win_border, 255);
    fb_rrect(&FB, cx + 17, y + 1, cw - 34, 148, 11, T.panel, 255);
    fb_text(&FB, cx + 28, y + 16, "Interface", 1, T.text);
    fb_text(&FB, cx + 28, y + 46, "Animations", 1, T.text_dim);
    fb_rrect(&FB, cx + 280, y + 40, 52, 28, 14, S.anim ? T.accent : T.panel_hi, 255);
    fb_circle(&FB, cx + 280 + (S.anim ? 38 : 14), y + 54, 10, RGB(255,255,255), 255);
    fb_text(&FB, cx + 340, y + 46, S.anim ? "Activées" : "Désactivées", 1, T.text_dim);
    fb_text(&FB, cx + 28, y + 92, "Vitesse du pointeur", 1, T.text_dim);
    const char *speeds[] = {"Lente", "Normale", "Rapide"};
    for (int i = 0; i < 3; i++) {
        int bx = cx + 170 + i * 92;
        int sel = (S.pointer_speed == (i + 1) * 50);
        fb_rrect(&FB, bx, y + 86, 84, 30, 8, sel ? T.accent : T.panel_hi, 255);
        fb_text_c(&FB, bx + 42, y + 93, speeds[i], 1, sel ? RGB(255,255,255) : T.text);
    }
    fb_text(&FB, cx + 28, y + 126, "VirtualBox : Ctrl droite libère la souris et le clavier.", 1, T.text_dim);

    /* Carte Clavier */
    y = cy + 564;
    fb_rrect(&FB, cx + 16, y, cw - 32, 96, 12, T.panel, 255);
    fb_rrect(&FB, cx + 16, y, cw - 32, 96, 12, T.win_border, 255);
    fb_rrect(&FB, cx + 17, y + 1, cw - 34, 94, 11, T.panel, 255);
    fb_text(&FB, cx + 28, y + 16, "Clavier", 1, T.text);
    fb_text(&FB, cx + 28, y + 44, "Disposition (F6 pour basculer)", 1, T.text_dim);
    fb_rrect(&FB, cx + 276, y + 36, 96, 30, 8, !S.keyboard_fr ? T.accent : T.panel_hi, 255);
    fb_text_c(&FB, cx + 324, y + 44, "QWERTY", 1, !S.keyboard_fr ? RGB(255,255,255) : T.text);
    fb_rrect(&FB, cx + 382, y + 36, 96, 30, 8, S.keyboard_fr ? T.accent : T.panel_hi, 255);
    fb_text_c(&FB, cx + 430, y + 44, "AZERTY", 1, S.keyboard_fr ? RGB(255,255,255) : T.text);

    /* Carte Système */
    y = cy + 672;
    fb_rrect(&FB, cx + 16, y, cw - 32, 92, 12, T.panel, 255);
    fb_rrect(&FB, cx + 16, y, cw - 32, 92, 12, T.win_border, 255);
    fb_rrect(&FB, cx + 17, y + 1, cw - 34, 90, 11, T.panel, 255);
    fb_text(&FB, cx + 28, y + 16, "Système", 1, T.text);
    fb_text(&FB, cx + 28, y + 42,
            settings_saved < 0 ? "Erreur : les réglages n'ont pas pu être enregistrés." :
            "Réglages enregistrés automatiquement.", 1, T.text_dim);
    fb_text(&FB, cx + 28, y + 64,
            getenv("POWSCRATE_PERSISTENT") ? "Mode persistant : le disque de données est monté." :
            "Mode live : sans disque de données, les changements sont perdus à l'arrêt.", 1, T.text_dim);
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
    fb_text_c(&FB, cx + cw / 2, cy + 316, "Léger. Rapide. Utile.", 1, T.accent2);
    fb_text_c(&FB, cx + cw / 2, cy + 342, "Créé à Madagascar par Pow'scrate.", 1, T.text_dim);
    fb_text_c(&FB, cx + cw / 2, cy + 368, "VirtualBox : Ctrl droite libère souris et clavier.", 1, T.text_dim);
    fb_text_c(&FB, cx + cw / 2, cy + 392, "Ctrl+N : Notes | Ctrl+T : terminal | Alt+Tab : changer", 1, T.text_dim);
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
    fb_rrect(&FB, x + 8, y + 12, ww, hh, WIN_R, RGB(0, 0, 0), 40);
    fb_rrect(&FB, x + 3, y + 5, ww, hh, WIN_R, RGB(0, 0, 0), 28);
    /* fond sans bordure */
    fb_rrect(&FB, x, y, ww, hh, WIN_R, T.win_bg, 255);
    fb_clip_t outer_clip = fb_clip_save(&FB);
    fb_clip_intersect(&FB, x, y, ww, hh);
    if (w->app == APP_EDITOR) snprintf(w->title,sizeof(w->title),"Notes%s",((editor_t*)w->st)->dirty ? " — modifié" : "");
    /* barre de titre */
    fb_rrect(&FB, x, y, ww, TITLE_H, WIN_R, w->focused ? T.titlebar : T.win_bg, 255);
    fb_rect(&FB, x, y + WIN_R, ww, TITLE_H - WIN_R, w->focused ? T.titlebar : T.win_bg);
    draw_icon(&FB, w->app, x + 10, y + 8, 20);
    fb_clip_t title_clip = fb_clip_save(&FB);
    fb_clip_intersect(&FB, x + 38, y, ww - 188, TITLE_H);
    fb_text(&FB, x + 40, y + 10, w->title, 1, T.text);
    fb_clip_restore(&FB, title_clip);
    /* boutons fenêtre */
    int bw = 46;
    int bx = x + ww - 1 - bw * 3;
    int hover_min = (mx >= bx && mx < bx + bw && my >= y && my < y + TITLE_H);
    int hover_max = (mx >= bx + bw && mx < bx + bw * 2 && my >= y && my < y + TITLE_H);
    int hover_close = (mx >= bx + bw * 2 && mx < bx + bw * 3 && my >= y && my < y + TITLE_H);
    if (hover_min) fb_rect(&FB, bx, y + 1, bw, TITLE_H - 1, T.hover_bg);
    if (hover_max) fb_rect(&FB, bx + bw, y + 1, bw, TITLE_H - 1, T.hover_bg);
    /* réduire */
    fb_rect(&FB, bx + 17, y + TITLE_H / 2, 12, 1, T.text);
    /* agrandir */
    fb_rrect(&FB, bx + bw + 17, y + 12, 11, 11, 2, T.text, 255);
    fb_rrect(&FB, bx + bw + 19, y + 14, 7, 7, 1, (hover_max ? T.hover_bg : (w->focused ? T.titlebar : T.win_bg)), 255);
    /* fermer */
    int cxb = bx + bw * 2;
    if (hover_close) fb_rect(&FB, cxb, y + 1, bw, TITLE_H - 1, RGB(232, 17, 35));
    uint32_t close_c = hover_close ? RGB(255,255,255) : T.text;
    for (int i = 0; i < 9; i++) {
        fb_put(&FB, cxb + 18 + i, y + 13 + i, close_c);
        fb_put(&FB, cxb + 26 - i, y + 13 + i, close_c);
    }
    /* contenu */
    if (w->app == APP_SETTINGS || w->app == APP_ABOUT) {
        int limit = (w->app == APP_SETTINGS ? 780 : 420) - (hh - TITLE_H);
        w->content_scroll = clampi(w->content_scroll, 0, limit > 0 ? limit : 0);
    }
    fb_clip_intersect(&FB, x, y + TITLE_H, ww, hh - TITLE_H);
    int pixel_scroll = (w->app == APP_SETTINGS || w->app == APP_ABOUT) ? w->content_scroll : 0;
    draw_app(w, x, y + TITLE_H - pixel_scroll,
             ww, hh - TITLE_H + pixel_scroll);
    if (w->app == APP_SETTINGS || w->app == APP_ABOUT) {
        int total = w->app == APP_SETTINGS ? 780 : 420;
        int view = hh - TITLE_H;
        if (total > view) {
            int thumb = view * view / total;
            if (thumb < 24) thumb = 24;
            int top = w->content_scroll * (view - thumb) / (total - view);
            fb_rrect(&FB, x + ww - 8, y + TITLE_H + 4 + top, 4, thumb, 2, T.text_dim, 120);
        }
    }
    if (w->state == 0) {
        for (int line = 0; line < 3; line++) for (int dot = 0; dot <= line; dot++)
            fb_circle(&FB, x + ww - 5 - line * 4 + dot * 4,
                      y + hh - 5 - dot * 4, 1, T.text_dim, 140);
    }
    fb_clip_restore(&FB, outer_clip);

}

#include "shell/taskbar.h"

/* ---------------- Icônes du bureau ---------------- */
static int desk_rects[APP_COUNT][4];
static int desk_sel = -1;
static void draw_desktop_icons(void) {
    for (int i = 0; i < APP_COUNT; i++) {
        int rows = (FB.h-TASKBAR_H-28)/100; if (rows < 1) rows=1;
        int x = 18+(i/rows)*100, y = 18 + (i%rows)*100;
        desk_rects[i][0] = x; desk_rects[i][1] = y;
        desk_rects[i][2] = 84; desk_rects[i][3] = 88;
        int hovered = (mx >= x && mx < x + 84 && my >= y && my < y + 88);
        if (i == desk_sel) fb_rrect(&FB, x, y, 84, 88, 10, T.accent, 45);
        else if (hovered) fb_rrect(&FB, x, y, 84, 88, 10, T.hover, 40);
        draw_icon(&FB, i, x + 18, y + 8, 46);
        fb_text_c(&FB, x + 42, y + 62, APP_NAMES[i], 1, T.text);
    }
}

/* ---------------- Curseur ---------------- */
static void draw_cursor(void) {
    cursor_paint(&FB,mx,my,T.accent);
}

/* ---------------- Rendu complet ---------------- */
#include "shell/menus_dialogs.h"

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
    draw_context_menu();
    draw_confirm_dialog();
    draw_prompt_dialog();
    draw_cursor();
    present_frame();
}

#include "input/input.h"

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
        draw_boot_splash();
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
        mouse_right_event();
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
                int content_height = w->app == APP_SETTINGS ? 780 : 420;
                int limit = content_height - (w->h - TITLE_H);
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
