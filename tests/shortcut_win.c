// Isolate the opt-in code from the real keyboard, shell and startup list.
// Build this single translation unit with the normal Win32 test suite.
#include "../native/win.h"
#include <assert.h>

static int bits,launches,masks,next_count,queries;
static BOOL delivery=TRUE;
static wchar_t entry[1024],previous_entry[1024];
static BOOL previous_active,fail_delete,fail_write;
static DWORD writes,removes;
static SHORT test_mod(int key) {
    queries++;
    int bit=key==VK_LWIN?1:key==VK_RWIN?2:key==VK_SHIFT?4:key==VK_CONTROL?8:key==VK_MENU?16:0;
    assert(bit);
    return (bits&bit)?(SHORT)0x8000:0;
}
static LRESULT test_next(HHOOK h,int code,WPARAM event,LPARAM data) {
    (void)h;(void)code;(void)event;(void)data;
    next_count++;
    return 17;
}
static BOOL test_post(HWND h,UINT message,WPARAM wp,LPARAM lp) {
    (void)h;(void)wp;(void)lp;
    if (message==WM_APP+178 && delivery) launches++;
    return delivery;
}
static UINT test_mask(UINT count,INPUT *keys,int size) {
    assert(count==2 && size==sizeof(INPUT));
    assert(keys[0].ki.wVk==0xff && keys[1].ki.wVk==0xff);
    assert(keys[0].ki.dwFlags==0 && keys[1].ki.dwFlags==KEYEVENTF_KEYUP);
    masks++;
    return count;
}
static void check_location(HKEY root,LPCWSTR path,LPCWSTR name) {
    assert(root==HKEY_CURRENT_USER && !wcscmp(path,L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"));
    assert(!wcscmp(name,L"HarepathWinE") || !wcscmp(name,L"VenaWinE"));
}
static LSTATUS test_read(HKEY root,LPCWSTR path,LPCWSTR name,DWORD flags,DWORD *type,void *out,DWORD *size) {
    check_location(root,path,name);
    assert(flags==RRF_RT_REG_SZ && !type);
    const wchar_t *value=!wcscmp(name,L"VenaWinE")?previous_entry:entry;
    if (!value[0]) return ERROR_FILE_NOT_FOUND;
    DWORD length=(DWORD)(wcslen(value)+1)*sizeof(wchar_t);
    if (length>*size) return ERROR_MORE_DATA;
    memcpy(out,value,length);*size=length;
    return 0;
}
static LSTATUS test_write(HKEY root,LPCWSTR path,LPCWSTR name,DWORD type,const void *data,DWORD size) {
    check_location(root,path,name);
    assert(!wcscmp(name,L"HarepathWinE") && type==REG_SZ && size<=sizeof(entry));
    if (fail_write) return ERROR_ACCESS_DENIED;
    memcpy(entry,data,size);
    writes++;
    return 0;
}
static LSTATUS test_delete(HKEY root,LPCWSTR path,LPCWSTR name) {
    check_location(root,path,name);
    if (!wcscmp(name,L"VenaWinE")) {
        if (fail_delete) return ERROR_ACCESS_DENIED;
        previous_entry[0]=0;
    } else entry[0]=0;
    removes++;
    return 0;
}
static HWND test_find(LPCWSTR cls,LPCWSTR name) {
    (void)name;
    return previous_active && !wcscmp(cls,L"Mohatje.Vena.WinE.1")?(HWND)1:NULL;
}
static BOOL test_spawn(LPCWSTR exe,LPWSTR cmd,LPSECURITY_ATTRIBUTES a,LPSECURITY_ATTRIBUTES b,
    BOOL inherit,DWORD flags,LPVOID env,LPCWSTR cwd,LPSTARTUPINFOW start,LPPROCESS_INFORMATION process) {
    (void)a;(void)b;(void)cwd;(void)env;(void)start;(void)process;
    assert(exe && *exe && (!cmd || !wcscmp(entry,cmd)) && !inherit && (flags&CREATE_NO_WINDOW));
    SetLastError(ERROR_ACCESS_DENIED);
    return FALSE;
}
#define GetAsyncKeyState test_mod
#define CallNextHookEx test_next
#define PostMessageW test_post
#define SendInput test_mask
#define RegGetValueW test_read
#define RegSetKeyValueW test_write
#define RegDeleteKeyValueW test_delete
#define FindWindowW test_find
#define CreateProcessW test_spawn
#include "../native/shortcut_win.c"

static LRESULT press_test_key(UINT key,WPARAM kind) {
    KBDLLHOOKSTRUCT k={.vkCode=key};
    return shortcut_key(HC_ACTION,kind,(LPARAM)&k);
}

static void test_upgrade(void) {
    const Shortcut installed={L"C:\\TEST\\Harepath\\Harepath.exe",L"\"C:\\TEST\\Harepath\\Harepath.exe\" --win-e-listen"};
    const wchar_t *base=L"C:\\Test";
    const wchar_t *old=L"\"C:\\Test\\Vena\\Vena.exe\" --win-e-listen";
    entry[0]=0;
    assert(!migrate_sign_in(&installed,base) && !entry[0]); // No opt-in
    wcscpy_s(previous_entry,ARRAYSIZE(previous_entry),L"\"D:\\Vena\\Vena.exe\" --win-e-listen");
    assert(!migrate_sign_in(&installed,base) && !entry[0] && previous_entry[0]);
    wcscpy_s(previous_entry,ARRAYSIZE(previous_entry),old);
    Shortcut portable={L"C:\\Other\\Harepath.exe",L"\"C:\\Other\\Harepath.exe\" --win-e-listen"};
    assert(!migrate_sign_in(&portable,base) && !entry[0] && !wcscmp(previous_entry,old));
    assert(!set_registration(&portable,TRUE));
    assert(migrate_sign_in(&installed,base)==ERROR_ALREADY_EXISTS && !wcscmp(entry,portable.command));
    assert(!set_registration(&portable,FALSE));
    previous_active=TRUE;
    assert(shortcut_status(&installed)==CONFLICT && migrate_sign_in(&installed,base)==ERROR_ALREADY_EXISTS);
    previous_active=FALSE;
    fail_write=TRUE;
    assert(migrate_sign_in(&installed,base)==ERROR_ACCESS_DENIED && !entry[0] && !wcscmp(previous_entry,old));
    fail_write=FALSE;
    fail_delete=TRUE;
    assert(migrate_sign_in(&installed,base)==ERROR_ACCESS_DENIED && !entry[0] && !wcscmp(previous_entry,old));
    fail_delete=FALSE;
    assert(!migrate_sign_in(&installed,base) && !previous_entry[0] && !wcscmp(entry,installed.command));
    assert(!migrate_sign_in(&installed,base) && shortcut_status(&installed)==SIGN_IN);
}

int main(void) {
    assert(shortcut_key(-1,WM_KEYDOWN,0)==17);
    for (bits=0;bits<32;bits++) {
        int initial=launches;
        int reads=queries;
        for (int key=1;key<256;key++) {
            if (key=='E') continue;
            assert(press_test_key(key,WM_KEYDOWN)==17);
            assert(press_test_key(key,WM_KEYUP)==17);
        }
        assert(queries==reads && launches==initial);
        BOOL match=bits>=1 && bits<=3;
        assert(press_test_key('E',WM_KEYDOWN)==(match?1:17));
        assert(press_test_key('E',WM_SYSKEYDOWN)==(match?1:17));
        int was=bits;
        bits=0; // release Win first
        assert(press_test_key('E',WM_SYSKEYUP)==(match?1:17));
        assert(press_test_key('E',WM_KEYUP)==17);
        assert(launches==initial+match && !handling_e);
        bits=was;
    }
    assert(masks==3 && launches==3 && next_count>16000);
    delivery=FALSE;
    bits=1;
    assert(press_test_key('E',WM_KEYDOWN)==17 && !handling_e);
    assert(masks==3 && launches==3);

    Shortcut here={0};
    assert(!shortcut_target(&here));
    assert(here.command[0]=='"' && !wcsncmp(here.command+1,here.exe,wcslen(here.exe)));
    assert(!wcscmp(here.command+wcslen(here.exe)+1,L"\" --win-e-listen"));
    assert(harepath_win_e(STATUS)==0);
    assert(harepath_win_e(ENABLE)==ERROR_ACCESS_DENIED);
    assert(!entry[0] && writes==1 && removes==1); // rolled back failed start
    assert(!set_registration(&here,TRUE) && !set_registration(&here,TRUE));
    assert(writes==2 && shortcut_status(&here)==SIGN_IN);
    assert(!harepath_win_e(SUSPEND) && shortcut_status(&here)==SIGN_IN);
    assert(harepath_win_e(RESUME)==ERROR_ACCESS_DENIED && shortcut_status(&here)==SIGN_IN);
    assert(!harepath_win_e(UNINSTALL) && !entry[0] && removes==2);
    assert(!harepath_win_e(DISABLE) && !harepath_win_e(RESUME) && !entry[0]);
    wcscpy_s(entry,ARRAYSIZE(entry),L"\"C:\\A different copy\\Harepath.exe\" --win-e-listen");
    assert(harepath_win_e(STATUS)==CONFLICT && harepath_win_e(ENABLE)==ERROR_ALREADY_EXISTS);
    assert(harepath_win_e(DISABLE)==ERROR_ALREADY_EXISTS && harepath_win_e(UNINSTALL)==ERROR_ALREADY_EXISTS);
    assert(entry[0] && writes==2 && removes==2);
    test_upgrade();
    puts("Win+E: 32 modifier combinations, repeat and release, opt-in, rollback and ownership passed");
    return 0;
}
