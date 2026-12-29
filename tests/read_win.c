// Feed whole directory blocks to the real cursor. Deliberately pause
// the consumer, inject an error after a valid prefix, and close cursors
// at different points in flight. No file on disk is touched here.
#include "../native/win.h"
#include <assert.h>

typedef struct {
    HANDLE handle;
    unsigned next,count;
    DWORD error;
    volatile LONG busy;
} Source;
enum { CURSORS=10 };
static Source sources[CURSORS];
static BOOL fail_work;
static PTP_WORK WINAPI make_work(PTP_WORK_CALLBACK cb,PVOID ctx,PTP_CALLBACK_ENVIRON env) {
    return fail_work?NULL:CreateThreadpoolWork(cb,ctx,env);
}
static UINT WINAPI drive(LPCWSTR path) {
    return *path==L'X'?DRIVE_FIXED:DRIVE_REMOTE;
}
static BOOL WINAPI fetch(HANDLE handle,FILE_INFO_BY_HANDLE_CLASS info,LPVOID dst,DWORD size) {
    assert(info==FileFullDirectoryInfo && size>=sizeof(FILE_FULL_DIR_INFO));
    Source *s=NULL;
    for (unsigned i=0;i<CURSORS;i++) if (handle==sources[i].handle) s=sources+i;
    assert(s && InterlockedIncrement(&s->busy)==1);
    unsigned id=s->next++;
    if (id%13==3) SwitchToThread();
    if (id>=s->count) {
        assert(InterlockedDecrement(&s->busy)==0);
        SetLastError(s->error);
        return FALSE;
    }
    FILE_FULL_DIR_INFO *d=dst;
    memset(d,0,sizeof(*d));
    d->FileNameLength=sizeof(wchar_t);
    d->FileName[0]=(wchar_t)('a'+id%26);
    d->EndOfFile.QuadPart=id;
    d->LastWriteTime.QuadPart=40000+id;
    assert(InterlockedDecrement(&s->busy)==0);
    return TRUE;
}
#define GetFileInformationByHandleEx fetch
#define CreateThreadpoolWork make_work
#define GetDriveTypeW drive
#include "../native/windows.c"

static DirCursor *open_cursor(unsigned id, unsigned count, DWORD error, wchar_t drive_letter) {
    Source *s=sources+id;
    DirCursor *it=calloc(1,sizeof(*it));
    assert(it);
    s->count=count;
    s->next=0;
    s->error=error;
    it->h=s->handle;
    it->drive=drive_letter;
    it->block=take_block();
    assert(it->block && fetch(it->h,FileFullDirectoryInfo,it->block,BLOCK_BYTES));
    return it;
}
static void check(DirCursor *it,unsigned first,unsigned end) {
    uint8_t bytes[8];
    HarepathFileInfo meta={0};
    for (unsigned i=first;i<end;i++) {
        assert(harepath_dir_next((uintptr_t)it,&meta,bytes,sizeof(bytes))==1);
        assert(meta.error==0 && bytes[0]=='a'+i%26 && meta.bytes==i && meta.stamp==40000+i);
        if (i%7==5) SwitchToThread();
    }
}
static void finish(DirCursor *it,DWORD error) {
    uint8_t bytes[8];
    HarepathFileInfo meta={0};
    for (int i=0;i<2;++i) {
        assert(!harepath_dir_next((uintptr_t)it,&meta,bytes,sizeof(bytes)));
        assert(meta.error==(error==ERROR_NO_MORE_FILES?0:error));
    }
}
int main(void) {
    // All handles stay unique throughout a round. A request can still
    // be finishing on another cursor while one is already closed.
    for (unsigned trial=0;trial<64;trial++) {
        DirCursor *it[CURSORS];
        fail_work=trial==1;
        for (unsigned i=0;i<CURSORS;i++) {
            sources[i].handle=CreateEventW(NULL,FALSE,FALSE,NULL);
            assert(sources[i].handle);
        }
        for (unsigned i=0;i<CURSORS;i++) {
            it[i]=open_cursor(i,47+trial,(i&1)?ERROR_NOT_READY:ERROR_NO_MORE_FILES,i==0?L'R':L'X');
            for (unsigned j=0;j<i;j++) assert(it[i]->block!=it[j]->block);
            check(it[i],0,6);
            assert(!!it[i]->queue==(!fail_work && (i==1 || i==2)));
        }
        assert(active_readers==(fail_work?0:2));
        if (trial%8==0) Sleep(2);
        for (unsigned i=0;i<CURSORS;i++) {
            Source *s=sources+i;
            unsigned end=(trial+i)%3==0?6+trial%37:s->count;
            check(it[i],6,end);
            if (end==s->count) finish(it[i],s->error);
            harepath_dir_close((uintptr_t)it[i]);
            assert(s->busy==0 && s->next>=end && s->next<=end+BLOCK_COUNT);
        }
        assert(!active_readers);
        for (unsigned i=0;i<SPARES;i++) assert(!leased[i]);
    }
    puts("Directory read-ahead passed ordered reads, cancellation, limits, fallback and error checks.");
    return 0;
}
