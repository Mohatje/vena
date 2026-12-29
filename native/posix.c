#include "posix.h"
#include <dirent.h>
#include <pwd.h>
#include <sys/file.h>
#ifdef __APPLE__
#include <sys/event.h>
#include <copyfile.h>
#else
#include <sys/inotify.h>
#include <sys/syscall.h>
#include <linux/fs.h>
#endif

char *posix_path(const uint8_t *s,size_t n) {
    if (!n || n>=PATH_MAX || memchr(s,0,n)) {errno=n>=PATH_MAX?ENAMETOOLONG:EINVAL;return NULL;}
    char *result=malloc(n+1);
    if (!result) return NULL;
    memcpy(result,s,n);result[n]=0;
    return result;
}
size_t emit_string(const char *text,uint8_t *out,size_t cap) {
    if (!text || strlen(text)>cap) return 0;
    size_t n=strlen(text);
    memcpy(out,text,n);return n;
}
static const char *home_dir(void) {
    const char *home=getenv("HOME");
    if (home && home[0]=='/') return home;
    struct passwd *pw=getpwuid(getuid());
    return pw?pw->pw_dir:"/";
}
static int join_path(char *out,size_t cap,const char *base,const char *name) {
    int used=snprintf(out,cap,"%s%s%s",base,!strcmp(base,"/")?"":"/",name);
    return used>0 && (size_t)used<cap;
}
#ifndef __APPLE__
static int xdg_place(uint32_t what,char *out) {
    static const char *dirs[]={"","DESKTOP","DOWNLOAD","DOCUMENTS","PICTURES","MUSIC","VIDEOS"};
    if (!what || what>6) return 0;
    char config[PATH_MAX],line[PATH_MAX+96],prefix[64];
    const char *xdg=getenv("XDG_CONFIG_HOME");
    if (!join_path(config,sizeof(config),xdg&&*xdg=='/'?xdg:home_dir(),
        xdg&&*xdg=='/'?"user-dirs.dirs":".config/user-dirs.dirs")) return 0;
    FILE *f=fopen(config,"r");
    if (!f) return 0;
    snprintf(prefix,sizeof(prefix),"XDG_%s_DIR=\"",dirs[what]);
    int ok=0;
    while (fgets(line,sizeof(line),f)) {
        if (strncmp(line,prefix,strlen(prefix))) continue;
        char *value=line+strlen(prefix),*end=strrchr(value,'"');
        if (!end) break;
        *end=0;
        if (!strncmp(value,"$HOME/",6)) ok=join_path(out,PATH_MAX,home_dir(),value+6);
        else if (*value=='/' && strlen(value)<PATH_MAX) {strcpy(out,value);ok=1;}
        break;
    }
    fclose(f);return ok;
}
#endif
uint64_t harepath_path(uint32_t key,const uint8_t *s,size_t n,uint8_t *out,size_t cap) {
    static const char *names[]={"","Desktop","Downloads","Documents","Pictures","Music",
#ifdef __APPLE__
        "Movies","Library/Application Support"
#else
        "Videos",".config"
#endif
    };
    char buf[PATH_MAX];
    if (key==VP_ENV) {
        char *name=posix_path(s,n);
        size_t used=name?emit_string(getenv(name),out,cap):0;
        free(name);
        return used;
    }
    if (key==VP_HOME) return emit_string(home_dir(),out,cap);
    if (key<=VP_CONFIG) {
#ifndef __APPLE__
        const char *xdg=getenv("XDG_CONFIG_HOME");
        if (key==VP_CONFIG && xdg && *xdg=='/') return emit_string(xdg,out,cap);
        if (xdg_place(key,buf)) return emit_string(buf,out,cap);
#endif
        return join_path(buf,sizeof(buf),home_dir(),names[key])?emit_string(buf,out,cap):0;
    }
    if (!getcwd(buf,sizeof(buf))) return 0;
    if (key==VP_CWD) return emit_string(buf,out,cap);
    char *path=posix_path(s,n);
    if (!path) return 0;
    if (*path=='/') strcpy(buf,"/");
    char *cursor=NULL;
    for (char *p=strtok_r(path,"/",&cursor);p;p=strtok_r(NULL,"/",&cursor)) {
        if (!strcmp(p,".")) continue;
        if (!strcmp(p,"..")) {
            char *last=strrchr(buf,'/');
            if (last==buf) buf[1]=0;else if (last) *last=0;
            continue;
        }
        size_t used=strlen(buf);
        if (used+strlen(p)+2>sizeof(buf)) {free(path);return 0;}
        if (used>1) buf[used++]='/';
        strcpy(buf+used,p);
    }
    free(path);return emit_string(buf,out,cap);
}
uint64_t harepath_workspace_lock(const uint8_t *s,size_t n) {
    char *path=posix_path(s,n);
    if (!path) return 0;
    int fd=open(path,O_RDWR|O_CREAT|O_CLOEXEC|O_NOFOLLOW,0600);
    free(path);
    if (fd<0) return 0;
    struct stat st;
    if (fstat(fd,&st) || !S_ISREG(st.st_mode) || flock(fd,LOCK_EX|LOCK_NB)) {
        close(fd);return 0;
    }
    return (uint64_t)fd+1;
}
void harepath_workspace_unlock(uint64_t handle) {
    if (handle) close((int)(handle-1));
}

