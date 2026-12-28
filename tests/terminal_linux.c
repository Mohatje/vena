// No desktop session required. The child is this probe via a private alias.
#include "../native/posix.h"
#include <assert.h>

uint32_t harepath_terminal(const uint8_t *,size_t);
#define BYTES(s) (const uint8_t *)(s),strlen(s)

int main(int argc,char **argv) {
    char cwd[PATH_MAX];
    assert(getcwd(cwd,sizeof(cwd)));
    if (strstr(argv[0],"/xdg-terminal-exec")) {
        assert(argc==1 && !strcmp(getenv("HAREPATH_EXPECTED"),cwd));
        int fd=open("ready",O_WRONLY|O_EXCL|O_CREAT,0600);
        assert(fd>=0);
        close(fd);
        return 0;
    }
    char home[]="/tmp/harepath-terminal-XXXXXX";
    assert(mkdtemp(home));
    char exe[PATH_MAX],dir[PATH_MAX],marker[PATH_MAX],path[PATH_MAX];
    snprintf(exe,sizeof(exe),"%s/xdg-terminal-exec",home);
    snprintf(dir,sizeof(dir),"%s/été & ; $(name) 'quotes'",home);
    snprintf(marker,sizeof(marker),"%s/ready",dir);
    assert(!mkdir(dir,0700));
    // /proc/self/exe remains this same executable in the spawned child.
    assert(!symlink("/proc/self/exe",exe));
    assert(!setenv("HAREPATH_EXPECTED",dir,1));
    assert(!setenv("PATH",".::subfolder",1));
    assert(harepath_terminal(BYTES(dir))==ENOENT);
    snprintf(path,sizeof(path),".:%s",home);
    assert(!setenv("PATH",path,1));
    assert(harepath_terminal(BYTES("relative"))==EINVAL);
    assert(harepath_terminal(BYTES(marker))==ENOENT);
    assert(!harepath_terminal(BYTES(dir)));
    for (int i=0;i<500 && access(marker,F_OK);i++) usleep(10000);
    assert(getcwd(path,sizeof(path)) && !strcmp(cwd,path));
    assert(!unlink(marker) && !unlink(exe) && !rmdir(dir) && !rmdir(home));
    puts("Terminal inherited the selected directory without changing the explorer directory");
    return 0;
}
