// Optional, per-user Win+E support. The listener is started explicitly or
// by this copy's Run entry. It has a tray icon, no GPU, and no preference
// writes. The normal file manager never installs a keyboard hook.
#include "win.h"
#include <wchar.h>

enum { STATUS, ENABLE, DISABLE, LISTEN, UNINSTALL, SUSPEND, RESUME, UPGRADE_MSI };
enum { ACTIVE=1, SIGN_IN=2, CONFLICT=4 };
enum { LAUNCH=WM_APP+178, TRAY=WM_APP+179, STOP=WM_APP+180, KEY_ID=710 };
static const wchar_t value_name[]=L"HarepathWinE";
static const wchar_t previous_name[]=L"VenaWinE";
static const wchar_t previous_class[]=L"Mohatje.Vena.WinE.1";
static const wchar_t key_path[]=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t window_class[]=L"Mohatje.Harepath.WinE.1";
static const wchar_t ready_flag[]=L"HarepathWinEReady";
static const wchar_t single_instance[]=L"Local\\Mohatje.Harepath.WinE.1";

typedef struct {
    wchar_t exe[MAX_PATH+1];
    wchar_t command[MAX_PATH+1];
} Shortcut;
static Shortcut target;
static HWND owner;
static UINT tray_restart;
static NOTIFYICONDATAW icon;
static BOOL registered;
static HANDLE hook_thread;
static DWORD hook_id;
static BOOL handling_e;
static DWORD hook_error;

static DWORD shortcut_target(Shortcut *to) {
    DWORD n=GetModuleFileNameW(NULL,to->exe,MAX_PATH+1);
    if (!n) return GetLastError();
    const wchar_t tail[]=L"\" --win-e-listen";
    if (n+1+ARRAYSIZE(tail)>ARRAYSIZE(to->command)) return ERROR_FILENAME_EXCED_RANGE;
    to->command[0]=L'"';
    memcpy(to->command+1,to->exe,n*sizeof(wchar_t));
    memcpy(to->command+1+n,tail,sizeof(tail));
    return ERROR_SUCCESS;
}

// Never replace an unrelated value or remove another portable copy's entry.
static DWORD read_entry(LPCWSTR name,LPCWSTR command,DWORD *state) {
    wchar_t old[MAX_PATH+1];
    DWORD size=sizeof(old);
    LSTATUS result=RegGetValueW(HKEY_CURRENT_USER,key_path,name,RRF_RT_REG_SZ,NULL,old,&size);
    *state=0;
    if (result==ERROR_FILE_NOT_FOUND || result==ERROR_PATH_NOT_FOUND) return ERROR_SUCCESS;
    if (result!=ERROR_SUCCESS) return (DWORD)result;
    *state=(size==(wcslen(command)+1)*sizeof(wchar_t) &&
        CompareStringOrdinal(old,-1,command,-1,TRUE)==CSTR_EQUAL) ? SIGN_IN : CONFLICT;
    return ERROR_SUCCESS;
}

static DWORD registration(const Shortcut *to,DWORD *state) {
    return read_entry(value_name,to->command,state);
}

static DWORD set_registration(const Shortcut *to,BOOL enable) {
    DWORD state=0;
    DWORD error=registration(to,&state);
    if (error) return error;
    if (state==CONFLICT) return ERROR_ALREADY_EXISTS;
    if (!!state==!!enable) return ERROR_SUCCESS;
    if (!enable) {
        LSTATUS rc=RegDeleteKeyValueW(HKEY_CURRENT_USER,key_path,value_name);
        return rc==ERROR_FILE_NOT_FOUND?ERROR_SUCCESS:(DWORD)rc;
    }
    return (DWORD)RegSetKeyValueW(HKEY_CURRENT_USER,key_path,value_name,REG_SZ,to->command,
        (DWORD)((wcslen(to->command)+1)*sizeof(wchar_t)));
}

