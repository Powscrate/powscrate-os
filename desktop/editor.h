/* Native text document model. No shell commands or mock filesystem. */
#ifndef POWSCRATE_EDITOR_H
#define POWSCRATE_EDITOR_H
#include <sys/stat.h>
#define EDITOR_CAP 65536

typedef struct {
    char text[EDITOR_CAP], undo[EDITOR_CAP];
    char path[1024], message[160];
    size_t len, pos, undo_len, undo_pos;
    int dirty, undo_valid, close_armed, top, left, follow, existed;
    struct stat source_stat;
} editor_t;

static size_t editor_prev(const editor_t *e, size_t p) {
    if (!p) return 0;
    p--;
    while (p && ((unsigned char)e->text[p] & 0xc0) == 0x80) p--;
    return p;
}
static size_t editor_next(const editor_t *e, size_t p) {
    if (p >= e->len) return e->len;
    p++;
    while (p < e->len && ((unsigned char)e->text[p] & 0xc0) == 0x80) p++;
    return p;
}
static size_t editor_line_start(const editor_t *e, size_t p) {
    while (p && e->text[p-1] != '\n') p--;
    return p;
}
static size_t editor_line_end(const editor_t *e, size_t p) {
    while (p < e->len && e->text[p] != '\n') p++;
    return p;
}
static int editor_column(const editor_t *e) {
    int col = 0;
    for (size_t p = editor_line_start(e,e->pos); p < e->pos; p = editor_next(e,p)) col++;
    return col;
}
static int editor_line(const editor_t *e) {
    int line = 0;
    for (size_t i = 0; i < e->pos; i++) if (e->text[i] == '\n') line++;
    return line;
}
static int editor_lines(const editor_t *e) {
    int lines = 1;
    for (size_t i = 0; i < e->len; i++) if (e->text[i] == '\n') lines++;
    return lines;
}
static size_t editor_at(const editor_t *e, int row, int col) {
    size_t p = 0;
    while (row-- > 0 && p < e->len) {
        p = editor_line_end(e,p);
        if (p < e->len) p++;
    }
    while (col-- > 0 && p < e->len && e->text[p] != '\n') p = editor_next(e,p);
    return p;
}
static void editor_snapshot(editor_t *e) {
    memcpy(e->undo,e->text,e->len+1); e->undo_len = e->len; e->undo_pos = e->pos;
    e->undo_valid = 1;
}
static void editor_changed(editor_t *e) {
    e->dirty = 1; e->close_armed = 0; e->follow = 1;
    snprintf(e->message,sizeof(e->message),"Modifié — Ctrl+S pour enregistrer");
}
static int editor_insert(editor_t *e, const char *text) {
    size_t n = strlen(text);
    if (n > EDITOR_CAP - 1 - e->len) {
        snprintf(e->message,sizeof(e->message),"Document plein (limite 64 Kio)."); return 0;
    }
    editor_snapshot(e);
    memmove(e->text + e->pos+n,e->text+e->pos,e->len-e->pos+1);
    memcpy(e->text+e->pos,text,n); e->pos += n; e->len += n;
    editor_changed(e); return 1;
}
static void editor_delete(editor_t *e, int backspace) {
    size_t a = backspace ? editor_prev(e,e->pos) : e->pos;
    size_t b = backspace ? e->pos : editor_next(e,e->pos);
    if (a == b) return;
    editor_snapshot(e);
    memmove(e->text+a,e->text+b,e->len-b+1); e->len -= b-a; e->pos = a;
    editor_changed(e);
}
static void editor_undo(editor_t *e) {
    if (!e->undo_valid) return;
    memcpy(e->text,e->undo,e->undo_len+1); e->len = e->undo_len; e->pos = e->undo_pos;
    e->undo_valid = 0; editor_changed(e);
}
static int editor_load(editor_t *e, const char *path) {
    if (strlen(path) >= sizeof(e->path)) {
        snprintf(e->message,sizeof(e->message),"Chemin trop long."); return 0;
    }
    struct stat st;
    if (stat(path,&st) != 0) {
        if (errno != ENOENT) { snprintf(e->message,sizeof(e->message),"Lecture : %s",strerror(errno)); return 0; }
        memset(e,0,sizeof(*e)); snprintf(e->path,sizeof(e->path),"%s",path); e->follow = 1;
        snprintf(e->message,sizeof(e->message),"Nouveau document — Ctrl+S pour créer le fichier."); return 1;
    }
    if (!S_ISREG(st.st_mode) || st.st_size >= EDITOR_CAP) {
        snprintf(e->message,sizeof(e->message),"Fichier refusé : texte régulier de moins de 64 Kio requis."); return 0;
    }
    FILE *f = fopen(path,"rb");
    if (!f) { snprintf(e->message,sizeof(e->message),"Lecture : %s",strerror(errno)); return 0; }
    char *buf = malloc(EDITOR_CAP);
    if (!buf) { fclose(f); return 0; }
    size_t n = fread(buf,1,EDITOR_CAP-1,f);
    int extra = fgetc(f);
    int failed = ferror(f) || extra != EOF;
    fclose(f);
    if (failed || memchr(buf,0,n)) {
        free(buf); snprintf(e->message,sizeof(e->message),"Fichier binaire ou lecture incomplète : refusé."); return 0;
    }
    memset(e,0,sizeof(*e)); memcpy(e->text,buf,n); e->len = n;
    free(buf); snprintf(e->path,sizeof(e->path),"%s",path); e->follow = 1;
    e->existed = 1; e->source_stat = st;
    snprintf(e->message,sizeof(e->message),"Fichier chargé — Ctrl+S : enregistrer, Ctrl+Z : annuler une action.");
    return 1;
}
static int editor_save(editor_t *e) {
    if (!e->path[0]) { snprintf(e->message,sizeof(e->message),"Aucun document à enregistrer."); return 0; }
    struct stat st;
    mode_t mode = 0600;
    if (lstat(e->path,&st) == 0) {
        if (!S_ISREG(st.st_mode)) { snprintf(e->message,sizeof(e->message),"Écriture refusée : fichier spécial ou lien symbolique."); return 0; }
        if (!e->existed || st.st_ino != e->source_stat.st_ino || st.st_dev != e->source_stat.st_dev ||
            st.st_size != e->source_stat.st_size || st.st_mtim.tv_sec != e->source_stat.st_mtim.tv_sec ||
            st.st_mtim.tv_nsec != e->source_stat.st_mtim.tv_nsec) {
            snprintf(e->message,sizeof(e->message),"Conflit : fichier modifié ailleurs. Fermez puis rouvrez-le."); return 0;
        }
        mode = st.st_mode & 0777;
    } else if (e->existed || errno != ENOENT) {
        snprintf(e->message,sizeof(e->message),"Fichier disparu ou inaccessible : écriture refusée."); return 0;
    }
    char tmp[1100]; snprintf(tmp,sizeof(tmp),"%s.pows-XXXXXX",e->path);
    int fd = mkstemp(tmp);
    if (fd < 0) { snprintf(e->message,sizeof(e->message),"Enregistrement : %s",strerror(errno)); return 0; }
    int ok = fchmod(fd,mode) == 0;
    size_t written = 0;
    while (ok && written < e->len) {
        ssize_t n = write(fd,e->text+written,e->len-written);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) { ok = 0; break; }
        written += n;
    }
    if (ok && fsync(fd) != 0) ok = 0;
    if (close(fd) != 0) ok = 0;
    if (ok && rename(tmp,e->path) == 0) {
        e->existed = stat(e->path,&e->source_stat) == 0;
        e->dirty = e->close_armed = 0;
        snprintf(e->message,sizeof(e->message),"Enregistré (%zu octets).",e->len); return 1;
    }
    unlink(tmp); snprintf(e->message,sizeof(e->message),"Échec d'enregistrement ; original conservé."); return 0;
}
#endif
