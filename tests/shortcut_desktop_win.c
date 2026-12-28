// End-to-end test, called by package_release.py ONLY in a new GitHub VM.
// Exercise the installed listener on the disposable interactive desktop.
// Never bind a shortcut, change registration, or send keys on developer PCs.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <wchar.h>

typedef struct {
    const wchar_t *exe;
    HWND app;
    unsigned windows, explorer;
} Screen;

static BOOL CALLBACK check_window(HWND hwnd, LPARAM context) {
    if (!IsWindowVisible(hwnd) || GetWindow(hwnd,GW_OWNER)) return TRUE;
    Screen *s=(Screen *)context;
    wchar_t cls[128];
    if (GetClassNameW(hwnd,cls,128) && !wcscmp(cls,L"CabinetWClass")) s->explorer++;
    DWORD pid;
    GetWindowThreadProcessId(hwnd,&pid);
    HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
    if (!process) return TRUE;
    wchar_t path[MAX_PATH+1];
    DWORD size=ARRAYSIZE(path);
    if (QueryFullProcessImageNameW(process,0,path,&size) &&
        CompareStringOrdinal(path,-1,s->exe,-1,TRUE)==CSTR_EQUAL) {
        s->app=hwnd;
        s->windows++;
    }
    CloseHandle(process);
    return TRUE;
}

static Screen inventory(const wchar_t *exe) {
    Screen result={.exe=exe};
    EnumWindows(check_window,(LPARAM)&result);
    return result;
}

static BOOL on_runner(const wchar_t *name,const wchar_t *value) {
    wchar_t actual[64];
    DWORD count=GetEnvironmentVariableW(name,actual,ARRAYSIZE(actual));
    return count && count<ARRAYSIZE(actual) && !wcscmp(actual,value);
}

static BOOL system_action(HWND app,WPARAM action,BOOL maximized,BOOL minimized) {
    if (!PostMessageW(app,WM_SYSCOMMAND,action,0)) return FALSE;
    for (unsigned i=0;i<100;i++) {
        Sleep(40);
        if (IsWindow(app) && !!IsZoomed(app)==maximized && !!IsIconic(app)==minimized) return TRUE;
    }
    return FALSE;
}

int wmain(int argc,wchar_t **argv) {
    if (argc!=2 || !on_runner(L"GITHUB_ACTIONS",L"true") ||
        !on_runner(L"RUNNER_ENVIRONMENT",L"github-hosted") ||
        !on_runner(L"RUNNER_OS",L"Windows") || !on_runner(L"HAREPATH_TEST",L"1")) return 1;
    HWND listener=FindWindowW(L"Mohatje.Harepath.WinE.1",argv[1]);
    if (!listener || !GetPropW(listener,L"HarepathWinEReady") || !FindWindowW(L"Shell_TrayWnd",NULL)) return 2;
    Screen before=inventory(argv[1]);
    if (before.windows) return 3;
    INPUT chord[]={
        {.type=INPUT_KEYBOARD,.ki={.wVk=VK_LWIN,.dwFlags=KEYEVENTF_EXTENDEDKEY}},
        {.type=INPUT_KEYBOARD,.ki={.wVk='E'}},
        {.type=INPUT_KEYBOARD,.ki={.wVk='E',.dwFlags=KEYEVENTF_KEYUP}},
        {.type=INPUT_KEYBOARD,.ki={.wVk=VK_LWIN,.dwFlags=KEYEVENTF_EXTENDEDKEY|KEYEVENTF_KEYUP}}
    };
    if (SendInput(ARRAYSIZE(chord),chord,sizeof(INPUT))!=ARRAYSIZE(chord)) return 4;
    Screen after=before;
    for (unsigned i=0;i<200 && !after.app;i++) {Sleep(60);after=inventory(argv[1]);}
    Sleep(400);
    after=inventory(argv[1]);
    printf("Win+E opened %u Harepath window(s), Explorer count %u -> %u\n",after.windows,before.explorer,after.explorer);
    if (!after.app) return 5;
    DWORD pid;
    GetWindowThreadProcessId(after.app,&pid);
    HANDLE child=OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
    if (!child) return 6;
    BOOL ok=after.windows==1 && after.explorer==before.explorer &&
        system_action(after.app,SC_MAXIMIZE,TRUE,FALSE) &&
        system_action(after.app,SC_RESTORE,FALSE,FALSE) &&
        system_action(after.app,SC_MINIMIZE,FALSE,TRUE) &&
        system_action(after.app,SC_RESTORE,FALSE,FALSE);
    DWORD code=0;
    BOOL closed=PostMessageW(after.app,WM_CLOSE,0,0) &&
        WaitForSingleObject(child,12000)==WAIT_OBJECT_0 && GetExitCodeProcess(child,&code) && !code;
    CloseHandle(child);
    if (!closed || !ok) return closed?7:8;
    puts("Installed Harepath maximized, restored, minimized, restored and closed cleanly.");
    return 0;
}
