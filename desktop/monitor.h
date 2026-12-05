/* Read-only system metrics from Linux /proc, sampled at most once per second. */
#ifndef POWSCRATE_MONITOR_H
#define POWSCRATE_MONITOR_H
#include <dirent.h>
#include <time.h>
typedef struct { int pid; long rss_kib; char name[80]; } process_row_t;
typedef struct {
    time_t sampled;
    unsigned long long previous_total, previous_idle;
    long mem_total, mem_available;
    double uptime;
    int cpu_percent, count, available;
    process_row_t processes[256];
} monitor_t;
static void monitor_sample(monitor_t *m) {
    time_t now = time(NULL);
    if (m->sampled == now) return;
    m->sampled = now; m->count = 0;
    FILE *f = fopen("/proc/stat","r");
    unsigned long long u,n,s,idle,wait,irq,soft,steal;
    if (f) {
        if (fscanf(f,"cpu %llu %llu %llu %llu %llu %llu %llu %llu",&u,&n,&s,&idle,&wait,&irq,&soft,&steal) == 8) {
            unsigned long long total = u+n+s+idle+wait+irq+soft+steal;
            unsigned long long inactive = idle+wait;
            if (m->previous_total && total > m->previous_total) {
                unsigned long long delta = total-m->previous_total;
                unsigned long long rest = inactive-m->previous_idle;
                m->cpu_percent = rest <= delta ? (int)((delta-rest)*100/delta) : 0;
                m->available = 1;
            }
            m->previous_total = total; m->previous_idle = inactive;
        }
        fclose(f);
    }
    f = fopen("/proc/meminfo","r");
    if (f) {
        char line[256];
        while (fgets(line,sizeof(line),f)) {
            if (!strncmp(line,"MemTotal:",9)) sscanf(line,"%*s %ld",&m->mem_total);
            if (!strncmp(line,"MemAvailable:",13)) sscanf(line,"%*s %ld",&m->mem_available);
        }
        fclose(f);
    }
    f = fopen("/proc/uptime","r");
    if (f) { if (fscanf(f,"%lf",&m->uptime) != 1) m->uptime=0; fclose(f); }
    DIR *dir = opendir("/proc");
    if (!dir) return;
    struct dirent *entry;
    long page_kib = sysconf(_SC_PAGESIZE)/1024;
    while ((entry = readdir(dir))) {
        char *end; long pid = strtol(entry->d_name,&end,10);
        if (!entry->d_name[0] || *end || pid <= 0 || pid > 2147483647L) continue;
        process_row_t row = {.pid=(int)pid};
        char path[128]; snprintf(path,sizeof(path),"/proc/%d/comm",row.pid);
        f = fopen(path,"r"); if (!f) continue;
        if (!fgets(row.name,sizeof(row.name),f)) { fclose(f); continue; }
        fclose(f); row.name[strcspn(row.name,"\n")]=0;
        snprintf(path,sizeof(path),"/proc/%d/statm",row.pid);
        f = fopen(path,"r");
        if (f) { unsigned long pages; if (fscanf(f,"%*u %lu",&pages)==1) row.rss_kib=(long)pages*page_kib; fclose(f); }
        /* Garder les 256 processus les plus résidents, même sur un hôte chargé. */
        int at = m->count;
        if (at == 256) { if (row.rss_kib <= m->processes[255].rss_kib) continue; at=255; }
        else m->count++;
        while (at > 0 && m->processes[at-1].rss_kib < row.rss_kib) { m->processes[at]=m->processes[at-1]; at--; }
        m->processes[at]=row;
    }
    closedir(dir);
}
#endif
