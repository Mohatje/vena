#include "posix.h"
#include <spawn.h>
#include <pthread.h>
#include <signal.h>
#include <sys/wait.h>

extern char **environ;
static void *reap(void *arg) {
    pid_t pid=(pid_t)(intptr_t)arg;
    while (waitpid(pid,NULL,0)<0 && errno==EINTR) {}
    return NULL;
}
static void reap_async(pid_t pid) {
    pthread_t thread;
    if (!pthread_create(&thread,NULL,reap,(void*)(intptr_t)pid)) pthread_detach(thread);
}

// Resolve an absolute executable before changing the child's working
// directory. Never run a terminal binary found via a relative PATH entry.
static int find_terminal(const char *paths,char *exe,size_t length) {
    static const char *names[]={"xdg-terminal-exec","x-terminal-emulator","kgx","gnome-terminal",
        "konsole","xfce4-terminal","foot","kitty","alacritty","xterm",NULL};
    for (size_t i=0;names[i];i++) {
        for (const char *base=paths;*base;) {
            size_t len=strcspn(base,":");
            if (*base=='/' && len+1+strlen(names[i])<length) {
                snprintf(exe,length,"%.*s/%s",(int)len,base,names[i]);
                if (!access(exe,X_OK)) return 0;
            }
            base+=len;
            if (*base) base++;
        }
    }
    return ENOENT;
}

uint32_t harepath_terminal(const uint8_t *s,size_t n) {
    char *dir=posix_path(s,n);
    if (!dir) return errno;
    if (*dir!='/') {free(dir);return EINVAL;}
    const char *paths=getenv("PATH");
    char exe[PATH_MAX];
    int err=find_terminal(paths?paths:"/usr/bin:/bin",exe,sizeof(exe));
    posix_spawn_file_actions_t actions;
    if (!err && !(err=posix_spawn_file_actions_init(&actions))) {
        err=posix_spawn_file_actions_addchdir_np(&actions,dir);
        if (!err) {
            pid_t pid;
            char *args[]={exe,NULL};
            err=posix_spawn(&pid,exe,&actions,NULL,args,environ);
            if (!err) reap_async(pid);
        }
        posix_spawn_file_actions_destroy(&actions);
    }
    free(dir);
    return err;
}

uint32_t harepath_launch(const uint8_t *s,size_t n) {
    char *path=posix_path(s,n);
    if (!path) return errno;
    if (*path!='/') {free(path);return EINVAL;}
    pid_t pid;
    char *args[]={"xdg-open",path,NULL};
    int err=posix_spawnp(&pid,args[0],NULL,NULL,args,environ);
    free(path);
    if (!err) reap_async(pid);
    return err;
}
uint32_t harepath_dark(void) {
    const char *theme=getenv("GTK_THEME");
    if (theme) return strcasestr(theme,"dark")!=NULL;
    if (getenv("DBUS_SESSION_BUS_ADDRESS") && access("/usr/bin/gsettings",X_OK)==0) {
        // Fixed command, no paths or application data are interpolated.
        FILE *pipe=popen("/usr/bin/gsettings get org.gnome.desktop.interface color-scheme 2>/dev/null","r");
        if (pipe) {
            char line[128]={0};
            int dark=fgets(line,sizeof(line),pipe) && strstr(line,"dark");
            pclose(pipe);return dark;
        }
    }
    return 1;
}

