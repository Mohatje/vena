#include "win.h"

uint64_t harepath_mac_bar(uint32_t state,uint32_t zoom) {(void)state;(void)zoom;return 0;}
uint32_t harepath_disk_settings(void) {return ERROR_NOT_SUPPORTED;}

wchar_t *wide(const uint8_t *s, size_t n) {
    if (!n || n > 131068 || memchr(s, 0, n)) return NULL;
    int m = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (LPCCH)s, (int)n, NULL, 0);
    if (!m || m >= 32767) return NULL;
    wchar_t *w = calloc((size_t)m + 1, sizeof(*w));
    if (w && !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (LPCCH)s, (int)n, w, m)) {
        free(w); return NULL;
    }
    return w;
}
size_t utf8(const wchar_t *w, uint8_t *dst, size_t cap) {
    if (!w || !cap || cap > INT_MAX) return 0;
    int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, w, -1, (LPSTR)dst, (int)cap, NULL, NULL);
    return n > 0 ? (size_t)n - 1 : 0;
}
wchar_t *absolute_path(const uint8_t *s, size_t n) {
    wchar_t *w = wide(s, n);
    if (!w) return NULL;
    for (wchar_t *p=w; *p; ++p) if (*p==L'/') *p=L'\\';
    if (!wcsncmp(w, L"\\\\.\\", 4) || !wcsncmp(w, L"\\\\?\\", 4)) { free(w); return NULL; }
    DWORD need = GetFullPathNameW(w, 0, NULL, NULL);
    wchar_t *res = need && need < 32768 ? calloc(need, sizeof(wchar_t)) : NULL;
    if (res) {
        DWORD used=GetFullPathNameW(w, need, res, NULL);
        if (!used || used>=need) { free(res); res=NULL; }
        else while (used>3 && res[used-1]==L'\\') res[--used]=0;
    }
    free(w);
    return res;
}
// Only use the extended prefix on fully resolved, absolute drive or UNC paths.
wchar_t *extended(const uint8_t *s, size_t n, size_t spare) {
    wchar_t *p = absolute_path(s,n);
    if (!p) return NULL;
    int unc = !wcsncmp(p,L"\\\\",2);
    size_t size = wcslen(p)+spare+10;
    wchar_t *result = calloc(size,sizeof(*result));
    if (result) {
        wcscpy_s(result,size,unc? L"\\\\?\\UNC\\" : L"\\\\?\\");
        wcscat_s(result,size,p+(unc?2:0));
    }
    free(p);
    return result;
}
DWORD win_hresult(HRESULT hr) {
    return SUCCEEDED(hr) ? ERROR_SUCCESS : HRESULT_FACILITY(hr)==FACILITY_WIN32 ? HRESULT_CODE(hr) : (DWORD)hr;
}
uint64_t harepath_path(uint32_t what, const uint8_t *src, size_t n, uint8_t *out, size_t cap) {
    if (what==VP_ENV) {
        wchar_t *key=wide(src,n);
        if (!key) return 0;
        DWORD need=GetEnvironmentVariableW(key,NULL,0);
        wchar_t *value=need && need<32768 ? calloc(need,sizeof(*value)) : NULL;
        DWORD have=value?GetEnvironmentVariableW(key,value,need):0;
        size_t used=have && have<need ? utf8(value,out,cap) : 0;
        free(key);free(value);
        return used;
    }
    if (what<=VP_CONFIG) {
        static const KNOWNFOLDERID *ids[]={&FOLDERID_Profile,&FOLDERID_Desktop,&FOLDERID_Downloads,
            &FOLDERID_Documents,&FOLDERID_Pictures,&FOLDERID_Music,&FOLDERID_Videos,&FOLDERID_LocalAppData};
        PWSTR path = NULL;
        if (FAILED(SHGetKnownFolderPath(ids[what], KF_FLAG_DONT_VERIFY, NULL, &path))) return 0;
        size_t used=utf8(path,out,cap); CoTaskMemFree(path); return used;
    }
    if (what==VP_CWD) { src=(const uint8_t *)"."; n=1; }
    wchar_t *w=absolute_path(src,n);
    size_t result=utf8(w,out,cap);
    free(w);
    return result;
}
// A window holds this handle only while restoring or saving its workspace.
// The exclusive writer lease expires even if the process exits abnormally.
uint64_t harepath_workspace_lock(const uint8_t *s,size_t n) {
    wchar_t *path=extended(s,n,0);
    if (!path) return 0;
    HANDLE h=CreateFileW(path,GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ,NULL,
        OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,NULL);
    free(path);
    return h==INVALID_HANDLE_VALUE?0:(uint64_t)(uintptr_t)h;
}
void harepath_workspace_unlock(uint64_t handle) {
    if (handle) CloseHandle((HANDLE)(uintptr_t)handle);
}