// Called only by the per-user MSI after it has replaced a related product.
// Transfer an opt-in only between the two known installer destinations.
// A portable copy, a different command, or another running listener wins.
static DWORD migrate_sign_in(const Shortcut *to,LPCWSTR base) {
    wchar_t current[MAX_PATH+1],previous[MAX_PATH+1];
    const wchar_t old_tail[]=L"\\Vena\\Vena.exe\" --win-e-listen";
    const wchar_t new_tail[]=L"\\Harepath\\Harepath.exe";
    size_t n=wcslen(base);
    if (!n || n+1+ARRAYSIZE(old_tail)>ARRAYSIZE(previous) ||
        n+ARRAYSIZE(new_tail)>ARRAYSIZE(current)) return ERROR_FILENAME_EXCED_RANGE;
    memcpy(current,base,n*sizeof(wchar_t));
    memcpy(current+n,new_tail,sizeof(new_tail));
    if (CompareStringOrdinal(current,-1,to->exe,-1,TRUE)!=CSTR_EQUAL) return 0;
    previous[0]=L'"';
    memcpy(previous+1,base,n*sizeof(wchar_t));
    memcpy(previous+1+n,old_tail,sizeof(old_tail));
    DWORD old=0,state=0;
    DWORD error=read_entry(previous_name,previous,&old);
    if (error || old!=SIGN_IN) return error;
    error=registration(to,&state);
    if (error) return error;
    if (state==CONFLICT || FindWindowW(previous_class,NULL) || FindWindowW(window_class,NULL))
        return ERROR_ALREADY_EXISTS;
    error=set_registration(to,TRUE);
    if (error) return error;
    // Re-check ownership before deleting. Never drop the old registration
    // on a failed write or keep two entries on a failed delete.
    error=read_entry(previous_name,previous,&old);
    if (!error && old!=SIGN_IN) error=ERROR_ALREADY_EXISTS;
    if (!error) error=(DWORD)RegDeleteKeyValueW(HKEY_CURRENT_USER,key_path,previous_name);
    if (error && !state) set_registration(to,FALSE);
    return error;
}

static DWORD upgrade_sign_in(const Shortcut *to) {
    PWSTR base=NULL;
    HRESULT result=SHGetKnownFolderPath(&FOLDERID_LocalAppData,KF_FLAG_DONT_VERIFY,NULL,&base);
    DWORD rc=SUCCEEDED(result)?migrate_sign_in(to,base):HRESULT_CODE(result);
    CoTaskMemFree(base);
    return rc;
}

static DWORD spawn(const Shortcut *to,BOOL listener,HANDLE *child) {
    STARTUPINFOW start={.cb=sizeof(start)};
    PROCESS_INFORMATION process={0};
    wchar_t command[MAX_PATH+1];
    if (listener) memcpy(command,to->command,sizeof(command));
    if (!CreateProcessW(to->exe,listener?command:NULL,NULL,NULL,FALSE,CREATE_NO_WINDOW,
                        NULL,NULL,&start,&process)) return GetLastError();
    CloseHandle(process.hThread);
    if (child) *child=process.hProcess;
    else CloseHandle(process.hProcess);
    return ERROR_SUCCESS;
}

static BOOL modifier(int key) {return (GetAsyncKeyState(key)&0x8000)!=0;}

// Windows normally owns this shortcut. If RegisterHotKey cannot reserve it,
// a dedicated message thread filters just E with an unmodified Windows key.
// Do not translate keys, retain input, start processes or access disk here.
static LRESULT CALLBACK shortcut_key(int code,WPARAM event,LPARAM data) {
    if (code==HC_ACTION && ((KBDLLHOOKSTRUCT *)data)->vkCode=='E') {
        if (event==WM_KEYUP || event==WM_SYSKEYUP) {
            if (handling_e) {handling_e=FALSE;return 1;}
        } else if (event==WM_KEYDOWN || event==WM_SYSKEYDOWN) {
            if (handling_e) return 1; // Ignore repeats until the matching up.
            if ((modifier(VK_LWIN) || modifier(VK_RWIN)) &&
                !modifier(VK_SHIFT) && !modifier(VK_MENU) && !modifier(VK_CONTROL) &&
                PostMessageW(owner,LAUNCH,0,0)) {
                handling_e=TRUE;
                // The shell must not treat a consumed chord as a bare Win
                // press and open Start. This inert pair has no text mapping.
                INPUT mask[2]={{.type=INPUT_KEYBOARD,.ki={.wVk=0xff}},
                    {.type=INPUT_KEYBOARD,.ki={.wVk=0xff,.dwFlags=KEYEVENTF_KEYUP}}};
                SendInput(2,mask,sizeof(INPUT));
                return 1;
            }
        }
    }
    return CallNextHookEx(NULL,code,event,data);
}

static DWORD WINAPI shortcut_pump(void *ready) {
    MSG msg;
    PeekMessageW(&msg,NULL,WM_USER,WM_USER,PM_NOREMOVE);
    HHOOK hook=SetWindowsHookExW(WH_KEYBOARD_LL,shortcut_key,GetModuleHandleW(NULL),0);
    hook_error=hook?ERROR_SUCCESS:GetLastError();
    SetEvent((HANDLE)ready);
    if (!hook) return 0;
    while (GetMessageW(&msg,NULL,0,0)>0) DispatchMessageW(&msg);
    UnhookWindowsHookEx(hook);
    return 0;
}

