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
    swprintf(folder,100,L"Harepath-watch-%lu",GetCurrentProcessId());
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
    uint64_t watch=harepath_watch(bytes,n);
    assert(watch && !((DirectoryWatch*)(uintptr_t)watch)->wait);
    change(child,1);
    assert(harepath_changed(watch)==1);
    harepath_unwatch(watch);
    change(child,0);

    // A recursive watch covers changes below the root without creating
    // extra window callbacks. Include file writes, attributes and renames.
    change(child,1);
    wchar_t file[160],other[160];
    swprintf(file,160,L"%ls\\entry.txt",child);
    swprintf(other,160,L"%ls\\moved.txt",child);
    FileStatus before={0},after={0};
    window.host=(uintptr_t)ready;
    watch=harepath_watch_tree(bytes,n,&before);
    assert(watch && !((DirectoryWatch*)(uintptr_t)watch)->wait);
    assert(before.serial && before.flags==VF_DIR && !harepath_changed(watch));
    HANDLE handle=CreateFileW(file,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    assert(handle!=INVALID_HANDLE_VALUE && CloseHandle(handle));
    assert(harepath_changed(watch)==1);
    handle=CreateFileW(file,GENERIC_WRITE,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    DWORD written=0;
    assert(handle!=INVALID_HANDLE_VALUE && WriteFile(handle,"text",4,&written,NULL) && written==4 && CloseHandle(handle));
    assert(harepath_changed(watch)==1);
    assert(SetFileAttributesW(file,FILE_ATTRIBUTE_HIDDEN) && harepath_changed(watch)==1);
    assert(MoveFileW(file,other) && harepath_changed(watch)==1);
    assert(DeleteFileW(other) && harepath_changed(watch)==1);
    harepath_identify(bytes,n,&after);
    assert(after.serial==before.serial && !signals);
    harepath_unwatch(watch);
    change(child,0);

    // A delivered hint must not consume the signal used to invalidate
    // history. Calling changed must rearm the same handle repeatedly.
    window.host=(uintptr_t)ready;
    watch=harepath_watch(bytes,n);
    assert(watch && ((DirectoryWatch*)(uintptr_t)watch)->wait);
    for (unsigned i=0;i<64;i++) {
        assert(!harepath_changed(watch));
        change(child,(i%2)==0);
        assert(WaitForSingleObject(ready,3000)==WAIT_OBJECT_0);
        assert(harepath_changed(watch)==1);
    }
    harepath_unwatch(watch);
    assert(signals>=64);
    DWORD initial,final;
    assert(GetProcessHandleCount(GetCurrentProcess(),&initial));
    for (unsigned i=0;i<512;i++) {
        watch=harepath_watch(bytes,n);
        assert(watch);
        change(child,1);
        if (i%2) assert(harepath_changed(watch)==1);
        // Releasing the directory and its host must wait for callbacks.
        harepath_unwatch(watch);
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
