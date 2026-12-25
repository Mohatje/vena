// Exercise a notification that races an ordinary poll or a window close.
// The callback only wakes a private event. No real desktop is required.
#include "../native/clipboard_win.c"
#include "../native/desktop_win.c"
#include <assert.h>

static volatile LONG signals;
uint64_t blood_ui_post_event(uint64_t host,uint64_t kind,uint64_t mods,int64_t x,int64_t y) {
    assert(host && kind==V_WATCH && !mods && !x && !y);
    InterlockedIncrement(&signals);
    assert(SetEvent((HANDLE)(uintptr_t)host));
    return 1;
}

static void change(const wchar_t *child,int make) {
    assert(make?CreateDirectoryW(child,NULL):RemoveDirectoryW(child));
}

int main(void) {
    wchar_t folder[100],child[130];
    swprintf(folder,100,L"Vena-watch-%lu",GetCurrentProcessId());
    swprintf(child,130,L"%ls\\new",folder);
    assert(CreateDirectoryW(folder,NULL));
    wchar_t *path=_wfullpath(NULL,folder,0);
    uint8_t bytes[131072];
    size_t n=utf8(path,bytes,sizeof(bytes));
    assert(n);
    free(path);
    HANDLE ready=CreateEventW(NULL,FALSE,FALSE,NULL);
    assert(ready);

    // Poll-only callers must still see changes.
    uint64_t watch=vena_watch(bytes,n);
    assert(watch && !((DirectoryWatch*)(uintptr_t)watch)->wait);
    change(child,1);
    assert(vena_changed(watch)==1);
    vena_unwatch(watch);
    change(child,0);

    // A delivered hint must not consume the signal used to invalidate
    // history. Calling changed must rearm the same handle repeatedly.
    window.host=(uintptr_t)ready;
    watch=vena_watch(bytes,n);
    assert(watch && ((DirectoryWatch*)(uintptr_t)watch)->wait);
    for (unsigned i=0;i<64;i++) {
        assert(!vena_changed(watch));
        change(child,(i%2)==0);
        assert(WaitForSingleObject(ready,3000)==WAIT_OBJECT_0);
        assert(vena_changed(watch)==1);
    }
    vena_unwatch(watch);
    assert(signals>=64);
    DWORD initial,final;
    assert(GetProcessHandleCount(GetCurrentProcess(),&initial));
    for (unsigned i=0;i<512;i++) {
        watch=vena_watch(bytes,n);
        assert(watch);
        change(child,1);
        if (i%2) assert(vena_changed(watch)==1);
        // Releasing the directory and its host must wait for callbacks.
        vena_unwatch(watch);
        assert(CloseHandle(ready));
        ready=CreateEventW(NULL,FALSE,FALSE,NULL);
        assert(ready);
        window.host=(uintptr_t)ready;
        change(child,0);
    }
    assert(GetProcessHandleCount(GetCurrentProcess(),&final));
    assert(final<=initial+16);
    window.host=0;
    assert(CloseHandle(ready));
    assert(RemoveDirectoryW(folder));
    printf("64 wake-ups and 512 watches closed during edits. Handles %lu to %lu\n",initial,final);
    return 0;
}