static DWORD bind_shortcut(void) {
    registered=RegisterHotKey(owner,KEY_ID,MOD_WIN|MOD_NOREPEAT,'E');
    if (registered) return ERROR_SUCCESS;
    HANDLE ready=CreateEventW(NULL,TRUE,FALSE,NULL);
    if (!ready) return GetLastError();
    hook_thread=CreateThread(NULL,0,shortcut_pump,ready,0,&hook_id);
    DWORD rc=hook_thread?ERROR_SUCCESS:GetLastError();
    if (hook_thread) {
        DWORD wait=WaitForSingleObject(ready,5000);
        rc=wait==WAIT_OBJECT_0?hook_error:ERROR_TIMEOUT;
    }
    CloseHandle(ready);
    return rc;
}

static void unbind_shortcut(void) {
    if (registered) {UnregisterHotKey(owner,KEY_ID);registered=FALSE;}
    if (hook_thread) {
        PostThreadMessageW(hook_id,WM_QUIT,0,0);
        WaitForSingleObject(hook_thread,3000);
        CloseHandle(hook_thread);
        hook_thread=NULL;
    }
    handling_e=FALSE;
}

static void open_harepath(void) {
    if (!spawn(&target,FALSE,NULL)) return;
    // A portable copy may have been moved. Give Win+E back immediately.
    unbind_shortcut();
    set_registration(&target,FALSE);
    MessageBoxW(owner,L"Harepath could not open. Win+E has been returned to File Explorer.",
                L"Harepath",MB_OK|MB_ICONWARNING);
    DestroyWindow(owner);
}

static void tray_menu(void) {
    HMENU menu=CreatePopupMenu();
    if (!menu) return;
    AppendMenuW(menu,MF_STRING,1,L"Open &Harepath\tWin+E");
    AppendMenuW(menu,MF_SEPARATOR,0,NULL);
    AppendMenuW(menu,MF_STRING,2,L"&Restore File Explorer and stop at sign-in");
    SetMenuDefaultItem(menu,1,FALSE);
    POINT at={0};
    GetCursorPos(&at);
    SetForegroundWindow(owner);
    UINT id=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON|TPM_NONOTIFY,at.x,at.y,0,owner,NULL);
    DestroyMenu(menu);
    PostMessageW(owner,WM_NULL,0,0);
    if (id==1) open_harepath();
    if (id==2) {
        DWORD rc=set_registration(&target,FALSE);
        if (rc && rc!=ERROR_ALREADY_EXISTS) {
            MessageBoxW(owner,L"Startup could not be changed. Win+E will be restored for this session.",
                        L"Harepath",MB_OK|MB_ICONWARNING);
        }
        DestroyWindow(owner);
    }
}

static LRESULT CALLBACK tray_proc(HWND window,UINT message,WPARAM wp,LPARAM lp) {
    if (tray_restart && message==tray_restart) {
        if (!Shell_NotifyIconW(NIM_ADD,&icon)) DestroyWindow(window);
        return 0;
    }
    switch (message) {
    case WM_HOTKEY: if (wp==KEY_ID) open_harepath();return 0;
    case LAUNCH: open_harepath();return 0;
    case TRAY:
        if (lp==WM_RBUTTONUP || lp==WM_CONTEXTMENU) tray_menu();
        else if (lp==WM_LBUTTONDBLCLK || lp==NIN_KEYSELECT) open_harepath();
        return 0;
    case WM_QUERYENDSESSION: return TRUE;
    case WM_ENDSESSION: if (wp) DestroyWindow(window);return 0;
    case STOP: case WM_CLOSE: DestroyWindow(window);return 0;
    case WM_DESTROY:
        RemovePropW(window,ready_flag);
        unbind_shortcut();
        Shell_NotifyIconW(NIM_DELETE,&icon);
        PostQuitMessage(0);
        return 0;
    default: return DefWindowProcW(window,message,wp,lp);
    }
}

