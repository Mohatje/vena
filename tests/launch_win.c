// ShellExecuteEx must be able to launch a path with spaces and non-ASCII
// characters. Run only a second instance of this private, windowless probe.
#include "../native/win.h"

uint32_t vena_launch(const uint8_t *,size_t);

int main(int argc,char **argv) {
    wchar_t signal[128];
    if (argc==1) {
        DWORD n=GetEnvironmentVariableW(L"VENA_LAUNCH_PROBE",signal,128);
        if (!n || n>=128) return 1;
        HANDLE parent=OpenEventW(EVENT_MODIFY_STATE,FALSE,signal);
        if (!parent) return 2;
        BOOL ok=SetEvent(parent);
        CloseHandle(parent);
        return ok?0:3;
    }
    if (argc!=2 || strcmp(argv[1],"--parent")) return 4;
    swprintf_s(signal,128,L"Local\\VenaTest-%lu-%llu",GetCurrentProcessId(),GetTickCount64());
    HANDLE event=CreateEventW(NULL,TRUE,FALSE,signal);
    if (!event || GetLastError()==ERROR_ALREADY_EXISTS) return 5;
    wchar_t path[32768];
    DWORD len=GetModuleFileNameW(NULL,path,32768);
    if (!len || len>=32768 || !SetEnvironmentVariableW(L"VENA_LAUNCH_PROBE",signal)) return 6;
    uint8_t name[131072];
    size_t count=utf8(path,name,sizeof(name));
    if (!count || FAILED(OleInitialize(NULL))) return 7;
    DWORD code=vena_launch(name,count);
    DWORD result=code?WAIT_FAILED:WaitForSingleObject(event,15000);
    OleUninitialize();
    CloseHandle(event);
    return result==WAIT_OBJECT_0?0:8;
}