uint64_t harepath_error(uint32_t code,uint8_t *out,size_t cap) {
    return emit_string(strerror((int)code),out,cap);
}
uint32_t harepath_drives(void) {return 0;}
uint64_t harepath_local(uint64_t stamp) {
    time_t ts=(time_t)(stamp/1000000000);
    struct tm t;
    if (!localtime_r(&ts,&t)) return 0;
    return ((((uint64_t)(t.tm_year+1900)*100+(t.tm_mon+1))*100+t.tm_mday)*100+t.tm_hour)*100+t.tm_min;
}
static uint64_t stamp(const struct stat *st) {
#ifdef __APPLE__
    struct timespec ts=st->st_mtimespec;
#else
    struct timespec ts=st->st_mtim;
#endif
    return ts.tv_sec<0?0:(uint64_t)ts.tv_sec*1000000000+ts.tv_nsec;
}
static uint32_t flags_from(const struct stat *st) {
    return S_ISDIR(st->st_mode)?VF_DIR:S_ISREG(st->st_mode)?0:VF_LINK;
}
uint64_t harepath_dir_open(const uint8_t *s,size_t n,HarepathFileInfo *meta) {
    char *path=posix_path(s,n);
    DIR *d=path?opendir(path):NULL;
    if (!d) meta->error=errno;
    free(path);return (uintptr_t)d;
}
uint64_t harepath_dir_next(uint64_t ref,HarepathFileInfo *meta,uint8_t *out,size_t cap) {
    DIR *dir=(DIR*)(uintptr_t)ref;
    for (;;) {
        errno=0;
        struct dirent *entry=readdir(dir);
        if (!entry) {meta->error=errno;return 0;}
        const char *name=entry->d_name;
        if (!strcmp(name,".") || !strcmp(name,"..")) continue;
        struct stat st;
        if (fstatat(dirfd(dir),name,&st,AT_SYMLINK_NOFOLLOW)!=0) {
            if (errno==ENOENT) continue;
            meta->flags=VF_LINK;meta->bytes=0;meta->stamp=0;
        } else {
            meta->flags=flags_from(&st);
            if (!(st.st_mode&(S_IWUSR|S_IWGRP|S_IWOTH))) meta->flags|=VF_READONLY;
            if (S_ISLNK(st.st_mode)) {
                struct stat dest;
                if (!fstatat(dirfd(dir),name,&dest,0) && S_ISDIR(dest.st_mode)) meta->flags|=VF_DIR;
            }
#ifdef __APPLE__
            if (st.st_flags&UF_HIDDEN) meta->flags|=VF_HIDDEN;
#ifdef SF_DATALESS
            if (st.st_flags&SF_DATALESS) meta->flags|=VF_OFFLINE;
#endif
#endif
            meta->bytes=st.st_size;meta->stamp=stamp(&st);
        }
        if (*name=='.') meta->flags|=VF_HIDDEN;
        size_t size=emit_string(name,out,cap);
        if (!size) meta->error=ENAMETOOLONG;
        return size;
    }
}
void harepath_dir_close(uint64_t ref) {if (ref) closedir((DIR*)(uintptr_t)ref);}
uint32_t harepath_is_file(const uint8_t *s,size_t n) {
    char *path=posix_path(s,n);struct stat st;
    int yes=path && !stat(path,&st) && S_ISREG(st.st_mode);
    free(path);return yes;
}
uint64_t harepath_read_at(const uint8_t *s,size_t n,uint64_t offset,uint8_t *out,size_t cap,HarepathFileInfo *meta) {
    char *path=posix_path(s,n);
    int fd=path?open(path,O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK):-1;
    if (fd<0) meta->error=errno;
    free(path);
    if (fd<0) return 0;
    struct stat st;
    size_t done=0;
    if (fstat(fd,&st) || !S_ISREG(st.st_mode)) meta->error=ENOTSUP;
    else {meta->bytes=st.st_size;meta->stamp=stamp(&st);}
    if (!meta->error && (offset>meta->bytes || offset>INT64_MAX)) meta->error=EINVAL;
    if (!meta->error && offset && lseek(fd,(off_t)offset,SEEK_SET)<0) meta->error=errno;
    while (!meta->error && done<cap) {
        ssize_t got=read(fd,out+done,cap-done);
        if (got<0 && errno==EINTR) continue;
        if (got<0) meta->error=errno;
        if (got<=0) break;
        done+=got;
    }
    close(fd);return done;
}
uint64_t harepath_read(const uint8_t *s,size_t n,uint8_t *out,size_t cap,HarepathFileInfo *meta) {
    return harepath_read_at(s,n,0,out,cap,meta);
}
void harepath_identify(const uint8_t *s,size_t n,FileStatus *status) {
    char *path=posix_path(s,n);struct stat st;
    if (!path || lstat(path,&st)!=0) status->error=errno;
    else {
        status->volume=st.st_dev;status->serial=st.st_ino;
        status->modified=stamp(&st);status->bytes=st.st_size;status->flags=flags_from(&st);
#ifdef __APPLE__
        status->created=(uint64_t)st.st_birthtimespec.tv_sec*1000000000+st.st_birthtimespec.tv_nsec;
#endif
    }
    free(path);
}
uint32_t harepath_create(const uint8_t *s,size_t n,uint32_t folder) {
    char *path=posix_path(s,n);
    if (!path) return errno;
    int error=0;
    if (folder) {if (mkdir(path,0700)) error=errno;}
    else {
        int fd=open(path,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0666);
        if (fd<0 || close(fd)!=0) error=errno;
    }
    free(path);return error;
}
uint32_t rename_exclusive(const char *a,const char *b) {
#ifdef __APPLE__
    return renamex_np(a,b,RENAME_EXCL)?errno:0;
#else
    return syscall(SYS_renameat2,AT_FDCWD,a,AT_FDCWD,b,RENAME_NOREPLACE)?errno:0;
#endif
}
uint32_t harepath_move(const uint8_t *a,size_t na,const uint8_t *b,size_t nb) {
    char *from=posix_path(a,na),*to=posix_path(b,nb);
    uint32_t code=from&&to?rename_exclusive(from,to):EINVAL;
    free(from);free(to);return code;
}
uint32_t harepath_nested(const uint8_t *a,size_t na,const uint8_t *b,size_t nb) {
    char *from=posix_path(a,na),*to=posix_path(b,nb);
    char one[PATH_MAX],two[PATH_MAX];
    int ok=from&&to&&realpath(from,one)&&realpath(to,two);
    free(from);free(to);
    if (!ok) return 2;
    struct stat root,ancestor;
    if (stat(one,&root)) return 2;
    for (;;) {
        if (stat(two,&ancestor)) return 2;
        if (root.st_dev==ancestor.st_dev && root.st_ino==ancestor.st_ino) return 1;
        if (!strcmp(two,"/")) break;
        char *slash=strrchr(two,'/');
        if (!slash) return 2;
        if (slash==two) two[1]=0;else *slash=0;
    }
    return 0;
}

