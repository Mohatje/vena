#pragma once

// Start on the fourth block of a local listing. Short lookups and
// autocomplete usually finish synchronously. A cursor owns its directory
// handle and consumes entries in enumeration order, including on errors.
enum { BLOCK_COUNT = 4 };
typedef struct {
    SRWLOCK lock;
    CONDITION_VARIABLE ready;
    HANDLE handle;
    PTP_WORK work;
    unsigned current, end;
    BOOL running, stop;
    DWORD error;
    uint8_t *blocks[BLOCK_COUNT];
    _Alignas(8) uint8_t extra[BLOCK_BYTES*(BLOCK_COUNT-1)];
} ReadAhead;
typedef struct {
    HANDLE h;
    WIN32_FIND_DATAW data;
    int first;
    uint8_t *block;
    DWORD offset;
    wchar_t drive;
    DWORD reads;
    ReadAhead *queue;
} DirCursor;

// Reuse up to 448 KiB across simultaneous folder and subtree scans.
// A paused cursor never makes the next one wait for its memory.
enum { SPARES = 8 };
static _Alignas(8) uint8_t shared_block[SPARES][BLOCK_BYTES];
static volatile LONG leased[SPARES];
static uint8_t *take_block(void) {
    for (unsigned i=0;i<SPARES;i++)
        if (!InterlockedCompareExchange(&leased[i],1,0)) return shared_block[i];
    return malloc(BLOCK_BYTES);
}
static void put_block(uint8_t *p) {
    for (unsigned i=0;i<SPARES;i++) {
        if (p==shared_block[i]) {InterlockedExchange(&leased[i],0);return;}
    }
    free(p);
}

// Two readers can overlap in a split window. Extra scans stay synchronous.
static volatile LONG active_readers;

static DWORD read_block(HANDLE handle, uint8_t *block) {
    return GetFileInformationByHandleEx(handle, FileFullDirectoryInfo, block, BLOCK_BYTES)
        ? ERROR_SUCCESS : GetLastError();
}

// One producer per cursor. The consumer keeps ownership of its current
// buffer until it advances. A full ring returns the thread to the pool,
// even if a paged search leaves the cursor parked for a while.
static VOID CALLBACK fill_blocks(PTP_CALLBACK_INSTANCE instance, PVOID owner, PTP_WORK work) {
    (void)instance;
    (void)work;
    ReadAhead *q=owner;
    AcquireSRWLockExclusive(&q->lock);
    // [current,end) includes the block being examined by the caller.
    while (!q->stop && !q->error && q->end-q->current<BLOCK_COUNT) {
        uint8_t *target=q->blocks[q->end%BLOCK_COUNT];
        ReleaseSRWLockExclusive(&q->lock);
        DWORD result=read_block(q->handle,target);
        AcquireSRWLockExclusive(&q->lock);
        if (result) q->error=result;
        else q->end++;
        WakeConditionVariable(&q->ready);
    }
    q->running=FALSE;
    ReleaseSRWLockExclusive(&q->lock);
}

static void start_reading(DirCursor *it) {
    wchar_t root[]={it->drive,L':',L'\\',0};
    if (GetDriveTypeW(root)!=DRIVE_FIXED) return;
    if (InterlockedIncrement(&active_readers)<=2) {
        ReadAhead *q=malloc(sizeof(*q));
        if (q) {
            memset(q,0,offsetof(ReadAhead,extra));
            q->work=CreateThreadpoolWork(fill_blocks,q,NULL);
            if (q->work) {
                InitializeSRWLock(&q->lock);
                InitializeConditionVariable(&q->ready);
                q->handle=it->h;
                q->blocks[0]=it->block;
                for (unsigned i=1;i<BLOCK_COUNT;i++)
                    q->blocks[i]=q->extra+(i-1)*BLOCK_BYTES;
                q->end=1;
                q->running=TRUE;
                it->queue=q;
                SubmitThreadpoolWork(q->work);
                return;
            }
            free(q);
        }
    }
    InterlockedDecrement(&active_readers);
}

static DWORD advance(DirCursor *it) {
    ReadAhead *q=it->queue;
    if (!q) {
        DWORD result=read_block(it->h,it->block);
        if (!result && ++it->reads==3 && it->drive) start_reading(it);
        return result;
    }
    AcquireSRWLockExclusive(&q->lock);
    if (q->current!=q->end) q->current++;
    if (!q->running && !q->error) {
        q->running=TRUE;
        SubmitThreadpoolWork(q->work);
    }
    while (q->current==q->end && !q->error)
        SleepConditionVariableSRW(&q->ready,&q->lock,INFINITE,0);
    DWORD result=ERROR_SUCCESS;
    if (q->current==q->end) result=q->error;
    else it->block=q->blocks[q->current%BLOCK_COUNT];
    ReleaseSRWLockExclusive(&q->lock);
    return result;
}

static void finish_fetch(DirCursor *it) {
    ReadAhead *q=it->queue;
    if (!q) return;
    AcquireSRWLockExclusive(&q->lock);
    q->stop=TRUE;
    ReleaseSRWLockExclusive(&q->lock);
    WaitForThreadpoolWorkCallbacks(q->work,TRUE);
    CloseThreadpoolWork(q->work);
    InterlockedDecrement(&active_readers);
    it->block=q->blocks[0];
    free(q);
}