uint64_t harepath_error(uint32_t code, uint8_t *out, size_t cap) {
    wchar_t text[1024]={0};
    FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM|FORMAT_MESSAGE_IGNORE_INSERTS, NULL,
        code, 0, text, 1024, NULL);
    return utf8(text,out,cap);
}
uint32_t harepath_drives(void) { return GetLogicalDrives(); }
uint32_t harepath_dark(void) {
    DWORD light=0, size=sizeof(light);
    RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme", RRF_RT_REG_DWORD, NULL, &light, &size);
    return !light;
}
uint64_t harepath_local(uint64_t stamp) {
    ULARGE_INTEGER t={.QuadPart=stamp};
    FILETIME ft={t.LowPart,t.HighPart};
    SYSTEMTIME utc, local;
    if (!FileTimeToSystemTime(&ft,&utc) || !SystemTimeToTzSpecificLocalTime(NULL,&utc,&local)) return 0;
    return ((((uint64_t)local.wYear*100+local.wMonth)*100+local.wDay)*100+local.wHour)*100+local.wMinute;
}
// FileFullDirectoryInfo omits short names and IDs, and supplies many
// entries per kernel call. Some network and virtual filesystems don't
// implement this information class, so retain FindFirstFileEx as fallback.
// Stay below the 64 KiB boundary. On the mixed NTFS workload this
// reduced time in the first read and in subsequent directory batches.
enum { BLOCK_BYTES = 56*1024 };
#include "directory_win.h"

