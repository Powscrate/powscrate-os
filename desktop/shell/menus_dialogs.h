#ifndef POWSCRATE_SHELL_MENUS_DIALOGS_H
#define POWSCRATE_SHELL_MENUS_DIALOGS_H

#include "../core/state.h"

/* ---------------- Menus contextuels / dialogues ---------------- */
static void prompt_begin(int action, int target, const char *title, const char *initial) {
    prompt_open = 1; prompt_action = action; prompt_target_win = target;
    snprintf(prompt_title,sizeof(prompt_title),"%s",title);
    snprintf(prompt_buf,sizeof(prompt_buf),"%s",initial?initial:"");
}
static int copy_file_simple(const char *src, const char *dst) {
    FILE *in=fopen(src,"rb"); if(!in) return 0;
    FILE *out=fopen(dst,"wb"); if(!out){ fclose(in); return 0; }
    char buf[8192]; size_t n; int ok=1;
    while((n=fread(buf,1,sizeof(buf),in))>0){ if(fwrite(buf,1,n,out)!=n){ ok=0; break; } }
    if (fclose(out)!=0) ok=0;
    fclose(in);
    return ok;
}
static void prompt_apply(void) {
    if (!prompt_open) return;
    if (prompt_target_win < 0 || prompt_target_win >= MAX_WIN || !wins[prompt_target_win].used) { prompt_open=0; return; }
    win_t *w = &wins[prompt_target_win];
    if (w->app != APP_FILES || !w->st) { prompt_open=0; return; }
    files_t *fs = w->st;
    if (!prompt_buf[0]) { snprintf(fs->message,sizeof(fs->message),"Nom vide."); prompt_open=0; return; }
    if (strchr(prompt_buf,'/')) { snprintf(fs->message,sizeof(fs->message),"Nom invalide."); prompt_open=0; return; }
    char path[1280]; snprintf(path,sizeof(path),"%s/%s",fs->path,prompt_buf);
    if (prompt_action == 1) {
        if (fs->sel>=0 && fs->sel<fs->n) {
            char old[1024]; snprintf(old,sizeof(old),"%s/%s",fs->path,fs->names[fs->sel]);
            if (rename(old,path)==0) { files_refresh(fs); snprintf(fs->message,sizeof(fs->message),"Renommé."); }
            else snprintf(fs->message,sizeof(fs->message),"Renommage impossible: %s",strerror(errno));
        }
    } else if (prompt_action == 2) {
        int fd = open(path,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);
        if (fd>=0) { close(fd); files_refresh(fs); snprintf(fs->message,sizeof(fs->message),"Document créé."); open_document(path); }
        else snprintf(fs->message,sizeof(fs->message),"Création impossible: %s",strerror(errno));
    } else if (prompt_action == 3) {
        if (mkdir(path,0700)==0) { files_refresh(fs); snprintf(fs->message,sizeof(fs->message),"Dossier créé."); }
        else snprintf(fs->message,sizeof(fs->message),"Création impossible: %s",strerror(errno));
    }
    prompt_open = 0;
}
static void draw_prompt_dialog(void) {
    if (!prompt_open) return;
    fb_rect_alpha(&FB,0,0,FB.w,FB.h,RGB(0,0,0),80);
    int w=460,h=170,x=FB.w/2-w/2,y=FB.h/2-h/2;
    fb_rrect(&FB,x+4,y+8,w,h,14,RGB(0,0,0),60);
    fb_rrect(&FB,x,y,w,h,14,T.panel,250);
    fb_rrect(&FB,x+1,y+1,w-2,h-2,13,T.panel,250);
    fb_text(&FB,x+24,y+24,prompt_title,1,T.text);
    fb_rrect(&FB,x+24,y+58,w-48,36,8,T.win_bg,255);
    fb_rrect(&FB,x+24,y+58,w-48,36,8,T.win_border,255);
    fb_rrect(&FB,x+25,y+59,w-50,34,7,T.win_bg,255);
    fb_text(&FB,x+34,y+69,prompt_buf[0]?prompt_buf:"",1,T.text);
    int tw = fb_text_w(prompt_buf,1);
    fb_rect(&FB,x+34+tw,y+66,2,18,T.accent);
    fb_rrect(&FB,x+w-220,y+h-50,96,34,8,T.panel_hi,255); fb_text_c(&FB,x+w-172,y+h-41,"Annuler",1,T.text);
    fb_rrect(&FB,x+w-112,y+h-50,88,34,8,T.accent,255); fb_text_c(&FB,x+w-68,y+h-41,"OK",1,RGB(255,255,255));
}
static int prompt_click(void){
    if (!prompt_open) return 0;
    int w=460,h=170,x=FB.w/2-w/2,y=FB.h/2-h/2;
    if (mx>=x+w-220 && mx<x+w-124 && my>=y+h-50 && my<y+h-16){ prompt_open=0; return 1; }
    if (mx>=x+w-112 && mx<x+w-24 && my>=y+h-50 && my<y+h-16){ prompt_apply(); return 1; }
    if (mx<x||mx>x+w||my<y||my>y+h){ prompt_open=0; return 1; }
    return 1;
}
static void draw_confirm_dialog(void) {
    if (!confirm_action) return;
    fb_rect_alpha(&FB, 0, 0, FB.w, FB.h, RGB(0,0,0), 90);
    int w=460,h=180,x=FB.w/2-w/2,y=FB.h/2-h/2;
    fb_rrect(&FB,x+4,y+8,w,h,14,RGB(0,0,0),60);
    fb_rrect(&FB,x,y,w,h,14,T.panel,250);
    fb_rrect(&FB,x+1,y+1,w-2,h-2,13,T.panel,250);
    const char *title = confirm_action==1?"Éteindre Powscrate OS ?":confirm_action==2?"Redémarrer Powscrate OS ?":"Supprimer cet élément ?";
    const char *msg = confirm_action==3?confirm_label:"Les documents non enregistrés seront perdus.";
    fb_text(&FB,x+24,y+24,title,1,T.text);
    fb_text(&FB,x+24,y+56,msg,1,T.text_dim);
    if (confirm_action==3) fb_text(&FB,x+24,y+80,"Cette action est définitive.",1,T.text_dim);
    fb_rrect(&FB,x+w-220,y+h-52,96,36,8,T.panel_hi,255);
    fb_text_c(&FB,x+w-172,y+h-42,"Annuler",1,T.text);
    fb_rrect(&FB,x+w-112,y+h-52,88,36,8,confirm_action==2?T.accent:RGB(210,70,70),255);
    fb_text_c(&FB,x+w-68,y+h-42,confirm_action==3?"Supprimer":(confirm_action==1?"Éteindre":"Redémarrer"),1,RGB(255,255,255));
}
static int confirm_click(void){
    if (!confirm_action) return 0;
    int w=460,h=180,x=FB.w/2-w/2,y=FB.h/2-h/2;
    if (mx>=x+w-220 && mx<x+w-124 && my>=y+h-52 && my<y+h-16) { confirm_action=0; return 1; }
    if (mx>=x+w-112 && mx<x+w-24 && my>=y+h-52 && my<y+h-16) {
        int a=confirm_action; confirm_action=0;
        if (a==3) {
            if (confirm_target_win>=0 && confirm_target_win<MAX_WIN && wins[confirm_target_win].used && wins[confirm_target_win].app==APP_FILES) {
                files_t *fs=wins[confirm_target_win].st;
                struct stat st; int isdir = stat(confirm_path,&st)==0 && S_ISDIR(st.st_mode);
                int ok = isdir ? (rmdir(confirm_path)==0) : (unlink(confirm_path)==0);
                files_refresh(fs); snprintf(fs->message,sizeof(fs->message), ok ? "Élément supprimé." : "Suppression impossible (dossier non vide ?). ");
            }
        } else power_action=a;
        return 1;
    }
    if (mx<x||mx>x+w||my<y||my>y+h) { confirm_action=0; return 1; }
    return 1;
}

