// ShellExecuteEx must be able to launch a path with spaces and non-ASCII
// characters. Run only a second instance of this private, windowless probe.
#include "../native/shortcut_win.c"

uint32_t harepath_launch(const uint8_t *,size_t);

int main(int argc,char **argv) {
    wchar_t signal[128];
    if (argc==2 && !strcmp(argv[1],"--win-e-listen")) return 21; // Never bind a shortcut in this probe.
    if (argc==1) {
        DWORD n=GetEnvironmentVariableW(L"HAREPATH_LAUNCH_PROBE",signal,128);
        if (!n || n>=128) return 1;
        HANDLE parent=OpenEventW(EVENT_MODIFY_STATE,FALSE,signal);
        if (!parent) return 2;
        BOOL ok=SetEvent(parent);
        CloseHandle(parent);
        return ok?0:3;
    }
    if (argc!=2 || strcmp(argv[1],"--parent")) return 4;
    swprintf_s(signal,128,L"Local\\HarepathTest-%lu-%llu",GetCurrentProcessId(),GetTickCount64());
    HANDLE event=CreateEventW(NULL,TRUE,FALSE,signal);
    if (!event || GetLastError()==ERROR_ALREADY_EXISTS) return 5;
    wchar_t path[32768];
    DWORD len=GetModuleFileNameW(NULL,path,32768);
    if (!len || len>=32768 || !SetEnvironmentVariableW(L"HAREPATH_LAUNCH_PROBE",signal)) return 6;
    uint8_t name[131072];
    size_t count=utf8(path,name,sizeof(name));
    if (!count || FAILED(OleInitialize(NULL))) return 7;
    DWORD code=harepath_launch(name,count);
    DWORD result=code?WAIT_FAILED:WaitForSingleObject(event,15000);
    OleUninitialize();
    if (result!=WAIT_OBJECT_0 || !ResetEvent(event)) return 8;
    // The listener must open the home folder with no arguments, even
    // when the user profile or portable directory contains spaces.
    Shortcut self={0};
    if (shortcut_target(&self)) return 9;
    for (int listener=0; listener<=1; ++listener) {
        HANDLE child=NULL;
        if (spawn(&self,listener,&child)) return 10;
        DWORD status=0;
        BOOL ok=WaitForSingleObject(child,10000)==WAIT_OBJECT_0 && GetExitCodeProcess(child,&status);
        CloseHandle(child);
        if (!ok || status!=(listener?21u:0u)) return 11+listener;
    }
    result=WaitForSingleObject(event,0);
    CloseHandle(event);
    return result==WAIT_OBJECT_0?0:13;
}
