#ifndef PLAT_H
#define PLAT_H

typedef struct {
    char name[256];
    int  is_dir;
} PlatEntry;

typedef struct PlatDir    PlatDir;
typedef struct PlatMutex  PlatMutex;
typedef struct PlatThread PlatThread;

PlatDir *plat_dir_open(const char *path);
int      plat_dir_next(PlatDir *d, PlatEntry *out);
void     plat_dir_close(PlatDir *d);

int  plat_stat(const char *path, unsigned int *size, unsigned int *mtime);
void plat_mkdir(const char *path);

unsigned long long plat_time_us(void);
void               plat_sleep_us(unsigned int us);

PlatMutex *plat_mutex_create(void);
void       plat_mutex_destroy(PlatMutex *m);
void       plat_mutex_lock(PlatMutex *m);
void       plat_mutex_unlock(PlatMutex *m);

PlatThread *plat_thread_start(const char *name, void (*fn)(void));
void        plat_thread_join(PlatThread *t);

#endif
