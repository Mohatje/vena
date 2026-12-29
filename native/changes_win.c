#include "win.h"

static uint64_t ticks(FILETIME t) { return ((uint64_t)t.dwHighDateTime<<32)|t.dwLowDateTime; }

static uint32_t identity_flags(DWORD a) {
    return (a&FILE_ATTRIBUTE_DIRECTORY?VF_DIR:0)|(a&FILE_ATTRIBUTE_REPARSE_POINT?VF_LINK:0)
        |(a&(FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS|FILE_ATTRIBUTE_RECALL_ON_OPEN)?VF_OFFLINE:0);
}

// A name query avoids opening a handle for every entry in a copy or undo
// plan. Use the same volume and file ID widths as the handle path. Keep
// opening links themselves and use the original path on older systems.
#if defined(NTDDI_WIN11_ZN) && NTDDI_VERSION >= NTDDI_WIN11_ZN
typedef BOOL (WINAPI *QueryName)(PCWSTR,FILE_INFO_BY_NAME_CLASS,PVOID,ULONG);
static INIT_ONCE query_once=INIT_ONCE_STATIC_INIT;
static QueryName query_name;
static BOOL CALLBACK find_query(PINIT_ONCE once,PVOID context,PVOID *out) {
    (void)once;(void)context;(void)out;
    HMODULE kernel=GetModuleHandleW(L"kernel32.dll");
    if (kernel) query_name=(QueryName)GetProcAddress(kernel,"GetFileInformationByName");
    return TRUE;
}
static bool identify_name(const wchar_t *path,FileStatus *st) {
    if (!InitOnceExecuteOnce(&query_once,find_query,NULL,NULL) || !query_name) return false;
    FILE_STAT_BASIC_INFORMATION info;
    if (!query_name(path,FileStatBasicByNameInfo,&info,sizeof(info))) {
        DWORD code=GetLastError();
        if (code!=ERROR_FILE_NOT_FOUND && code!=ERROR_PATH_NOT_FOUND) return false;
        st->error=code;
        return true;
    }
    if (!info.FileId.QuadPart || !info.VolumeSerialNumber.QuadPart ||
        (info.FileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)) return false;
    st->volume=info.VolumeSerialNumber.LowPart;
    st->serial=info.FileId.QuadPart;
    st->created=info.CreationTime.QuadPart;
    st->modified=info.LastWriteTime.QuadPart;
    st->bytes=info.EndOfFile.QuadPart;
    st->flags=identity_flags(info.FileAttributes);
    return true;
}
#else
static bool identify_name(const wchar_t *path,FileStatus *st) {
    (void)path;(void)st;
    return false;
}
#endif

static void identify_handle(const wchar_t *path,FileStatus *st) {
    HANDLE file=CreateFileW(path,FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
        NULL,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_BACKUP_SEMANTICS,NULL);
    DWORD code=GetLastError();
    if (file==INVALID_HANDLE_VALUE) { st->error=code;return; }
    BY_HANDLE_FILE_INFORMATION info;
    if (!GetFileInformationByHandle(file,&info)) st->error=GetLastError();
    else {
        st->volume=info.dwVolumeSerialNumber;
        st->serial=((uint64_t)info.nFileIndexHigh<<32)|info.nFileIndexLow;
        st->created=ticks(info.ftCreationTime);
        st->modified=ticks(info.ftLastWriteTime);
        st->bytes=((uint64_t)info.nFileSizeHigh<<32)|info.nFileSizeLow;
        st->flags=identity_flags(info.dwFileAttributes);
    }
    CloseHandle(file);
}
void harepath_identify(const uint8_t *s, size_t n, FileStatus *st) {
    wchar_t *path=extended(s,n,0);
    if (!path) { st->error=ERROR_INVALID_NAME;return; }
    if (!identify_name(path,st)) identify_handle(path,st);
    free(path);
}

uint32_t harepath_create(const uint8_t *s,size_t n,uint32_t folder) {
    wchar_t *path=extended(s,n,0);
    if (!path) return ERROR_INVALID_NAME;
    DWORD code=0;
    if (folder) {
        if (!CreateDirectoryW(path,NULL)) code=GetLastError();
    } else {
        HANDLE file=CreateFileW(path,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
        if (file==INVALID_HANDLE_VALUE) code=GetLastError();
        else if (!CloseHandle(file)) code=GetLastError();
    }
    free(path);
    return code;
}
uint32_t harepath_move(const uint8_t *a,size_t na,const uint8_t *b,size_t nb) {
    wchar_t *from=extended(a,na,0), *to=extended(b,nb,0);
    // No implicit cross-volume copy/delete. No MOVEFILE_REPLACE_EXISTING.
    DWORD code=!from||!to ? ERROR_INVALID_NAME : MoveFileExW(from,to,MOVEFILE_WRITE_THROUGH)?0:GetLastError();
    free(from); free(to);
    return code;
}
static DWORD CALLBACK copy_progress(LARGE_INTEGER total,LARGE_INTEGER bytes,LARGE_INTEGER stream,
    LARGE_INTEGER done,DWORD index,DWORD why,HANDLE source,HANDLE dest,LPVOID data) {
    (void)stream;(void)done;(void)index;(void)why;(void)source;(void)dest;(void)data;
    transfer_bytes(bytes.QuadPart,total.QuadPart);
    return harepath_stopped()?PROGRESS_CANCEL:PROGRESS_CONTINUE;
}
uint32_t harepath_copy(const uint8_t *a,size_t na,const uint8_t *b,size_t nb) {
    wchar_t *from=extended(a,na,0), *to=extended(b,nb,0);
    DWORD code=0;
    if (!from || !to) code=ERROR_INVALID_NAME;
    else if (harepath_stopped()) code=ERROR_REQUEST_ABORTED;
    else if (!CopyFileExW(from,to,copy_progress,NULL,NULL,
        COPY_FILE_FAIL_IF_EXISTS|COPY_FILE_COPY_SYMLINK)) code=GetLastError();
    free(from); free(to);
    return code;
}

static wchar_t *directory_path(const uint8_t *s,size_t n) {
    wchar_t *path=extended(s,n,0);
    if (!path) return NULL;
    HANDLE h=CreateFileW(path,FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
        NULL,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS,NULL);
    free(path);
    if (h==INVALID_HANDLE_VALUE) return NULL;
    DWORD cap=GetFinalPathNameByHandleW(h,NULL,0,FILE_NAME_NORMALIZED);
    wchar_t *out=cap ? calloc(cap+2,sizeof(*out)) : NULL;
    if (out) {
        DWORD got=GetFinalPathNameByHandleW(h,out,cap+1,FILE_NAME_NORMALIZED);
        if (!got || got>cap) {free(out);out=NULL;}
        else if (out[got-1]!=L'\\') { out[got]=L'\\';out[got+1]=0; }
    }
    CloseHandle(h);
    return out;
}
// Resolve directory links before comparing, not just lexical '..' segments.
uint32_t harepath_nested(const uint8_t *source,size_t ns,const uint8_t *target,size_t nt) {
    wchar_t *a=directory_path(source,ns), *b=directory_path(target,nt);
    DWORD result=!a||!b ? 2 : wcslen(a)<=wcslen(b) &&
        CompareStringOrdinal(a,(int)wcslen(a),b,(int)wcslen(a),TRUE)==CSTR_EQUAL;
    free(a);free(b);return result;
}