static void ctx_clear(void){ ctx_open=0; ctx_count=0; ctx_kind=0; ctx_target=-1; }
static void ctx_add(const char *label,int action){ if(ctx_count<6){ snprintf(ctx_items[ctx_count],sizeof(ctx_items[0]),"%s",label); ctx_actions[ctx_count++]=action; } }
static void ctx_open_at(int x,int y,int kind,int target){
    ctx_clear(); ctx_x=x; ctx_y=y; ctx_kind=kind; ctx_target=target;
    if (kind==1) {
        ctx_add("Ouvrir le terminal", 101);
        ctx_add("Ouvrir les fichiers", 102);
        ctx_add("Parametres", 103);
        ctx_add("Notes", 104);
        ctx_add("A propos", 106);
        ctx_add("Actualiser", 105);
    } else if (kind==2) {
        ctx_add("Ouvrir", 201);
        ctx_add("Renommer", 206);
        ctx_add("Copier", 207);
        ctx_add("Coller", 208);
        ctx_add("Propriétés", 209);
        ctx_add("Nouveau document", 202);
        ctx_add("Nouveau dossier", 203);
        ctx_add("Supprimer", 204);
        ctx_add("Actualiser", 205);
    } else if (kind==3) {
        ctx_add("Fermer la fenetre", 301);
        ctx_add("Reduire", 302);
        ctx_add("Agrandir / restaurer", 303);
    }
    ctx_open = ctx_count > 0;
}
static void ctx_run_action(int action){
    if (action==101) win_open(APP_TERM);
    else if (action==102) win_open(APP_FILES);
    else if (action==103) win_open(APP_SETTINGS);
    else if (action==104) win_open(APP_EDITOR);
    else if (action==105) { wallpaper_render(); needs_redraw=1; }
    else if (action==106) win_open(APP_ABOUT);
    else if (action==201) { if (ctx_target>=0 && wins[ctx_target].used && wins[ctx_target].app==APP_FILES) files_open_selected(wins[ctx_target].st); }
    else if (action==202) { if (ctx_target>=0 && wins[ctx_target].used && wins[ctx_target].app==APP_FILES) files_new(wins[ctx_target].st,0); }
    else if (action==203) { if (ctx_target>=0 && wins[ctx_target].used && wins[ctx_target].app==APP_FILES) files_new(wins[ctx_target].st,1); }
    else if (action==204) {
        if (ctx_target>=0 && wins[ctx_target].used && wins[ctx_target].app==APP_FILES) {
            files_t *fs = wins[ctx_target].st;
            if (fs->sel>=0 && fs->sel<fs->n) {
                confirm_action=3; confirm_target_win=ctx_target;
                snprintf(confirm_path,sizeof(confirm_path),"%s/%s",fs->path,fs->names[fs->sel]);
                snprintf(confirm_label,sizeof(confirm_label),"Supprimer \"%s\" ?", fs->names[fs->sel]);
            }
        }
    }
    else if (action==206) {
        if (ctx_target>=0 && wins[ctx_target].used && wins[ctx_target].app==APP_FILES) {
            files_t *fs = wins[ctx_target].st;
            if (fs->sel>=0 && fs->sel<fs->n) prompt_begin(1, ctx_target, "Renommer", fs->names[fs->sel]);
        }
    }
    else if (action==207) {
        if (ctx_target>=0 && wins[ctx_target].used && wins[ctx_target].app==APP_FILES) {
            files_t *fs = wins[ctx_target].st;
            if (fs->sel>=0 && fs->sel<fs->n && !fs->isdir[fs->sel]) {
                snprintf(clipboard_path,sizeof(clipboard_path),"%s/%s",fs->path,fs->names[fs->sel]);
                clipboard_cut = 0;
                snprintf(fs->message,sizeof(fs->message),"Copié: %s",fs->names[fs->sel]);
            } else snprintf(fs->message,sizeof(fs->message),"Copie: sélectionnez un fichier.");
        }
    }
    else if (action==208) {
        if (ctx_target>=0 && wins[ctx_target].used && wins[ctx_target].app==APP_FILES) {
            files_t *fs = wins[ctx_target].st;
            if (clipboard_path[0]) {
                const char *base = strrchr(clipboard_path,'/'); base = base ? base+1 : clipboard_path;
                char dst[1600]; snprintf(dst,sizeof(dst),"%s/%s",fs->path,base);
                int ok = copy_file_simple(clipboard_path,dst);
                if (ok && clipboard_cut) { unlink(clipboard_path); clipboard_path[0]=0; clipboard_cut=0; }
                files_refresh(fs); snprintf(fs->message,sizeof(fs->message), ok ? "Collé." : "Collage impossible.");
            } else snprintf(fs->message,sizeof(fs->message),"Presse-papiers vide.");
        }
    }
    else if (action==209) {
        if (ctx_target>=0 && wins[ctx_target].used && wins[ctx_target].app==APP_FILES) {
            files_t *fs = wins[ctx_target].st;
            if (fs->sel>=0 && fs->sel<fs->n) {
                char path[1280]; struct stat st; snprintf(path,sizeof(path),"%s/%s",fs->path,fs->names[fs->sel]);
                if (stat(path,&st)==0) {
                    char date[64]; struct tm tmv; localtime_r(&st.st_mtime,&tmv); strftime(date,sizeof(date),"%d/%m/%Y %H:%M",&tmv);
                    snprintf(fs->message,sizeof(fs->message),"%s | %s | %ld octets | modifié %s",
                        fs->names[fs->sel], fs->isdir[fs->sel]?"dossier":"fichier", (long)st.st_size, date);
                } else snprintf(fs->message,sizeof(fs->message),"Propriétés indisponibles.");
            }
        }
    }
    else if (action==205) { if (ctx_target>=0 && wins[ctx_target].used && wins[ctx_target].app==APP_FILES) files_refresh(wins[ctx_target].st); }
    else if (action==301) { if (ctx_target>=0 && wins[ctx_target].used) win_close(&wins[ctx_target]); }
    else if (action==302) { if (ctx_target>=0 && wins[ctx_target].used) wins[ctx_target].state=2; }
    else if (action==303) {
        if (ctx_target>=0 && wins[ctx_target].used) {
            win_t *w=&wins[ctx_target];
            if (w->state == 1) { w->x = w->sx; w->y = w->sy; w->w = w->sw; w->h = w->sh; w->state = 0; }
            else { w->sx = w->x; w->sy = w->y; w->sw = w->w; w->sh = w->h;
                   w->x = 0; w->y = 0; w->w = FB.w; w->h = FB.h - TASKBAR_H; w->state = 1; }
        }
    }
}
static void draw_context_menu(void) {
    if (!ctx_open || ctx_count<=0) return;
    int w=220, h=ctx_count*34+10;
    if (ctx_x + w > FB.w) ctx_x = FB.w - w - 4;
    if (ctx_y + h > FB.h - TASKBAR_H) ctx_y = FB.h - TASKBAR_H - h - 4;
    fb_rrect(&FB, ctx_x+3, ctx_y+5, w, h, 10, RGB(0,0,0), 50);
    fb_rrect(&FB, ctx_x, ctx_y, w, h, 10, T.panel, 245);
    fb_rrect(&FB, ctx_x, ctx_y, w, h, 10, T.win_border, 255);
    fb_rrect(&FB, ctx_x+1, ctx_y+1, w-2, h-2, 9, T.panel, 245);
    for (int i=0;i<ctx_count;i++) {
        int iy = ctx_y + 5 + i*34;
        if (mx>=ctx_x+4 && mx<ctx_x+w-4 && my>=iy && my<iy+30) fb_rrect(&FB, ctx_x+4, iy, w-8, 30, 7, T.hover_bg, 255);
        fb_text(&FB, ctx_x+14, iy+9, ctx_items[i], 1, T.text);
    }
}
static int ctx_click(void) {
    if (!ctx_open) return 0;
    int w=220, h=ctx_count*34+10;
    if (mx>=ctx_x && mx<ctx_x+w && my>=ctx_y && my<ctx_y+h) {
        for (int i=0;i<ctx_count;i++) {
            int iy = ctx_y + 5 + i*34;
            if (my>=iy && my<iy+30) { int a=ctx_actions[i]; ctx_clear(); ctx_run_action(a); return 1; }
        }
        return 1;
    }
    ctx_clear();
    return 0;
}

#endif
