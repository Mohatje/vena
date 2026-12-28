// Compare many pages of counted UTF-16 names and full metadata against
// independent Win32 queries. Delete only the entries created by this test.
#include "../native/win.h"
#include <assert.h>

uint64_t harepath_dir_open(const uint8_t*,size_t,HarepathFileInfo*);
uint64_t harepath_dir_next(uint64_t,HarepathFileInfo*,uint8_t*,size_t);
void harepath_dir_close(uint64_t);

enum { ITEMS=1439, NAME_BYTES=1024 };
static char base[96];
static void filename(char name[NAME_BYTES], unsigned i) {
    if (i%17==0) {
        // 246–255 UTF-16 code units, including surrogate pairs.
        static const char group[]="漢🌲";
        size_t used=5;
        assert(snprintf(name,NAME_BYTES,"%04u-",i)==5);
        for (unsigned j=0;j<79+i%4;j++) {
            memcpy(name+used,group,sizeof(group)-1);
            used+=sizeof(group)-1;
        }
        memcpy(name+used,".txt",5);
        return;
    }
    snprintf(name,NAME_BYTES,"%s%04u-%s%.*s.txt",i%19==0?".":"",i,i%3==0?"Île-漢字-🌲-":"",
             (int)(i%63),"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-1234567890");
}
static wchar_t *path_of(unsigned i) {
    char name[NAME_BYTES],path[NAME_BYTES+128];
    filename(name,i);
    snprintf(path,sizeof(path),"%s\\%s",base,name);
    wchar_t *p=extended((const uint8_t*)path,strlen(path),0);
    assert(p);
    return p;
}
// With 56 KiB FILE_FULL_DIR_INFO batches, the two dot entries and
// 550 of these 16-code-unit names exactly fill a block on NTFS. Verify
// the last record on either side of that boundary, by name rather than order.
static void boundary_name(char name[32], unsigned i) {
    assert(snprintf(name,32,"take %06u.jpeg",i)==16);
}

static void check_boundary(unsigned count) {
    HarepathFileInfo info={0};
    uint64_t dir=harepath_dir_open((const uint8_t*)base,strlen(base),&info);
    assert(dir && !info.error);
    uint8_t seen[552]={0},bytes[128]={0};
    unsigned total=0;
    for (;;) {
        size_t used=harepath_dir_next(dir,&info,bytes,sizeof(bytes)-1);
        assert(!info.error);
        if (!used) break;
        assert(used==16 && !info.bytes);
        bytes[used]=0;
        unsigned i=(unsigned)strtoul((char *)bytes+5,NULL,10);
        assert(i>=1 && i<=count && !seen[i]);
        char want[32];
        boundary_name(want,i);
        assert(!strcmp(want,(char *)bytes));
        char path[160];
        snprintf(path,sizeof(path),"%s\\%s",base,want);
        DWORD attrs=GetFileAttributesA(path);
        assert(attrs!=INVALID_FILE_ATTRIBUTES);
        unsigned flags=(attrs&FILE_ATTRIBUTE_ARCHIVE?VF_ARCHIVE:0)
            |(attrs&FILE_ATTRIBUTE_COMPRESSED?VF_COMPRESSED:0);
        assert(info.flags==flags);
        seen[i]=1;
        total++;
    }
    harepath_dir_close(dir);
    assert(total==count);
}

static void boundaries(void) {
    char name[32],path[160];
    for (unsigned i=1;i<=551;i++) {
        boundary_name(name,i);
        snprintf(path,sizeof(path),"%s\\%s",base,name);
        HANDLE h=CreateFileA(path,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_NEW,
                             FILE_ATTRIBUTE_NORMAL,NULL);
        assert(h!=INVALID_HANDLE_VALUE);
        assert(CloseHandle(h));
        if (i>=549) check_boundary(i);
    }
    for (unsigned i=1;i<=551;i++) {
        boundary_name(name,i);
        snprintf(path,sizeof(path),"%s\\%s",base,name);
        assert(DeleteFileA(path));
    }
}

int main(void) {
    snprintf(base,sizeof(base),"enum-%lu-%llu",GetCurrentProcessId(),GetTickCount64());
    assert(CreateDirectoryA(base,NULL));
    boundaries();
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
    HarepathFileInfo info={0};
    uint64_t dir=harepath_dir_open((const uint8_t*)base,strlen(base),&info);
    assert(dir && !info.error);
    uint8_t seen[ITEMS]={0};
    char bytes[4096],want[NAME_BYTES];
    for (;;) {
        memset(bytes,0xCC,sizeof(bytes));
        size_t used=harepath_dir_next(dir,&info,(uint8_t*)bytes,sizeof(bytes)-1);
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
            |(a.dwFileAttributes&FILE_ATTRIBUTE_ARCHIVE?VF_ARCHIVE:0)
            |(a.dwFileAttributes&FILE_ATTRIBUTE_SYSTEM?VF_SYSTEM:0)
            |(a.dwFileAttributes&FILE_ATTRIBUTE_COMPRESSED?VF_COMPRESSED:0)
            |(a.dwFileAttributes&FILE_ATTRIBUTE_READONLY?VF_READONLY:0)
            |((a.dwFileAttributes&(FILE_ATTRIBUTE_HIDDEN|FILE_ATTRIBUTE_SYSTEM))||bytes[0]=='.'?VF_HIDDEN:0);
        assert(info.flags==flags);
        assert(info.bytes==(((uint64_t)a.nFileSizeHigh<<32)|a.nFileSizeLow));
        assert(info.stamp==(((uint64_t)a.ftLastWriteTime.dwHighDateTime<<32)|a.ftLastWriteTime.dwLowDateTime));
    }
    harepath_dir_close(dir);
    for (unsigned i=0;i<ITEMS;i++) {
        assert(seen[i]);
        wchar_t *p=path_of(i);
        if (i%37==0) assert(RemoveDirectoryW(p));
        else assert(DeleteFileW(p));
        free(p);
    }
    assert(RemoveDirectoryA(base));
    printf("Verified %d names, sizes, flags and timestamps across directory batches, plus 549/550/551 boundary cases.\n",ITEMS);
    return 0;
}
