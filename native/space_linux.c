#include "bridge.h"
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <time.h>
#include <unistd.h>

// A network filesystem may block indefinitely in statvfs. Never wait for
// it on the window thread or occupy Harepath's navigation workers. These probes
// own their paths and have no reference to the window or the Blood runtime.
typedef struct {
    uint64_t id;
    char path[PATH_MAX];
    HarepathSpace space;
    time_t checked;
    int busy;
} Probe;

static Probe cache[64];
static unsigned running;
static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;

static HarepathSpace measure(const Probe *p) {
    HarepathSpace space={0};
    // O_PATH avoids triggering a dormant automount after a disconnect.
    // Check the mount ID before reporting space on a replacement volume.
    int fd=open(p->path,O_PATH|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    if (fd<0) return space;
    struct statx st;
    struct statvfs fs;
    if (!statx(fd,"",AT_EMPTY_PATH|AT_NO_AUTOMOUNT,STATX_MNT_ID,&st) &&
        (st.stx_mask&STATX_MNT_ID) && st.stx_mnt_id==p->id &&
        !fstatvfs(fd,&fs) && fs.f_frsize && fs.f_blocks<=UINT64_MAX/fs.f_frsize &&
        fs.f_bavail<=fs.f_blocks) {
        space.total=fs.f_blocks*fs.f_frsize;
        space.available=fs.f_bavail*fs.f_frsize;
    }
    close(fd);
    return space;
}

static void *probe_space(void *arg) {
    Probe *p=arg;
    HarepathSpace space=measure(p);
    pthread_mutex_lock(&lock);
    p->space=space;
    p->busy=0;
    running--;
    pthread_mutex_unlock(&lock);
    return NULL;
}

void harepath_space(const uint8_t *path,size_t n,uint64_t id,HarepathSpace *out) {
    *out=(HarepathSpace){0};
    if (!n || n>=PATH_MAX || !id) return;
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC,&now)) return;
    pthread_mutex_lock(&lock);
    Probe *slot=NULL;
    for (size_t i=0;i<sizeof(cache)/sizeof(*cache);i++) {
        Probe *p=&cache[i];
        if (p->id==id && strlen(p->path)==n && !memcmp(path,p->path,n)) {
            *out=p->space;
            if (p->busy || now.tv_sec-p->checked<60) goto done;
            slot=p;
            break;
        }
        // A large mount table must not make probes evict each other every frame.
        if (!p->busy && (!p->id || now.tv_sec-p->checked>=60) &&
            (!slot || p->checked<slot->checked)) slot=p;
    }
    if (slot && running<4) {
        pthread_t thread;
        slot->id=id;
        memcpy(slot->path,path,n);
        slot->path[n]=0;
        slot->space=*out;
        if (!pthread_create(&thread,NULL,probe_space,slot)) {
            slot->busy=1;
            slot->checked=now.tv_sec;
            running++;
            pthread_detach(thread);
        }
    }
done:
    pthread_mutex_unlock(&lock);
}
