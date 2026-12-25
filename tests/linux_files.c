// Run only in a disposable Linux test environment. All file paths, including
// the home trash, are redirected to a fresh private directory.
#include "../native/posix.h"
#include <assert.h>

void vena_start(void);
void vena_cancel(void);
uint32_t vena_create(const uint8_t*,size_t,uint32_t);
uint32_t vena_copy(const uint8_t*,size_t,const uint8_t*,size_t);
uint32_t vena_move(const uint8_t*,size_t,const uint8_t*,size_t);
uint32_t vena_nested(const uint8_t*,size_t,const uint8_t*,size_t);
uint64_t vena_trash(const uint8_t*,size_t,uint8_t*,size_t,VenaFileInfo*);
uint32_t vena_restore(const uint8_t*,size_t,const uint8_t*,size_t);
uint64_t vena_read(const uint8_t*,size_t,uint8_t*,size_t,VenaFileInfo*);
uint64_t vena_watch(const uint8_t*,size_t);
uint32_t vena_changed(uint64_t);
void vena_unwatch(uint64_t);
uint64_t vena_clip_set(const uint8_t*,size_t,uint32_t);
uint64_t vena_payload(uint32_t,VenaFileInfo*);
uint64_t vena_take(uint32_t,uint8_t*,size_t);
void vena_detach(void);
#define P(x) (const uint8_t*)(x),strlen(x)
int main(void) {
    char dir[]="/tmp/vena-io-XXXXXX";
    assert(mkdtemp(dir));
    assert(!setenv("HOME",dir,1) && !setenv("XDG_DATA_HOME",dir,1));
    const char *test=getenv("VENA_TEST_DISPLAY");
    int x11=test && !strcmp(test,"isolated") && getenv("DISPLAY");
    int wayland=test && !strcmp(test,"isolated-wayland") && getenv("WAYLAND_DISPLAY");
    int isolated=x11 || wayland;
    if (!x11) unsetenv("DISPLAY");
    if (!wayland) unsetenv("WAYLAND_DISPLAY");
    char a[PATH_MAX],b[PATH_MAX],child[PATH_MAX],link[PATH_MAX];
    snprintf(a,sizeof(a),"%s/L’été.txt",dir);snprintf(b,sizeof(b),"%s/to.txt",dir);
    snprintf(child,sizeof(child),"%s/sub",dir);snprintf(link,sizeof(link),"%s/shortcut",dir);
    uint64_t watch=vena_watch(P(dir));assert(watch);
    assert(!vena_create(P(child),1));
    assert(vena_changed(watch)==1);
    vena_unwatch(watch);
    assert(!symlink(child,link));
    assert(vena_nested(P(dir),P(link))==1 && vena_nested(P(link),P(dir))==0);
    assert(!vena_create(P(a),0) && vena_create(P(a),0)==EEXIST);
    FILE *f=fopen(a,"w");assert(f);assert(fputs("data",f)>0);assert(!fclose(f));
    vena_start();
    assert(!vena_copy(P(a),P(b)));
    assert(vena_copy(P(a),P(b))==EEXIST && vena_move(P(a),P(b))==EEXIST);
    uint8_t data[4096],token[4096];VenaFileInfo info={0};
    assert(vena_read(P(b),data,sizeof(data),&info)==4 && !memcmp(data,"data",4));
    uint64_t n=vena_trash(P(a),token,sizeof(token),&info);
    assert(n && !info.error && access(a,F_OK)!=0);
    assert(!vena_move(P(b),P(a)));
    assert(vena_restore(P(a),token,n)==EEXIST);
    assert(!vena_move(P(a),P(b)));
    assert(!vena_restore(P(a),token,n));
    assert(!access(a,F_OK));
    uint64_t stamp=vena_clip_set(P(a),1);
    assert(stamp && (!isolated || stamp!=UINT64_MAX));
    assert(vena_payload(0,&info)==strlen(a) && info.flags==1);
    assert(vena_take(0,data,sizeof(data))==strlen(a) && !memcmp(data,a,strlen(a)));
    if (getenv("VENA_TEST_SMALL_VOLUME")) {
        // Only the disposable test VM mounts this scratch tmpfs.
        char small[]="/mnt/full/vena-XXXXXX";
        assert(mkdtemp(small));
        char remote[PATH_MAX];
        snprintf(remote,sizeof(remote),"%s/to.txt",small);
        assert(vena_move(P(a),P(remote))==EXDEV && access(a,F_OK)==0);
        f=fopen(a,"w");assert(f);
        assert(!ftruncate(fileno(f),4096*128) && !fclose(f));
        assert(vena_copy(P(a),P(remote))==ENOSPC && access(a,F_OK)==0);
        assert(access(remote,F_OK)!=0);
        assert(!vena_create(P(remote),0));
        VenaFileInfo blocked={0};
        assert(!vena_trash(P(remote),token,sizeof(token),&blocked) && blocked.error==EXDEV);
        assert(!access(remote,F_OK) && !unlink(remote) && !rmdir(small));
        puts("linux: full disk, cross-device move and unsupported trash keep the source OK");
    }
    vena_cancel();
    assert(vena_copy(P(a),P(b))==ECANCELED);
    vena_detach();
    puts("linux: inotify nested symlinks create copy rename collision trash restore cut cancel OK");
    assert(!unlink(a) && !unlink(b) && !unlink(link) && !rmdir(child));
    char path[PATH_MAX];
    const char *names[]={"Trash/files","Trash/info","Trash"};
    for (unsigned i=0;i<3;i++) {
        snprintf(path,sizeof(path),"%s/%s",dir,names[i]);
        assert(!rmdir(path));
    }
    assert(!rmdir(dir));
    return 0;
}