// The home trash follows the freedesktop Trash specification. A reserved
// .trashinfo precedes the exclusive rename. A cross-filesystem rename fails
// safely and never triggers unlink of a source file.
static int directory(const char *path,int private) {
    struct stat st;
    if (mkdir(path,0700) && errno!=EEXIST) return errno;
    if (lstat(path,&st)) return errno;
    if (!S_ISDIR(st.st_mode)) return ENOTDIR;
    if (private && (st.st_uid!=getuid() || (st.st_mode&0022))) return EPERM;
    return 0;
}
static int trash_root(char *base) {
    const char *data=getenv("XDG_DATA_HOME");
    const char *home=getenv("HOME");
    if (data && *data=='/') {
        if (snprintf(base,PATH_MAX,"%s",data)>=PATH_MAX) return ENAMETOOLONG;
    } else {
        if (!home || home[0]!='/') return ENOENT;
        if (snprintf(base,PATH_MAX,"%s/.local",home)>=PATH_MAX-16) return ENAMETOOLONG;
        int e=directory(base,0);if (e) return e;
        strcat(base,"/share");
    }
    if (strlen(base)>PATH_MAX-48) return ENAMETOOLONG;
    int e=directory(base,0);if (e) return e;
    strcat(base,"/Trash");
    if ((e=directory(base,1))) return e;
    char dir[PATH_MAX];
    snprintf(dir,sizeof(dir),"%s/info",base);if ((e=directory(dir,1))) return e;
    snprintf(dir,sizeof(dir),"%s/files",base);return directory(dir,1);
}
static void uri_write(FILE *f,const uint8_t *s,size_t n) {
    for (size_t i=0;i<n;++i) {
        int c=s[i];
        if ((c>='a'&&c<='z') || (c>='A'&&c<='Z') || (c>='0'&&c<='9') || strchr("-._~/",c)) fputc(c,f);
        else fprintf(f,"%%%02X",c);
    }
}
static int trash_paths(char *info,char *dest,const char *name) {
    char base[PATH_MAX];
    int e=trash_root(base);
    if (e) return e;
    if (snprintf(info,PATH_MAX,"%s/info/%s.trashinfo",base,name)>=PATH_MAX ||
        snprintf(dest,PATH_MAX,"%s/files/%s",base,name)>=PATH_MAX) return ENAMETOOLONG;
    return 0;
}
uint64_t harepath_trash(const uint8_t *s,size_t n,uint8_t *out,size_t cap,HarepathFileInfo *meta) {
    char *path=posix_path(s,n),info[PATH_MAX],dest[PATH_MAX],name[96];
    if (!path || *path!='/' || !path[1]) {free(path);meta->error=EINVAL;return 0;}
    struct timespec now;clock_gettime(CLOCK_REALTIME,&now);
    snprintf(name,sizeof(name),"harepath-%ld-%ld-%ld",(long)now.tv_sec,now.tv_nsec,(long)getpid());
    int error=trash_paths(info,dest,name);
    if (!error && strlen(name)>cap) error=ENAMETOOLONG;
    if (!error) {
        int fd=open(info,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);
        if (fd<0) error=errno;
        else {
            FILE *file=fdopen(fd,"w");
            if (!file) {error=errno;close(fd);}
            else {
                struct tm local;localtime_r(&now.tv_sec,&local);
                char timebuf[48];strftime(timebuf,sizeof(timebuf),"%Y-%m-%dT%H:%M:%S",&local);
                fputs("[Trash Info]\nPath=",file);uri_write(file,s,n);
                fprintf(file,"\nDeletionDate=%s\n",timebuf);
                if (ferror(file) || fflush(file) || fsync(fd)) error=EIO;
                if (fclose(file)) error=EIO;
            }
            if (!error) error=rename_exclusive(path,dest);
            if (error) unlink(info);
        }
    }
    free(path);meta->error=error;
    return error?0:emit_string(name,out,cap);
}
uint32_t harepath_restore(const uint8_t *s,size_t n,const uint8_t *token,size_t size) {
    char *path=posix_path(s,n),*name=posix_path(token,size);
    char info[PATH_MAX],from[PATH_MAX];
    int e=(!path || !name || strncmp(name,"harepath-",sizeof("harepath-")-1) || strchr(name,'/'))?EINVAL:trash_paths(info,from,name);
    if (!e) e=rename_exclusive(from,path);
    if (!e) (void)unlink(info);
    free(name);free(path);return e;
}