static size_t counted_utf8(const wchar_t *s, DWORD count, uint8_t *out, size_t cap) {
    if (!count || count > cap || cap > INT_MAX) return 0;
    for (DWORD i=0; i<count; ++i) {
        if (s[i] > 127)
            return WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, s, (int)count,
                                       (LPSTR)out, (int)cap, NULL, NULL);
        out[i]=(uint8_t)s[i];
    }
    return count;
}
uint64_t harepath_dir_open(const uint8_t *s, size_t n, HarepathFileInfo *meta) {
    wchar_t *w=extended(s,n,3);
    if (!w) { meta->error=ERROR_INVALID_NAME;return 0; }
    // Wildcards and device paths must not be interpreted as directory names.
    if (wcspbrk(w+4,L"*?")) { free(w);meta->error=ERROR_INVALID_NAME;return 0; }
    DirCursor *it=calloc(1,sizeof(*it));
    if (!it) { free(w);meta->error=ERROR_OUTOFMEMORY;return 0; }
    it->h=CreateFileW(w,FILE_LIST_DIRECTORY,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                      NULL,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS,NULL);
    if (it->h!=INVALID_HANDLE_VALUE) {
        it->block=take_block();
        if (it->block && !read_block(it->h,it->block)) {
            if (w[5]==L':') it->drive=w[4];
            free(w);
            return (uintptr_t)it;
        }
        CloseHandle(it->h);
        put_block(it->block);
        it->block=NULL;
    }
    size_t avail=wcslen(w)+3;
    if (w[wcslen(w)-1]!=L'\\') wcscat_s(w,avail,L"\\");
    wcscat_s(w,avail,L"*");
    it->h=FindFirstFileExW(w,FindExInfoBasic,&it->data,FindExSearchNameMatch,NULL,FIND_FIRST_EX_LARGE_FETCH);
    DWORD code=GetLastError();
    free(w);
    if (it->h==INVALID_HANDLE_VALUE) {
        free(it);
        meta->error=code==ERROR_FILE_NOT_FOUND ? 0 : code;
        return 0;
    }
    it->first=1;
    return (uintptr_t)it;
}
uint64_t harepath_dir_next(uint64_t ref, HarepathFileInfo *meta, uint8_t *out, size_t cap) {
    DirCursor *it=(DirCursor *)(uintptr_t)ref;
    if (!it) return 0;
    for (;;) {
        DWORD a, chars;
        const wchar_t *name;
        if (it->block) {
            if (it->offset==BLOCK_BYTES) {
                DWORD err=advance(it);
                if (err) {
                    meta->error=err==ERROR_NO_MORE_FILES?0:err; return 0;
                }
                it->offset=0;
            }
            const FILE_FULL_DIR_INFO *d=(const FILE_FULL_DIR_INFO *)(it->block+it->offset);
            const size_t head=offsetof(FILE_FULL_DIR_INFO,FileName);
            DWORD left=BLOCK_BYTES-it->offset;
            DWORD next=d->NextEntryOffset;
            if ((next && (next>left-head || next<head || (next&7))) ||
                (d->FileNameLength&1) || d->FileNameLength>(next?next:left)-head) {
                meta->error=ERROR_INVALID_DATA;
                return 0;
            }
            name=d->FileName;
            chars=d->FileNameLength/sizeof(*name);
            it->offset=next?it->offset+next:BLOCK_BYTES;
            a=d->FileAttributes;
            meta->bytes=d->EndOfFile.QuadPart;
            meta->stamp=d->LastWriteTime.QuadPart;
        } else {
            if (!it->first && !FindNextFileW(it->h,&it->data)) {
                DWORD err=GetLastError();
                meta->error=err==ERROR_NO_MORE_FILES?0:err; return 0;
            }
            it->first=0;
            const WIN32_FIND_DATAW *d=&it->data;
            name=d->cFileName;
            chars=(DWORD)wcslen(name);
            a=d->dwFileAttributes;
            meta->bytes=((uint64_t)d->nFileSizeHigh<<32)|d->nFileSizeLow;
            meta->stamp=((uint64_t)d->ftLastWriteTime.dwHighDateTime<<32)|d->ftLastWriteTime.dwLowDateTime;
        }
        if ((chars==1 || (chars==2 && name[1]==L'.')) && name[0]==L'.') continue;
        size_t used=counted_utf8(name,chars,out,cap);
        if (!used) { meta->error=ERROR_NO_UNICODE_TRANSLATION; return 0; }
        meta->flags=((a&FILE_ATTRIBUTE_DIRECTORY)?VF_DIR:0)
            |((a&(FILE_ATTRIBUTE_HIDDEN|FILE_ATTRIBUTE_SYSTEM))||name[0]==L'.'?VF_HIDDEN:0)
            |((a&FILE_ATTRIBUTE_REPARSE_POINT)?VF_LINK:0)
            |((a&FILE_ATTRIBUTE_READONLY)?VF_READONLY:0)
            |((a&FILE_ATTRIBUTE_SYSTEM)?VF_SYSTEM:0)
            |((a&FILE_ATTRIBUTE_ARCHIVE)?VF_ARCHIVE:0)
            |((a&FILE_ATTRIBUTE_COMPRESSED)?VF_COMPRESSED:0)
            |((a&(FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS|FILE_ATTRIBUTE_RECALL_ON_OPEN))?VF_OFFLINE:0);
        return used;
    }
}
void harepath_dir_close(uint64_t ref) {
    DirCursor *it=(DirCursor *)(uintptr_t)ref;
    if (!it) return;
    if (it->block) { finish_fetch(it); CloseHandle(it->h); put_block(it->block); }
    else FindClose(it->h);
    free(it);
}