uint32_t harepath_copy(const uint8_t *a,size_t na,const uint8_t *b,size_t nb) {
    char *from=posix_path(a,na),*to=posix_path(b,nb);
    int src=-1,dst=-1,code=0;
    struct stat input,created,now;
    uint8_t *buffer=NULL;
    uint64_t copied=0;
    if (!from || !to) {code=EINVAL;goto finish;}
    if (harepath_stopped()) {code=ECANCELED;goto finish;}
    src=open(from,O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
    if (src<0 || fstat(src,&input)) {code=errno;goto finish;}
    if (!S_ISREG(input.st_mode)) {code=ENOTSUP;goto finish;}
    dst=open(to,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC|O_NOFOLLOW,input.st_mode&0777);
    if (dst<0) {code=errno;goto finish;}
    buffer=malloc(512*1024);
    if (!buffer) {code=ENOMEM;goto finish;}
    for (;;) {
        if (harepath_stopped()) {code=ECANCELED;break;}
        ssize_t got=read(src,buffer,512*1024);
        if (got<0 && errno==EINTR) continue;
        if (got<0) {code=errno;break;}
        if (!got) break;
        ssize_t sent=0;
        while (sent<got) {
            ssize_t n=write(dst,buffer+sent,(size_t)(got-sent));
            if (n<0 && errno==EINTR) continue;
            if (n<=0) {code=n<0?errno:EIO;goto finish;}
            sent+=n;
        }
        copied+=got;transfer_bytes(copied,input.st_size);
    }
    if (!code && copied!=(uint64_t)input.st_size) code=EIO;
#ifdef __APPLE__
    if (!code && fcopyfile(src,dst,NULL,COPYFILE_XATTR)) code=errno;
    struct timespec times[2]={input.st_atimespec,input.st_mtimespec};
#else
    struct timespec times[2]={input.st_atim,input.st_mtim};
#endif
    if (!code) (void)futimens(dst,times);
    if (!code && fsync(dst)) code=errno;
finish:
    if (src>=0) close(src);
    if (dst>=0) {
        if (code && !fstat(dst,&created) && !lstat(to,&now) &&
            now.st_dev==created.st_dev && now.st_ino==created.st_ino) (void)unlink(to);
        if (close(dst) && !code) code=errno;
    }
    free(buffer);free(from);free(to);return code;
}

typedef struct { int events,fd; } Watch;
uint64_t harepath_watch_tree(const uint8_t *s,size_t n,FileStatus *before) {
    (void)s;(void)n;(void)before;
    return 0;
}
uint64_t harepath_watch(const uint8_t *s,size_t n) {
    char *path=posix_path(s,n);
    if (!path) return 0;
    Watch *w=malloc(sizeof(*w));
    if (!w) {free(path);return 0;}
#ifdef __APPLE__
    w->events=kqueue();
    w->fd=open(path,O_EVTONLY|O_CLOEXEC);
    if (w->events>=0 && w->fd>=0) {
        fcntl(w->events,F_SETFD,FD_CLOEXEC);
        struct kevent e;
        EV_SET(&e,w->fd,EVFILT_VNODE,EV_ADD|EV_CLEAR,NOTE_WRITE|NOTE_RENAME|NOTE_DELETE|NOTE_ATTRIB,0,NULL);
        if (kevent(w->events,&e,1,NULL,0,NULL)<0) {close(w->events);w->events=-1;}
    }
#else
    w->events=inotify_init1(IN_NONBLOCK|IN_CLOEXEC);
    w->fd=w->events<0?-1:inotify_add_watch(w->events,path,IN_CREATE|IN_DELETE|IN_ATTRIB|IN_CLOSE_WRITE|
        IN_MOVED_FROM|IN_MOVED_TO|IN_DELETE_SELF|IN_MOVE_SELF);
#endif
    free(path);
    if (w->events<0 || w->fd<0) {
        if (w->events>=0) close(w->events);
#ifdef __APPLE__
        if (w->fd>=0) close(w->fd);
#endif
        free(w);return 0;
    }
    return (uintptr_t)w;
}
int32_t harepath_watch_descriptor(uint64_t ref) {
    Watch *w=(Watch*)(uintptr_t)ref;
    return w?w->events:-1;
}
uint32_t harepath_changed(uint64_t ref) {
    Watch *w=(Watch*)(uintptr_t)ref;
#ifdef __APPLE__
    struct kevent e;struct timespec zero={0};
    int n=kevent(w->events,NULL,0,&e,1,&zero);
    if (n<0 || (n && (e.fflags&(NOTE_DELETE|NOTE_RENAME)))) return 2;
    return n>0;
#else
    char buf[8192];
    int changed=0;
    for (int i=0;i<16;++i) {
        ssize_t n=read(w->events,buf,sizeof(buf));
        if (n<0 && (errno==EAGAIN || errno==EINTR)) break;
        if (n<=0) return 2;
        // A watch follows the inode if its directory moves. Reopen by
        // name so later edits to a replacement at this path are visible.
        for (size_t pos=0;pos+sizeof(struct inotify_event)<=(size_t)n;) {
            struct inotify_event event;
            memcpy(&event,buf+pos,sizeof(event));
            if (event.mask&(IN_DELETE_SELF|IN_MOVE_SELF|IN_IGNORED|IN_UNMOUNT)) return 2;
            pos+=sizeof(event)+event.len;
        }
        changed=1;
    }
    return changed;
#endif
}
void harepath_unwatch(uint64_t ref) {
    Watch *w=(Watch*)(uintptr_t)ref;
    if (!w) return;
    close(w->events);
#ifdef __APPLE__
    close(w->fd);
#endif
    free(w);
}

void harepath_software(uint32_t enable) {(void)enable;}
uint32_t harepath_caption(int32_t left,int32_t right,int32_t logo,int32_t height,int32_t button,uint32_t zoom) {
    (void)left;(void)right;(void)logo;(void)height;(void)button;(void)zoom;
    return 0;
}
uint32_t harepath_win_e(uint32_t action) {return action==0?0:ENOSYS;}
#ifndef __APPLE__
uint64_t harepath_mac_bar(uint32_t state,uint32_t zoom) {(void)state;(void)zoom;return 0;}
uint32_t harepath_disk_settings(void) {return ENOTSUP;}
#endif
uint64_t harepath_client_span(uint32_t zoom) {(void)zoom;return 0;}
void harepath_window_action(uint32_t action) {(void)action;}
#ifndef __APPLE__
uint64_t harepath_context(const uint8_t *s,size_t n,const uint8_t *labels,size_t length,
                      uint32_t flags,int32_t x,int32_t y) {
    (void)s;(void)n;(void)labels;(void)length;(void)flags;(void)x;(void)y;
    return (uint64_t)ENOTSUP<<32;
}
#endif

// The portable scaled decoder lives in Blood. A zero result selects it.
uint32_t harepath_reduce(const uint8_t *data,size_t len,uint32_t sw,uint32_t sh,
                   uint32_t w,uint32_t h,uint8_t *out,size_t cap) {
    (void)data;(void)len;(void)sw;(void)sh;(void)w;(void)h;(void)out;(void)cap;
    return 0;
}

uint32_t harepath_file_icon(const uint8_t *s,size_t n,uint32_t edge,uint8_t *out,size_t cap) {
    (void)s;(void)n;(void)edge;(void)out;(void)cap;return 0;
}
