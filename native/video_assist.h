// Optional NVDEC assistance for long runs of HD clips from the same
// encoder. Keep the CPU path running while the driver wakes up. Do not
// probe a device at launch, on a single clip or in mixed folders.
// All shared fields are protected by frames_lock. Workers join before close.
#include "video_scale.h"

enum { EXTRA_DECODERS=2 };
typedef struct {
    AVBufferRef *context;
    HMODULE cuda,cuvid;
    VideoScale scale;
} VideoBoard;
typedef struct {
    PTP_WORK boot;
    VideoBoard board;
    unsigned busy, streak;
    int width,height,size;
    enum AVColorRange range;
    enum AVColorSpace matrix;
    unsigned char config[512];
    ULONGLONG touched;
    BOOL starting,failed;
} VideoAssist;
static VideoAssist assist;

static void drop_board(VideoBoard b) {
    close_scale(&b.scale);
    av_buffer_unref(&b.context);
    if (b.cuvid) FreeLibrary(b.cuvid);
    if (b.cuda) FreeLibrary(b.cuda);
}
static HMODULE system_module(const wchar_t *base) {
    wchar_t file[MAX_PATH+32];
    UINT len=GetSystemDirectoryW(file,MAX_PATH);
    if (!len || len>=MAX_PATH || wcslen(base)>30) return NULL;
    file[len++]=L'\\';
    memcpy(file+len,base,(wcslen(base)+1)*sizeof(*base));
    HMODULE m=LoadLibraryExW(file,NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
    // Keep the system module loaded while FFmpeg resolves it by basename.
    if (m && GetModuleHandleW(base)!=m) {
        FreeLibrary(m);
        return NULL;
    }
    return m;
}

static void CALLBACK start_board(PTP_CALLBACK_INSTANCE i,void *arg,PTP_WORK q) {
    (void)i;(void)arg;(void)q;
    MEMORYSTATUSEX m={.dwLength=sizeof(m)};
    BOOL available=GlobalMemoryStatusEx(&m) && (m.ullAvailPhys>>30)>=4;
    VideoBoard b={.cuda=available?system_module(L"nvcuda.dll"):NULL};
    if (b.cuda) b.cuvid=system_module(L"nvcuvid.dll");
    int ok=b.cuvid && av_hwdevice_ctx_create(&b.context,AV_HWDEVICE_TYPE_CUDA,NULL,NULL,0)>=0;
    if (ok) open_scale(&b.scale,b.cuda,b.context);
    AcquireSRWLockExclusive(&frames_lock);
    assist.starting=FALSE;
    if (ok) {
        assist.board=b;
        assist.touched=GetTickCount64();
        if (!armed) schedule();
    } else assist.failed=TRUE;
    ReleaseSRWLockExclusive(&frames_lock);
    if (!ok) drop_board(b);
}

static PTP_WORK boot_job(void) {
    if (GetEnvironmentVariableW(L"HAREPATH_VIDEO_CPU",NULL,0)) return NULL;
    const AVCodec *codec=avcodec_find_decoder(AV_CODEC_ID_H264);
    if (!codec) return NULL;
    for (int i=0;;i++) {
        const AVCodecHWConfig *config=avcodec_get_hw_config(codec,i);
        if (!config) return NULL;
        if (config->device_type==AV_HWDEVICE_TYPE_CUDA && config->pix_fmt==AV_PIX_FMT_CUDA)
            return CreateThreadpoolWork(start_board,NULL,NULL);
    }
}

static AVBufferRef *claim_device(const AVCodecParameters *p) {
    if (!assist.boot || p->width*p->height<850000 || p->extradata_size<7 ||
        (size_t)p->extradata_size>sizeof(assist.config) || p->extradata[0]!=1 ||
        (p->extradata[1]!=66 && p->extradata[1]!=77 && p->extradata[1]!=100)) return NULL;
    AVBufferRef *ctx=NULL;
    AcquireSRWLockExclusive(&frames_lock);
    if (!assist.failed) {
        ULONGLONG now=GetTickCount64();
        BOOL same=assist.width==p->width && assist.height==p->height &&
            assist.matrix==p->color_space && assist.range==p->color_range &&
            assist.size==p->extradata_size && !memcmp(assist.config,p->extradata,assist.size);
        if (assist.board.context) {
            if (same && assist.busy<EXTRA_DECODERS) {
                ctx=assist.board.context;
                assist.busy++;
            }
        } else if (!assist.starting) {
            if (!same || now-assist.touched>250) {
                assist.width=p->width;
                assist.height=p->height;
                assist.matrix=p->color_space;
                assist.range=p->color_range;
                assist.size=p->extradata_size;
                memcpy(assist.config,p->extradata,assist.size);
                assist.streak=0;
            }
            assist.touched=now;
            if (++assist.streak==96) {
                assist.starting=TRUE;
                SubmitThreadpoolWork(assist.boot);
            }
        }
    }
    ReleaseSRWLockExclusive(&frames_lock);
    return ctx;
}
static void return_device(int ok) {
    AcquireSRWLockExclusive(&frames_lock);
    assist.busy--;
    assist.touched=GetTickCount64();
    if (!ok) assist.failed=TRUE;
    ReleaseSRWLockExclusive(&frames_lock);
}
static enum AVPixelFormat gpu_format(AVCodecContext *ctx,const enum AVPixelFormat *p) {
    (void)ctx;
    for (;*p!=AV_PIX_FMT_NONE;p++) if (*p==AV_PIX_FMT_CUDA) return *p;
    return AV_PIX_FMT_NONE;
}
