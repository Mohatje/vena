// An integration test of the actual Windows shell on an exclusively created fixture.
#include "../native/win.h"
uint64_t harepath_trash(const uint8_t*,size_t,uint8_t*,size_t,HarepathFileInfo*);
uint32_t harepath_restore(const uint8_t*,size_t,const uint8_t*,size_t);
void harepath_identify(const uint8_t*,size_t,FileStatus*);

int main(void) {
    wchar_t file[MAX_PATH+1]={0};
    if (!GetTempFileNameW(L".",L"vna",0,file)) return 1;
    uint8_t path[4096], token[65536];
    size_t n=utf8(file,path,sizeof(path));
    HarepathFileInfo meta={0};
    FileStatus before={0},after={0};
    harepath_identify(path,n,&before);
    if (!n || !before.serial || before.error) return 2;
    uint64_t len=harepath_trash(path,n,token,sizeof(token),&meta);
    printf("recycle: code=%u flags=%08x token=%llu\n",meta.error,meta.flags,len);
    if (!len || meta.error || GetFileAttributesW(file)!=INVALID_FILE_ATTRIBUTES) return 3;
    HANDLE h=CreateFileW(file,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    if (h==INVALID_HANDLE_VALUE) return 4;
    DWORD collision=harepath_restore(path,n,token,len);
    printf("collision: code=%lu\n",collision);
    CloseHandle(h);
    if (collision!=ERROR_ALREADY_EXISTS || !DeleteFileW(file)) return 5;
    DWORD result=harepath_restore(path,n,token,len);
    harepath_identify(path,n,&after);
    printf("restore: code=%lu same-object=%d\n",result,after.serial==before.serial);
    if (result || after.error || after.serial!=before.serial) return 6;
    return DeleteFileW(file)?0:7;
}
