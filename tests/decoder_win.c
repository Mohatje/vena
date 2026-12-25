// Exercise the real decoder queue without loading Media Foundation. The
// server CI image can lack the optional H.264 component.
#include "../native/video_win.c"
#include <assert.h>

typedef struct {
    unsigned charge;
    HANDLE admitted, finish;
} Request;

static DWORD WINAPI run_request(void *arg) {
    Request *r=arg;
    assert(acquire_decoder(r->charge));
    assert(SetEvent(r->admitted));
    assert(WaitForSingleObject(r->finish,10000)==WAIT_OBJECT_0);
    release_decoder(r->charge);
    return 0;
}

static void wait_for_queue(unsigned count) {
    ULONGLONG start=GetTickCount64();
    for (;;) {
        unsigned n=0;
        AcquireSRWLockShared(&decoder_lock);
        for (DecoderWait *it=decoder_head;it;it=it->next) n++;
        ReleaseSRWLockShared(&decoder_lock);
        if (n==count) return;
        assert(GetTickCount64()-start<5000);
        Sleep(1);
    }
}

static void ordered_admission(void) {
    assert(acquire_decoder(DECODER_SLOTS));
    HANDLE threads[2];
    Request r[2]={{.charge=6},{.charge=3}};
    for (unsigned i=0;i<2;i++) {
        r[i].admitted=CreateEventW(NULL,TRUE,FALSE,NULL);
        r[i].finish=CreateEventW(NULL,TRUE,FALSE,NULL);
        assert(r[i].admitted && r[i].finish);
        threads[i]=CreateThread(NULL,0,run_request,&r[i],0,NULL);
        assert(threads[i]);
        wait_for_queue(i+1);
    }
    // The later small request fits but must not pass the visible frame.
    release_decoder(3);
    wait_for_queue(2);
    release_decoder(3);
    assert(WaitForSingleObject(r[0].admitted,5000)==WAIT_OBJECT_0);
    assert(WaitForSingleObject(r[1].admitted,0)==WAIT_TIMEOUT);
    assert(SetEvent(r[0].finish));
    assert(WaitForSingleObject(r[1].admitted,5000)==WAIT_OBJECT_0);
    assert(SetEvent(r[1].finish));
    assert(WaitForMultipleObjects(2,threads,TRUE,5000)==WAIT_OBJECT_0);
    release_decoder(DECODER_SLOTS-6);
    for (unsigned i=0;i<2;i++) {
        CloseHandle(threads[i]);
        CloseHandle(r[i].admitted);
        CloseHandle(r[i].finish);
    }
}

static volatile LONG busy;
static DWORD WINAPI stress(void *arg) {
    unsigned index=(unsigned)(uintptr_t)arg;
    for (unsigned i=0;i<128;i++) {
        const unsigned costs[]={2,3,4,6,12};
        unsigned n=costs[(i+index)%5];
        assert(acquire_decoder(n));
        assert(InterlockedAdd(&busy,(LONG)n)<=DECODER_SLOTS);
        SwitchToThread();
        assert(InterlockedAdd(&busy,-(LONG)n)>=0);
        release_decoder(n);
    }
    return 0;
}

int main(void) {
    assert(!acquire_decoder(0) && !acquire_decoder(DECODER_SLOTS+1));
    assert(DECODER_SLOTS/decoder_cost(1280*720,6)==12);
    assert(DECODER_SLOTS/decoder_cost(1280*720,5)==8);
    assert(DECODER_SLOTS/decoder_cost(1920*1080,12)==8);
    assert(DECODER_SLOTS/decoder_cost(1920*1080,1)==4);
    assert(DECODER_SLOTS/decoder_cost(3840*2160,1)==2);
    assert(DECODER_SLOTS/decoder_cost(3840*2160,2)==4);
    assert(DECODER_SLOTS/decoder_cost(3840*2160,6)==6);
    assert(DECODER_SLOTS/decoder_cost(3840*2160,12)==8);
    ordered_admission();
    HANDLE threads[16];
    for (unsigned i=0;i<16;i++) {
        threads[i]=CreateThread(NULL,0,stress,(void*)(uintptr_t)i,0,NULL);
        assert(threads[i]);
    }
    assert(WaitForMultipleObjects(16,threads,TRUE,15000)==WAIT_OBJECT_0);
    for (unsigned i=0;i<16;i++) CloseHandle(threads[i]);
    assert(!busy && !decoder_head && !decoder_tail && decoder_slots==DECODER_SLOTS);
    puts("Windows decoder order and concurrent memory budget passed.");
    return 0;
}
