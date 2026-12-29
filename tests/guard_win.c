// Run from the build directory. Create one exclusive tree under it, test
// native constraints, and clean up only paths allocated by this test.
#include "../native/win.h"
#include <assert.h>

// Exercise the real CopyFileEx callback. A synchronous cancellation point
// avoids a timing race between storage speed and a second test thread.
static void interrupt_progress(uint64_t current,uint64_t total);
#define transfer_bytes interrupt_progress
#include "../native/changes_win.c"
#undef transfer_bytes

void harepath_start(void);
void harepath_cancel(void);
static int interrupt_after_chunk;
static uint64_t interrupted_at;
static void interrupt_progress(uint64_t current,uint64_t total) {
    transfer_bytes(current,total);
    if (interrupt_after_chunk && current>0 && current<total) {
        interrupted_at=current;
        interrupt_after_chunk=0;
        harepath_cancel();
    }
}
uint32_t harepath_create(const uint8_t*,size_t,uint32_t);
uint32_t harepath_move(const uint8_t*,size_t,const uint8_t*,size_t);
uint32_t harepath_copy(const uint8_t*,size_t,const uint8_t*,size_t);
uint32_t harepath_nested(const uint8_t*,size_t,const uint8_t*,size_t);
uint64_t harepath_read(const uint8_t*,size_t,uint8_t*,size_t,HarepathFileInfo*);
uint64_t harepath_dir_open(const uint8_t*,size_t,HarepathFileInfo*);
uint64_t harepath_dir_next(uint64_t,HarepathFileInfo*,uint8_t*,size_t);
void harepath_dir_close(uint64_t);
#define BYTES(p) (const uint8_t*)(p),strlen(p)
static void compare_identity(const char *name,int missing) {
    wchar_t *path=extended(BYTES(name),0);
    assert(path);
    FileStatus direct={0},reference={0};
    identify_handle(path,&reference);
    harepath_identify(BYTES(name),&direct);
    assert((reference.error!=0)==missing);
    assert(!memcmp(&direct,&reference,sizeof(direct)));
    free(path);
}

int main(void) {
    char tree[5][4096],name[4096],other[4096];
    snprintf(tree[0],sizeof(tree[0]),"guard-%lu-%llu",GetCurrentProcessId(),GetTickCount64());
    assert(!harepath_create(BYTES(tree[0]),1));
    for (int i=1;i<=4;++i) {
        snprintf(tree[i],4096,"%s\\level-%d-abcdefghijklmnop-qrstuv-abcdefghijklmnop-qrstuv-abcdefghijklmnop-qrstuv",tree[i-1],i);
        assert(!harepath_create(BYTES(tree[i]),1));
    }
    snprintf(name,4096,"%s\\試験.txt",tree[4]);
    snprintf(other,4096,"%s\\second.txt",tree[4]);
    assert(strlen(name)>MAX_PATH);
    assert(harepath_nested(BYTES(tree[0]),BYTES(tree[4]))==1);
    assert(harepath_nested(BYTES(tree[4]),BYTES(tree[0]))==0);
    wchar_t *file=extended(BYTES(name),0);
    wchar_t *copy=extended(BYTES(other),0);
    assert(file && copy);
    HANDLE locked=CreateFileW(file,GENERIC_READ|GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    assert(locked!=INVALID_HANDLE_VALUE);
    DWORD wrote=0;
    assert(WriteFile(locked,"original",8,&wrote,NULL) && wrote==8);
    harepath_start();
    assert(harepath_move(BYTES(name),BYTES(other))!=0);
    assert(harepath_copy(BYTES(name),BYTES(other))!=0);
    assert(GetFileAttributesW(copy)==INVALID_FILE_ATTRIBUTES);
    HarepathFileInfo info={0};
    uint8_t bytes[4096]={0};
    assert(harepath_read(BYTES(name),bytes,sizeof(bytes),&info)==0 && info.error==ERROR_SHARING_VIOLATION);
    assert(CloseHandle(locked));
    compare_identity(tree[0],0);
    compare_identity(tree[4],0);
    compare_identity(name,0);
    compare_identity(other,1);
    if (CreateSymbolicLinkW(copy,file,SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE)) {
        compare_identity(other,0);
        FileStatus link={0};
        harepath_identify(BYTES(other),&link);
        assert((link.flags&VF_LINK)!=0);
        assert(DeleteFileW(copy));
    }
    harepath_cancel();
    assert(harepath_copy(BYTES(name),BYTES(other))==ERROR_REQUEST_ABORTED);
    assert(GetFileAttributesW(copy)==INVALID_FILE_ATTRIBUTES);
    harepath_start();
    assert(!harepath_copy(BYTES(name),BYTES(other)));
    assert(harepath_copy(BYTES(name),BYTES(other))!=0);
    assert(harepath_move(BYTES(name),BYTES(other))!=0);
    info=(HarepathFileInfo){0};
    uint64_t folder=harepath_dir_open(BYTES(tree[4]),&info);
    assert(folder && !info.error);
    int seen=0;
    while (harepath_dir_next(folder,&info,bytes,sizeof(bytes))) {
        assert(info.bytes==8 && !info.error);
        ++seen;
    }
    harepath_dir_close(folder);
    assert(!info.error && seen==2);
    assert(harepath_read(BYTES(name),bytes,sizeof(bytes),&info)==8 && !memcmp(bytes,"original",8));
    assert(harepath_read(BYTES(other),bytes,sizeof(bytes),&info)==8 && !memcmp(bytes,"original",8));
    assert(DeleteFileW(copy));
    HANDLE source=CreateFileW(file,GENERIC_WRITE,0,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    assert(source!=INVALID_HANDLE_VALUE);
    assert(SetFilePointer(source,0,NULL,FILE_END)==8);
    uint8_t block[65536];
    memset(block,0xa7,sizeof(block));
    for (unsigned i=0;i<256;i++) {
        assert(WriteFile(source,block,sizeof(block),&wrote,NULL) && wrote==sizeof(block));
    }
    assert(CloseHandle(source));
    harepath_start();
    interrupt_after_chunk=1;
    DWORD status=harepath_copy(BYTES(name),BYTES(other));
    FileStatus after={0};
    harepath_identify(BYTES(name),&after);
    assert(!after.error && after.bytes==8+sizeof(block)*256);
    compare_identity(name,0);
    assert(interrupted_at>0 && status==ERROR_REQUEST_ABORTED);
    assert(GetFileAttributesW(copy)==INVALID_FILE_ATTRIBUTES);
    printf("Interrupted CopyFileEx at %llu of %llu bytes, source intact\n",interrupted_at,after.bytes);
    assert(DeleteFileW(file));
    free(file);free(copy);
    for (int i=4;i>=0;--i) {
        wchar_t *path=extended(BYTES(tree[i]),0);
        assert(path && RemoveDirectoryW(path));
        free(path);
    }
    puts("Long paths, file locks, Unicode, cancellation and no-replace operations OK");
    return 0;
}
