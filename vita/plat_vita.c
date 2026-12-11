#include <psp2/io/dirent.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>

#include <stdlib.h>
#include <string.h>

#include "plat.h"

struct PlatDir    { SceUID fd; };
struct PlatMutex  { SceUID sema; };
struct PlatThread { SceUID id; void (*fn)(void); };

PlatDir *plat_dir_open(const char *path)
{
    PlatDir *d;
    SceUID fd = sceIoDopen(path);
    if (fd < 0) return NULL;
    d = (PlatDir *)malloc(sizeof(*d));
    if (!d) { sceIoDclose(fd); return NULL; }
    d->fd = fd;
    return d;
}

int plat_dir_next(PlatDir *d, PlatEntry *out)
{
    SceIoDirent de;
    memset(&de, 0, sizeof(de));
    if (sceIoDread(d->fd, &de) <= 0) return 0;
    strncpy(out->name, de.d_name, sizeof(out->name) - 1);
    out->name[sizeof(out->name) - 1] = '\0';
    out->is_dir = SCE_S_ISDIR(de.d_stat.st_mode);
    return 1;
}

void plat_dir_close(PlatDir *d)
{
    sceIoDclose(d->fd);
    free(d);
}

int plat_stat(const char *path, unsigned int *size, unsigned int *mtime)
{
    SceIoStat st;
    memset(&st, 0, sizeof(st));
    if (sceIoGetstat(path, &st) < 0) return -1;
    if (size) *size = (unsigned int)st.st_size;
    if (mtime)
        *mtime = ((unsigned int)st.st_mtime.year << 26) ^
                 ((unsigned int)st.st_mtime.month << 22) ^
                 ((unsigned int)st.st_mtime.day << 17) ^
                 ((unsigned int)st.st_mtime.hour << 12) ^
                 ((unsigned int)st.st_mtime.minute << 6) ^
                 (unsigned int)st.st_mtime.second;
    return 0;
}

void plat_mkdir(const char *path)
{
    sceIoMkdir(path, 0777);
}

unsigned long long plat_time_us(void)
{
    return sceKernelGetProcessTimeWide();
}

void plat_sleep_us(unsigned int us)
{
    sceKernelDelayThread(us);
}

PlatMutex *plat_mutex_create(void)
{
    PlatMutex *m = (PlatMutex *)malloc(sizeof(*m));
    if (!m) return NULL;
    m->sema = sceKernelCreateSema("2tuff_lock", 0, 1, 1, NULL);
    if (m->sema < 0) { free(m); return NULL; }
    return m;
}

void plat_mutex_destroy(PlatMutex *m)
{
    sceKernelDeleteSema(m->sema);
    free(m);
}

void plat_mutex_lock(PlatMutex *m)   { sceKernelWaitSema(m->sema, 1, NULL); }
void plat_mutex_unlock(PlatMutex *m) { sceKernelSignalSema(m->sema, 1); }

static int thread_entry(SceSize args, void *argp)
{
    PlatThread *t = *(PlatThread **)argp;
    (void)args;
    t->fn();
    return sceKernelExitThread(0);
}

PlatThread *plat_thread_start(const char *name, void (*fn)(void))
{
    PlatThread *t = (PlatThread *)malloc(sizeof(*t));
    if (!t) return NULL;
    t->fn = fn;
    t->id = sceKernelCreateThread(name, thread_entry, 64, 0x20000, 0,
                                  SCE_KERNEL_CPU_MASK_USER_1, NULL);
    if (t->id < 0) { free(t); return NULL; }
    if (sceKernelStartThread(t->id, sizeof(t), &t) < 0) {
        sceKernelDeleteThread(t->id);
        free(t);
        return NULL;
    }
    return t;
}

void plat_thread_join(PlatThread *t)
{
    sceKernelWaitThreadEnd(t->id, NULL, NULL);
    sceKernelDeleteThread(t->id);
    free(t);
}
