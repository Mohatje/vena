// Verify both terminal launchers with a real, hidden child process. Substitute
// this executable at the OS boundary so the test never opens a user's shell.
#include "../native/win.h"
#include <assert.h>

static int fallback, calls;
static BOOL WINAPI probe_start(LPCWSTR app,LPWSTR args,LPSECURITY_ATTRIBUTES a,
        LPSECURITY_ATTRIBUTES b,BOOL inherit,DWORD flags,LPVOID env,LPCWSTR cwd,
        LPSTARTUPINFOW startup,LPPROCESS_INFORMATION process) {
    calls++;
    assert(!a && !b && !inherit && !env);
    assert(app && app[1]==L':' && cwd && wcsstr(cwd,L" & ; $"));
    if (calls==1) {
        assert(wcsstr(app,L"\\Microsoft\\WindowsApps\\wt.exe"));
        assert(!wcscmp(args,L"wt.exe -d .") && flags==0);
        if (fallback) { SetLastError(ERROR_FILE_NOT_FOUND); return FALSE; }
    } else {
        assert(calls==2 && fallback);
        assert(wcsstr(app,L"\\WindowsPowerShell\\v1.0\\powershell.exe"));
        assert(!wcscmp(args,L"powershell.exe -NoLogo -NoProfile") && flags==CREATE_NEW_CONSOLE);
    }
    wchar_t self[32768];
    assert(GetModuleFileNameW(NULL,self,32768));
    assert(CreateProcessW(self,args,NULL,NULL,FALSE,CREATE_NO_WINDOW,NULL,cwd,startup,process));
    assert(WaitForSingleObject(process->hProcess,15000)==WAIT_OBJECT_0);
    DWORD code=0;
    assert(GetExitCodeProcess(process->hProcess,&code) && !code);
    return TRUE;
}

#define CreateProcessW probe_start
#include "../native/windows.c"
#undef CreateProcessW

int main(int argc,char **argv) {
    if (argc>1) {
        wchar_t expected[32768],cwd[32768];
        if (!GetEnvironmentVariableW(L"HAREPATH_PROBE_EXPECTED",expected,32768) ||
            !GetCurrentDirectoryW(32768,cwd) || wcscmp(cwd,expected)) return 1;
        if (argc!=3) return 2;
        return (!strcmp(argv[1],"-d") && !strcmp(argv[2],".")) ||
            (!strcmp(argv[1],"-NoLogo") && !strcmp(argv[2],"-NoProfile")) ? 0 : 3;
    }
    wchar_t name[96];
    swprintf(name,96,L"terminal-%lu-\x6f22\x5b57 & ; $([notes]) %%TEMP%%",GetCurrentProcessId());
    assert(CreateDirectoryW(name,NULL));
    wchar_t path[32768];
    assert(GetFullPathNameW(name,32768,path,NULL));
    assert(SetEnvironmentVariableW(L"HAREPATH_PROBE_EXPECTED",path));
    uint8_t bytes[131072];
    size_t n=utf8(path,bytes,sizeof(bytes));
    assert(n && !harepath_terminal(bytes,n) && calls==1);
    calls=0;fallback=1;
    assert(!harepath_terminal(bytes,n) && calls==2);
    assert(harepath_terminal(bytes,n+1)==ERROR_INVALID_NAME);
    assert(RemoveDirectoryW(path));
    puts("Windows Terminal and PowerShell opened the exact Unicode directory in a hidden test child.");
    return 0;
}