// wl-clipboard / xclip handles ownership after this call returns. Both are
// optional. With no display or helper, file copy and cut still work in-process.
#define LIMIT (64u<<20)
static struct { uint8_t *local,*loaded;size_t len,size;int cut,external;uint64_t stamp; } clip;
static int exchange(int writing,FILE *file) {
    int wayland=getenv("WAYLAND_DISPLAY")!=NULL;
    if (!wayland && !getenv("DISPLAY")) return 0;
    char *copy[]={"wl-copy","--type","text/uri-list",NULL};
    char *paste[]={"wl-paste","--no-newline","--type","text/uri-list",NULL};
    char *xclip[]={"xclip","-selection","clipboard","-target","text/uri-list",writing?"-in":"-out",NULL};
    char **args=wayland?(writing?copy:paste):xclip;
    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions)) return 0;
    posix_spawn_file_actions_adddup2(&actions,fileno(file),writing?STDIN_FILENO:STDOUT_FILENO);
    posix_spawn_file_actions_addopen(&actions,STDERR_FILENO,"/dev/null",O_WRONLY,0);
    pid_t pid;
    int err=posix_spawnp(&pid,args[0],&actions,NULL,args,environ);
    posix_spawn_file_actions_destroy(&actions);
    if (err) return 0;
    int status=0;
    for (int i=0;i<80;i++) {
        pid_t ended=waitpid(pid,&status,WNOHANG);
        if (ended==pid) return WIFEXITED(status) && WEXITSTATUS(status)==0;
        if (ended<0 && errno!=EINTR) return 0;
        usleep(5000);
    }
    kill(pid,SIGKILL);waitpid(pid,&status,0);return 0;
}
uint64_t harepath_clip_set(const uint8_t *s,size_t n,uint32_t cut) {
    if (!n || n>LIMIT) return 0;
    uint8_t *paths=malloc(n);
    if (!paths) return 0;
    memcpy(paths,s,n);free(clip.local);clip.local=paths;clip.len=n;clip.cut=cut;clip.external=0;
    FILE *f=tmpfile();
    if (f) {
        size_t start=0;
        for (size_t i=0;i<=n;++i) {
            if (i<n && s[i]) continue;
            fputs("file://",f);uri_write(f,s+start,i-start);fputs("\r\n",f);start=i+1;
        }
        rewind(f);clip.external=exchange(1,f);fclose(f);
    }
    ++clip.stamp;
    return clip.external?clip.stamp:UINT64_MAX;
}
static int hex(int c) {
    if (c>='0'&&c<='9') return c-'0';
    if (c>='a'&&c<='f') return c-'a'+10;
    if (c>='A'&&c<='F') return c-'A'+10;
    return -1;
}
static void read_uri_file(FILE *file) {
    if (fseek(file,0,SEEK_END)) return;
    long size=ftell(file);
    if (size<=0 || size>LIMIT) return;
    clip.loaded=malloc(size);
    if (!clip.loaded) return;
    rewind(file);
    char line[PATH_MAX*3+80];
    while (fgets(line,sizeof(line),file)) {
        if (strncmp(line,"file:///",8)) continue;
        size_t end=strcspn(line,"\r\n");
        if (!line[end] && !feof(file)) {clip.size=0;break;}
        size_t before=clip.size;
        if (clip.size) clip.loaded[clip.size++]=0;
        for (size_t i=7;i<end;++i) {
            int c=(unsigned char)line[i];
            if (c=='%') {
                if (i+2>=end || hex(line[i+1])<0 || hex(line[i+2])<0) {clip.size=before;break;}
                c=hex(line[i+1])*16+hex(line[i+2]);i+=2;
            }
            if (!c) {clip.size=before;break;}
            clip.loaded[clip.size++]=c;
        }
    }
}
uint64_t harepath_payload(uint32_t dropped,HarepathFileInfo *meta) {
    if (dropped) return 0;
    free(clip.loaded);clip.loaded=NULL;clip.size=0;
    if (clip.local && !clip.external) {
        clip.loaded=malloc(clip.len);
        if (clip.loaded) {memcpy(clip.loaded,clip.local,clip.len);clip.size=clip.len;}
    } else {
        FILE *f=tmpfile();
        if (f) {if (exchange(0,f)) read_uri_file(f);fclose(f);}
    }
    if (clip.local && clip.size==clip.len && !memcmp(clip.loaded,clip.local,clip.len)) {
        meta->flags=clip.cut;meta->stamp=clip.stamp;
    }
    return clip.size;
}
uint64_t harepath_take(uint32_t dropped,uint8_t *out,size_t cap) {
    if (dropped || cap<clip.size) return 0;
    size_t n=clip.size;
    if (n) memcpy(out,clip.loaded,n);
    free(clip.loaded);clip.loaded=NULL;clip.size=0;
    return n;
}
void harepath_clip_finish(uint64_t seq) {
    if (seq==clip.stamp) {free(clip.local);clip.local=NULL;clip.cut=0;clip.len=0;}
}
uint32_t harepath_attach(uint64_t host) {(void)host;return 0;}
void harepath_detach(void) {free(clip.local);free(clip.loaded);memset(&clip,0,sizeof(clip));}
uint32_t harepath_menu(const uint8_t *s,size_t n) {(void)s;(void)n;return ENOTSUP;}
uint32_t harepath_drag(const uint8_t *s,size_t n) {(void)s;(void)n;return ENOTSUP;}
