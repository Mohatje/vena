// File icon extraction runs on a worker and never invokes the link target.
#include "../native/win.h"
#include <assert.h>

void video_close(void) {}
int video_frame(const wchar_t *p,UINT32 edge,uint8_t *out,HarepathFileInfo *meta) {
    (void)p;(void)edge;(void)out;(void)meta;
    assert(0);
    return 0;
}
uint32_t harepath_file_icon(const uint8_t*,size_t,uint32_t,uint8_t*,size_t);

static void make_link(const wchar_t *path,const wchar_t *target,int explicit_icon) {
    IShellLinkW *link=NULL;
    IPersistFile *file=NULL;
    assert(SUCCEEDED(CoCreateInstance(&CLSID_ShellLink,NULL,CLSCTX_INPROC_SERVER,&IID_IShellLinkW,(void**)&link)));
    assert(SUCCEEDED(IShellLinkW_SetPath(link,target)));
    if (explicit_icon) assert(SUCCEEDED(IShellLinkW_SetIconLocation(link,target,0)));
    assert(SUCCEEDED(IShellLinkW_QueryInterface(link,&IID_IPersistFile,(void**)&file)));
    assert(SUCCEEDED(IPersistFile_Save(file,path,TRUE)));
    IPersistFile_Release(file);
    IShellLinkW_Release(link);
}
int main(void) {
    assert(SUCCEEDED(CoInitializeEx(NULL,COINIT_MULTITHREADED)));
    wchar_t exe[MAX_PATH],name[120],link[4096];
    UINT n=GetWindowsDirectoryW(exe,MAX_PATH);
    assert(n>0 && n<MAX_PATH-16);
    wcscat_s(exe,MAX_PATH,L"\\explorer.exe");
    swprintf_s(name,120,L"Harepath icons %lu-%llu \x25cb.lnk",GetCurrentProcessId(),GetTickCount64());
    DWORD length=GetFullPathNameW(name,4096,link,NULL);
    assert(length>0 && length<4096 && GetFileAttributesW(link)==INVALID_FILE_ATTRIBUTES);
    uint8_t app[2048],shortcut[16384];
    size_t a=utf8(exe,app,sizeof(app)),b=utf8(link,shortcut,sizeof(shortcut));
    assert(a>0 && b>0);
    static uint8_t from_file[128*128*4],from_link[128*128*4];
    assert(!harepath_file_icon(app,a,16,from_file,255));
    assert(!harepath_file_icon(app,a,129,from_file,sizeof(from_file)));
    assert(!harepath_file_icon((const uint8_t*)"C:\\",3,16,from_file,sizeof(from_file)));
    for (int explicit_icon=0;explicit_icon<=1;explicit_icon++) {
        make_link(link,exe,explicit_icon);
        for (UINT edge=16;edge<=128;edge*=2) {
            assert(harepath_file_icon(app,a,edge,from_file,sizeof(from_file)));
            assert(harepath_file_icon(shortcut,b,edge,from_link,sizeof(from_link)));
            assert(!memcmp(from_link,from_file,edge*edge*4));
        }
        DWORD user=GetGuiResources(GetCurrentProcess(),GR_USEROBJECTS);
        DWORD gdi=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
        for (int i=0;i<80;i++) {
            assert(harepath_file_icon(shortcut,b,16,from_link,sizeof(from_link)));
        }
        assert(GetGuiResources(GetCurrentProcess(),GR_USEROBJECTS)<=user+2);
        assert(GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS)<=gdi+2);
        assert(DeleteFileW(link));
        assert(!harepath_file_icon(shortcut,b,32,from_link,sizeof(from_link)));
    }
    harepath_close_media();
    CoUninitialize();
    puts("Windows executable and shortcut resources matched at 16, 32, 64 and 128 pixels; handles released.");
    return 0;
}