static DWORD listen_shortcut(void) {
    DWORD state=0;
    DWORD rc=registration(&target,&state);
    if (rc || state!=SIGN_IN) return rc?rc:ERROR_CANCELLED;
    if (FindWindowW(previous_class,NULL)) return ERROR_ALREADY_EXISTS;
    HANDLE lock=CreateMutexW(NULL,FALSE,single_instance);
    if (!lock) return GetLastError();
    if (GetLastError()==ERROR_ALREADY_EXISTS) {CloseHandle(lock);return ERROR_ALREADY_EXISTS;}
    const WNDCLASSW cls={.lpfnWndProc=tray_proc,.hInstance=GetModuleHandleW(NULL),.lpszClassName=window_class};
    if (!RegisterClassW(&cls)) {rc=GetLastError();goto done;}
    owner=CreateWindowExW(WS_EX_TOOLWINDOW,window_class,target.exe,WS_POPUP,0,0,0,0,NULL,NULL,cls.hInstance,NULL);
    if (!owner) {rc=GetLastError();goto done;}
    tray_restart=RegisterWindowMessageW(L"TaskbarCreated");
    icon.cbSize=sizeof(icon);
    icon.hWnd=owner;
    icon.uID=1;
    icon.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE;
    icon.uCallbackMessage=TRAY;
    icon.hIcon=(HICON)LoadImageW(cls.hInstance,MAKEINTRESOURCEW(101),IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_SHARED);
    if (!icon.hIcon) icon.hIcon=LoadIconW(NULL,IDI_APPLICATION);
    wcscpy_s(icon.szTip,ARRAYSIZE(icon.szTip),L"Harepath  •  Win+E enabled. Right-click to restore File Explorer.");
    // Explorer may still be starting at sign-in. Never take the shortcut
    // without a visible way to turn it off.
    for (unsigned attempt=0;!Shell_NotifyIconW(NIM_ADD,&icon);++attempt) {
        if (attempt>=15) {rc=ERROR_NOT_READY;goto done;}
        Sleep(200);
    }
    rc=registration(&target,&state);
    if (rc || state!=SIGN_IN) {rc=ERROR_CANCELLED;goto done;}
    rc=bind_shortcut();
    if (rc) goto done;
    if (!SetPropW(owner,ready_flag,(HANDLE)(UINT_PTR)(registered?1:2))) {rc=GetLastError();goto done;}
    MSG msg;
    while (GetMessageW(&msg,NULL,0,0)>0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
done:
    if (owner && IsWindow(owner)) DestroyWindow(owner);
    owner=NULL;
    CloseHandle(lock);
    return rc;
}

static DWORD shortcut_status(const Shortcut *to) {
    DWORD state=0;
    if (registration(to,&state) || FindWindowW(previous_class,NULL)) return CONFLICT;
    HWND h=FindWindowW(window_class,to->exe);
    if (h) {
        UINT_PTR ready=(UINT_PTR)GetPropW(h,ready_flag);
        if (ready) state|=ACTIVE;
        if (ready==2) state|=8;
    } else if (FindWindowW(window_class,NULL)) state|=CONFLICT;
    return state;
}

static DWORD start_shortcut(const Shortcut *to) {
    DWORD state=shortcut_status(to);
    if (state&CONFLICT) return ERROR_ALREADY_EXISTS;
    DWORD rc=set_registration(to,TRUE);
    if (rc || (state&ACTIVE)) return rc;
    HANDLE process=NULL;
    rc=spawn(to,TRUE,&process);
    if (!rc) {
        rc=ERROR_TIMEOUT;
        for (int i=0;i<240;i++) {
            DWORD wait=WaitForSingleObject(process,25);
            if (shortcut_status(to)&ACTIVE) {rc=ERROR_SUCCESS;break;}
            if (wait==WAIT_OBJECT_0) {
                DWORD code=0;
                GetExitCodeProcess(process,&code);
                rc=code?code:ERROR_NOT_READY;
                break;
            }
        }
        CloseHandle(process);
    }
    if (rc && !(state&SIGN_IN)) set_registration(to,FALSE);
    return rc;
}

static DWORD stop_shortcut(const Shortcut *to,BOOL remove) {
    DWORD rc=remove?set_registration(to,FALSE):0;
    HWND h=FindWindowW(window_class,to->exe);
    if (h) {
        DWORD id=0;
        GetWindowThreadProcessId(h,&id);
        HANDLE process=OpenProcess(SYNCHRONIZE,FALSE,id);
        PostMessageW(h,STOP,0,0);
        if (process) {
            if (WaitForSingleObject(process,4200)!=WAIT_OBJECT_0) rc=ERROR_TIMEOUT;
            CloseHandle(process);
        }
    }
    return rc;
}

uint32_t harepath_win_e(uint32_t action) {
    DWORD rc=shortcut_target(&target);
    if (rc) return action==STATUS?CONFLICT:rc;
    switch (action) {
    case STATUS: return shortcut_status(&target);
    case ENABLE: return start_shortcut(&target);
    case DISABLE: return stop_shortcut(&target,TRUE);
    case LISTEN: return listen_shortcut();
    case UNINSTALL: return stop_shortcut(&target,TRUE);
    case SUSPEND: return stop_shortcut(&target,FALSE);
    case UPGRADE_MSI:
        rc=upgrade_sign_in(&target);
        if (rc) return rc;
        // fall through
    case RESUME: return (shortcut_status(&target)&SIGN_IN)?start_shortcut(&target):0;
    default: return ERROR_INVALID_PARAMETER;
    }
}
