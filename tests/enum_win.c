// Compare many pages of counted UTF-16 names and full metadata against
// independent Win32 queries. Delete only the entries created by this test.
#include "../native/win.h"
#include <assert.h>

uint64_t vena_dir_open(const uint8_t*,size_t,VenaFileInfo*);
uint64_t vena_dir_next(uint64_t,VenaFileInfo*,uint8_t*,size_t);
void vena_dir_close(uint64_t);

enum { ITEMS=1439 };
static char base[96];
static void filename(char name[256], unsigned i) {
    snprintf(name,256,"%s%04u-%s%.*s.txt",i%19==0?".":"",i,i%3==0?"Île-漢字-🌲-":"",
             (int)(i%63),"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-1234567890");
}
static wchar_t *path_of(unsigned i) {
    char name[256],path[512];
    filename(name,i);
    snprintf(path,sizeof(path),"%s\\%s",base,name);
    wchar_t *p=extended((const uint8_t*)path,strlen(path),0);
    assert(p);
    return p;
}
int main(void) {
    snprintf(base,sizeof(base),"enum-%lu-%llu",GetCurrentProcessId(),GetTickCount64());
    assert(CreateDirectoryA(base,NULL));
    for (unsigned i=0;i<ITEMS;i++) {
        wchar_t *p=path_of(i);
        if (i%37==0) assert(CreateDirectoryW(p,NULL));
        else {
            HANDLE h=CreateFileW(p,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_NEW,
                                 i%7==0?FILE_ATTRIBUTE_HIDDEN:FILE_ATTRIBUTE_NORMAL,NULL);
            assert(h!=INVALID_HANDLE_VALUE);
            uint8_t payload[113]={0};
            DWORD count=0;
            assert(WriteFile(h,payload,i%113,&count,NULL) && count==i%113);
            assert(CloseHandle(h));
        }
        free(p);
    }
    VenaFileInfo info={0};
    uint64_t dir=vena_dir_open((const uint8_t*)base,strlen(base),&info);
    assert(dir && !info.error);
    uint8_t seen[ITEMS]={0};
    char bytes[4096],want[256];
    for (;;) {
        memset(bytes,0xCC,sizeof(bytes));
        size_t used=vena_dir_next(dir,&info,(uint8_t*)bytes,sizeof(bytes)-1);
        assert(!info.error);
        if (!used) break;
        assert(used<sizeof(bytes));
        bytes[used]=0;
        unsigned i=(unsigned)strtoul(bytes+(bytes[0]=='.'),NULL,10);
        assert(i<ITEMS && !seen[i]);
        seen[i]=1;
        filename(want,i);
        assert(used==strlen(want) && !strcmp(bytes,want));
        wchar_t *p=path_of(i);
        WIN32_FILE_ATTRIBUTE_DATA a={0};
        assert(GetFileAttributesExW(p,GetFileExInfoStandard,&a));
        free(p);
        unsigned flags=(a.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY?VF_DIR:0)
            |((a.dwFileAttributes&FILE_ATTRIBUTE_HIDDEN)||bytes[0]=='.'?VF_HIDDEN:0);
        assert(info.flags==flags);
        assert(info.bytes==(((uint64_t)a.nFileSizeHigh<<32)|a.nFileSizeLow));
        assert(info.stamp==(((uint64_t)a.ftLastWriteTime.dwHighDateTime<<32)|a.ftLastWriteTime.dwLowDateTime));
    }
    vena_dir_close(dir);
    for (unsigned i=0;i<ITEMS;i++) {
        assert(seen[i]);
        wchar_t *p=path_of(i);
        if (i%37==0) assert(RemoveDirectoryW(p));
        else assert(DeleteFileW(p));
        free(p);
    }
    assert(RemoveDirectoryA(base));
    printf("Verified %d names, sizes, flags and timestamps across directory batches.\n",ITEMS);
    return 0;
}
