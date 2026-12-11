#define _DEFAULT_SOURCE
#include <dirent.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "plat.h"

struct PlatDir    { DIR *d; char path[1024]; };
struct PlatMutex  { pthread_mutex_t m; };
struct PlatThread { pthread_t id; void (*fn)(void); };

PlatDir *plat_dir_open(const char *path)
{
    PlatDir *d;
    DIR *h = opendir(path);
    if (!h) return NULL;
    d = (PlatDir *)calloc(1, sizeof(*d));
    d->d = h;
    snprintf(d->path, sizeof(d->path), "%s", path);
    return d;
}

int plat_dir_next(PlatDir *d, PlatEntry *out)
{
    struct dirent *e = readdir(d->d);
    struct stat st;
    char full[1400];
    if (!e) return 0;
    snprintf(out->name, sizeof(out->name), "%s", e->d_name);
    snprintf(full, sizeof(full), "%s/%s", d->path, e->d_name);
    out->is_dir = stat(full, &st) == 0 && S_ISDIR(st.st_mode);
    return 1;
}

void plat_dir_close(PlatDir *d) { closedir(d->d); free(d); }

int plat_stat(const char *path, unsigned int *size, unsigned int *mtime)
{
    struct stat st;
    if (stat(path, &st) != 0) return -1;
    if (size)  *size  = (unsigned int)st.st_size;
    if (mtime) *mtime = (unsigned int)st.st_mtime;
    return 0;
}

void plat_mkdir(const char *path) { mkdir(path, 0777); }

unsigned long long plat_time_us(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (unsigned long long)t.tv_sec * 1000000ull + (unsigned long long)t.tv_nsec / 1000ull;
}

void plat_sleep_us(unsigned int us) { usleep(us); }

PlatMutex *plat_mutex_create(void)
{
    PlatMutex *m = (PlatMutex *)malloc(sizeof(*m));
    pthread_mutex_init(&m->m, NULL);
    return m;
}
void plat_mutex_destroy(PlatMutex *m) { pthread_mutex_destroy(&m->m); free(m); }
void plat_mutex_lock(PlatMutex *m)    { pthread_mutex_lock(&m->m); }
void plat_mutex_unlock(PlatMutex *m)  { pthread_mutex_unlock(&m->m); }

static void *entry(void *p) { ((PlatThread *)p)->fn(); return NULL; }

PlatThread *plat_thread_start(const char *name, void (*fn)(void))
{
    PlatThread *t = (PlatThread *)malloc(sizeof(*t));
    (void)name;
    t->fn = fn;
    if (pthread_create(&t->id, NULL, entry, t) != 0) { free(t); return NULL; }
    return t;
}

void plat_thread_join(PlatThread *t) { pthread_join(t->id, NULL); free(t); }