uint32_t harepath_is_file(const uint8_t *s, size_t n) {
    wchar_t *w=extended(s,n,0);
    if (!w) return 0;
    DWORD a=GetFileAttributesW(w); free(w);
    return a!=INVALID_FILE_ATTRIBUTES && !(a&FILE_ATTRIBUTE_DIRECTORY);
}
// Use a known executable and a fixed argument list. A folder name can
// contain WT command separators and PowerShell metacharacters. Pass it
// exclusively as lpCurrentDirectory, never as part of the command line.
static DWORD terminal_start(const wchar_t *exe,wchar_t *args,const wchar_t *dir,DWORD flags) {
    STARTUPINFOW startup={.cb=sizeof(startup)};
    PROCESS_INFORMATION process={0};
    if (!CreateProcessW(exe,args,NULL,NULL,FALSE,flags,NULL,dir,&startup,&process))
        return GetLastError();
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return 0;
}
uint32_t harepath_terminal(const uint8_t *s,size_t n) {
    wchar_t *dir=absolute_path(s,n);
    if (!dir) return ERROR_INVALID_NAME;
    wchar_t *local=NULL;
    DWORD error=ERROR_FILE_NOT_FOUND;
    if (SUCCEEDED(SHGetKnownFolderPath(&FOLDERID_LocalAppData,KF_FLAG_DONT_VERIFY,NULL,&local))) {
        const wchar_t suffix[]=L"\\Microsoft\\WindowsApps\\wt.exe";
        size_t count=wcslen(local)+sizeof(suffix)/sizeof(*suffix);
        wchar_t *exe=calloc(count,sizeof(*exe));
        if (exe) {
            swprintf(exe,count,L"%ls%ls",local,suffix);
            wchar_t args[]=L"wt.exe -d .";
            error=terminal_start(exe,args,dir,0);
            free(exe);
        }
        CoTaskMemFree(local);
    }
    if (error) {
        wchar_t exe[MAX_PATH+64];
        UINT length=GetSystemDirectoryW(exe,MAX_PATH);
        if (length && length<MAX_PATH) {
            const wchar_t suffix[]=L"\\WindowsPowerShell\\v1.0\\powershell.exe";
            memcpy(exe+length,suffix,sizeof(suffix));
            wchar_t args[]=L"powershell.exe -NoLogo -NoProfile";
            error=terminal_start(exe,args,dir,CREATE_NEW_CONSOLE);
        }
    }
    free(dir);
    return error;
}

uint32_t harepath_launch(const uint8_t *s, size_t n) {
    wchar_t *w = absolute_path(s,n);
    if (!w) return ERROR_INVALID_NAME;
    SHELLEXECUTEINFOW info={0};
    info.cbSize=sizeof(info);
    info.fMask=SEE_MASK_ASYNCOK|SEE_MASK_FLAG_NO_UI;
    info.hwnd=GetActiveWindow();
    info.lpFile=w;
    info.nShow=SW_SHOWNORMAL;
    DWORD code=ShellExecuteExW(&info)?0:GetLastError();
    free(w);
    return code;
}

uint64_t harepath_read_at(const uint8_t *s, size_t n, uint64_t offset, uint8_t *out, size_t cap, HarepathFileInfo *meta) {
    wchar_t *path=extended(s,n,0);
    if (!path || cap>MAXDWORD) { free(path);meta->error=ERROR_INVALID_NAME;return 0; }
    HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,
        OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN|FILE_FLAG_OPEN_NO_RECALL,NULL);
    DWORD code=GetLastError();
    free(path);
    if (file==INVALID_HANDLE_VALUE) { meta->error=code;return 0; }
    BY_HANDLE_FILE_INFORMATION info;
    DWORD got=0;
    if (GetFileType(file)!=FILE_TYPE_DISK || !GetFileInformationByHandle(file,&info)
        || info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_OFFLINE|
                                    FILE_ATTRIBUTE_RECALL_ON_OPEN|FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS))
        meta->error=ERROR_NOT_SUPPORTED;
    else {
        meta->bytes=((uint64_t)info.nFileSizeHigh<<32)|info.nFileSizeLow;
        meta->stamp=((uint64_t)info.ftLastWriteTime.dwHighDateTime<<32)|info.ftLastWriteTime.dwLowDateTime;
        LARGE_INTEGER pos={.QuadPart=(LONGLONG)offset};
        if (offset>meta->bytes || offset>INT64_MAX) meta->error=ERROR_INVALID_PARAMETER;
        else if (offset && !SetFilePointerEx(file,pos,NULL,FILE_BEGIN)) meta->error=GetLastError();
        else if (!ReadFile(file,out,(DWORD)cap,&got,NULL)) meta->error=GetLastError();
    }
    CloseHandle(file);
    return got;
}

uint64_t harepath_read(const uint8_t *s, size_t n, uint8_t *out, size_t cap, HarepathFileInfo *meta) {
    return harepath_read_at(s,n,0,out,cap,meta);
}

// Honor the user's renderer environment. The override only spans window creation.
void harepath_software(uint32_t enable) {
    static BOOL overridden=FALSE;
    if (enable && !GetEnvironmentVariableW(L"BLOOD_UI_PREFER_WARP",NULL,0)) {
        overridden=SetEnvironmentVariableW(L"BLOOD_UI_PREFER_WARP",L"1");
    } else if (!enable && overridden) {
        SetEnvironmentVariableW(L"BLOOD_UI_PREFER_WARP",NULL);
        overridden=FALSE;
    }
}
