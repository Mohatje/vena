// The first DComp frame can draw while Windows starts the hardware device.
// Use this only on plugged-in machines with spare cores and a small window.
// A large software surface would make the first interactions noticeably slow.
// This header is compiled inside the pinned Blood D3D12 translation unit.
#define HAREPATH_DEVICE_READY (WM_APP+137)
#define BOOT_IMAGE_LIMIT (32u*1024u*1024u)

typedef struct {
    uint8_t *rgba;
    unsigned w, h;
} BootImage;

typedef struct HarepathStartup {
    HANDLE thread;
    volatile LONG finished;
    UiGpu next;
    bool ok, failed;
    SRWLOCK lock;
    BootImage latest[MAX_IMAGES];
    size_t bytes;
} HarepathStartup;

static bool harepath_parallel_start(const UiGpu *g) {
    if (g->surf.kind!=UI_WIN_SURFACE_DCOMP || !g->surf.hwnd || g->surf.prefer_warp ||
        env_is_one("BLOOD_UI_FORCE_WARP") || env_is_one("HAREPATH_DIRECT_GPU") ||
        env_is_one("BLOOD_UI_D3D12_DEBUG") || GetSystemMetrics(SM_REMOTESESSION) ||
        (double)g->width_pt*g->height_pt*g->scale*g->scale>1500000.0) return false;
    SYSTEM_POWER_STATUS power;
    DWORD_PTR mask=0,system=0;
    return GetProcessAffinityMask(GetCurrentProcess(),&mask,&system) && __builtin_popcountll(mask)>=12 &&
        GetSystemPowerStatus(&power) && power.ACLineStatus==1 && !power.SystemStatusFlag;
}

// The latest revision of each live Harepath image is enough. Never hold the
// lock while making a graphics call or waiting for the other device.
static void harepath_keep_image(UiGpu *g,uint32_t slot,const uint8_t *src,unsigned w,unsigned h) {
    HarepathStartup *b=g->startup;
    if (!b || !slot || slot>MAX_IMAGES || b->failed) return;
    size_t size=(size_t)w*h*4;
    uint8_t *p=NULL;
    if (src) {
        if (size>BOOT_IMAGE_LIMIT || !(p=malloc(size))) {b->failed=true;return;}
        memcpy(p,src,size);
    }
    AcquireSRWLockExclusive(&b->lock);
    BootImage old=b->latest[slot-1];
    b->bytes-=(size_t)old.w*old.h*4;
    if (b->bytes+size>BOOT_IMAGE_LIMIT) {
        b->failed=true;
        b->latest[slot-1]=(BootImage){0};
    } else {
        b->latest[slot-1]=(BootImage){p,w,h};
        b->bytes+=size;
        p=NULL;
    }
    ReleaseSRWLockExclusive(&b->lock);
    free(old.rgba);
    free(p);
}

static bool harepath_replay_images(HarepathStartup *b) {
    for (unsigned i=0;i<MAX_IMAGES;i++) {
        AcquireSRWLockExclusive(&b->lock);
        BootImage image=b->latest[i];
        b->latest[i]=(BootImage){0};
        size_t bytes=(size_t)image.w*image.h*4;
        b->bytes-=bytes;
        ReleaseSRWLockExclusive(&b->lock);
        if (!image.rgba) continue;
        uint32_t slot=ui_gpu_upload_image(&b->next,i+1,image.rgba,bytes,image.w,image.h);
        free(image.rgba);
        if (slot!=i+1) return false;
    }
    return true;
}

static DWORD WINAPI harepath_prepare_device(void *arg) {
    HarepathStartup *b=arg;
    UiGpu *g=&b->next;
    HRESULT hr=CoInitializeEx(NULL,COINIT_MULTITHREADED);
    // The WARP device has already initialized Blood's process-wide debug
    // state. Build outside g_dev_lock so its render thread can keep drawing.
    UiWinShared *hardware=SUCCEEDED(hr)?shared_create_new(false,0):NULL;
    if (hardware && !hardware->is_warp) {
        AcquireSRWLockExclusive(&g_dev_lock);
        if (!g_current[0]) {
            hardware->generation=g_next_gen[0]++;
            g_current[0]=hardware;
            g->shared=hardware;
        }
        ReleaseSRWLockExclusive(&g_dev_lock);
        if (g->shared) {
            g->fence_ev=CreateEventW(NULL,FALSE,FALSE,NULL);
            g->preparing=true;
            b->ok=g->fence_ev && create_gpu_objects(g) && harepath_replay_images(b);
            g->preparing=false;
        }
    }
    if (!g->shared && hardware) shared_destroy(hardware);
    if (SUCCEEDED(hr)) CoUninitialize();
    InterlockedExchange(&b->finished,1);
    PostMessageW((HWND)g->surf.hwnd,HAREPATH_DEVICE_READY,0,0);
    return 0;
}

static void harepath_start_device(UiGpu *g) {
    HarepathStartup *b=calloc(1,sizeof *b);
    if (!b) return;
    InitializeSRWLock(&b->lock);
    b->next.surf=g->surf;
    b->next.surf.prefer_warp=false;
    b->thread=CreateThread(NULL,0,harepath_prepare_device,b,0,NULL);
    if (!b->thread) {free(b);return;}
    g->startup=b;
}

// The owner thread alone handles swap chains and their wait handles.
static bool harepath_switch_device(UiGpu *g,HarepathStartup *b) {
    UiGpu *next=&b->next;
    if (!b->ok || b->failed || g->device_lost || next->device_lost ||
        ID3D12Device_GetDeviceRemovedReason(next->shared->device)!=S_OK) return false;
    for (unsigned i=0;i<UI_MAX_EXTERNAL;i++) if (g->externals[i].tex) return false;
    next->width_pt=g->width_pt;
    next->height_pt=g->height_pt;
    next->scale=g->scale;
    if (!configure_targets(next) || !harepath_replay_images(b)) return false;
    for (unsigned i=0;i<MAX_IMAGES;i++) {
        const TexSlot *s=&g->images[i],*to=&next->images[i];
        if (!s->tex) {
            if (to->tex) ui_gpu_release_image(next,i+1);
        } else if (!to->tex || to->w!=s->w || to->h!=s->h) return false;
    }
    wait_gpu_idle(g);
    if (g->device_lost || !g->fence || ID3D12Fence_GetCompletedValue(g->fence)<g->fence_next) return false;
    uint64_t after=g->fence_next+1;
    if (after>next->fence_next) {
        if (FAILED(ID3D12CommandQueue_Signal(next->shared->queue,next->fence,after))) return false;
        next->fence_next=after;
    }
    next->swapchain_gen=g->swapchain_gen+1;
    next->device_removed_count=g->device_removed_count;
    // Keep CPU arrays, the DirectWrite engine and the icon prefix. Each
    // device retains its own queue, descriptors, allocator ring and fences.
    unsigned char previous[offsetof(UiGpu,text)];
    memcpy(previous,g,sizeof previous);
    memcpy(g,next,sizeof previous);
    memcpy(next,previous,sizeof previous);
    ui_text_mark_all_dirty(g->text);
    return true;
}

static void harepath_free_device(HarepathStartup *b) {
    UiGpu *g=&b->next;
    if (g->shared) {
        release_gpu_objects(g,false);
        shared_release(g->shared,g->surf.prefer_warp);
    }
    if (g->fence_ev) CloseHandle(g->fence_ev);
    for (unsigned i=0;i<MAX_IMAGES;i++) free(b->latest[i].rgba);
    free(b);
}

static DWORD WINAPI harepath_retire_device(void *arg) {
    HRESULT hr=CoInitializeEx(NULL,COINIT_MULTITHREADED);
    harepath_free_device(arg);
    if (SUCCEEDED(hr)) CoUninitialize();
    return 0;
}

// A driver may send window messages during teardown. Keep servicing those
// synchronous sends even when the window closes during device creation.
static void harepath_join_device(HANDLE thread) {
    while (MsgWaitForMultipleObjectsEx(1,&thread,INFINITE,QS_SENDMESSAGE,MWMO_INPUTAVAILABLE)==WAIT_OBJECT_0+1) {
        MSG msg;
        PeekMessageW(&msg,NULL,0,0,PM_NOREMOVE|PM_QS_SENDMESSAGE);
    }
    WaitForSingleObject(thread,INFINITE);
    CloseHandle(thread);
}

static void harepath_poll_device(UiGpu *g,bool closing) {
    if (g->retiring && (closing || WaitForSingleObject(g->retiring,0)==WAIT_OBJECT_0)) {
        harepath_join_device(g->retiring);
        g->retiring=NULL;
    }
    HarepathStartup *b=g->startup;
    if (!b || (!closing && !InterlockedCompareExchange(&b->finished,0,0))) return;
    g->startup=NULL;
    harepath_join_device(b->thread);
    if (!closing) (void)harepath_switch_device(g,b);
    drop_targets(&b->next);
    release_swapchain(&b->next);
    if (closing || !(g->retiring=CreateThread(NULL,0,harepath_retire_device,b,0,NULL))) harepath_free_device(b);
}
