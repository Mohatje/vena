// Optional, in-process Windows H.264 thumbnails. Use a single local handle.
// No URLs, external tracks, protocols or additional files are permitted.
#include "win.h"
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/display.h>
#include <libavutil/hwcontext.h>

typedef struct {
    HANDLE handle;
    int64_t size, remaining, position;
    unsigned seeks;
} VSource;

static int local_read(void *opaque,uint8_t *dst,int n) {
    VSource *src=opaque;
    DWORD got;
    if (src->remaining<=0 || n<=0 || src->position>=src->size) return AVERROR_EOF;
    if (n>src->size-src->position) n=(int)(src->size-src->position);
    if (n>src->remaining) n=(int)src->remaining;
    if (!ReadFile(src->handle,dst,(DWORD)n,&got,NULL)) return AVERROR(EIO);
    src->remaining-=got;
    src->position+=got;
    return got?(int)got:AVERROR_EOF;
}

static int64_t local_seek(void *opaque,int64_t offset,int whence) {
    VSource *src=opaque;
    whence&=~AVSEEK_FORCE;
    if (whence==AVSEEK_SIZE) return src->size;
    int64_t base=whence==SEEK_SET?0:whence==SEEK_CUR?src->position:whence==SEEK_END?src->size:-1;
    if (base<0 || offset < -base || offset > src->size-base || ++src->seeks>1024) return AVERROR(EIO);
    LARGE_INTEGER at={.QuadPart=base+offset};
    if (!SetFilePointerEx(src->handle,at,NULL,FILE_BEGIN)) return AVERROR(EIO);
    return src->position=at.QuadPart;
}

static int reject_external(AVFormatContext *f,AVIOContext **io,const char *url,int flags,AVDictionary **options) {
    (void)f;(void)io;(void)url;(void)flags;(void)options;
    return AVERROR(EPERM);
}

static int limits(int w,int h) {return w>0 && h>0 && w<=4096 && h<=4096 && w*h<=4096*2304;}

static uint32_t orientation(const AVCodecParameters *par) {
    const AVPacketSideData *side=av_packet_side_data_get(par->coded_side_data,
        par->nb_coded_side_data,AV_PKT_DATA_DISPLAYMATRIX);
    if (!side || side->size<9*sizeof(int32_t)) return 1;
    int32_t matrix[9];
    memcpy(matrix,side->data,sizeof(matrix));
    double angle=av_display_rotation_get(matrix);
    if (angle>89 && angle<91) return 8;
    if (angle< -89 && angle> -91) return 6;
    if (angle>179 || angle< -179) return 3;
    return 1;
}

#include "video_color.h"

typedef struct { int w,h,hd,full; } VideoShape;
static int video_shape(const AVFrame *f,unsigned edge,VideoShape *t) {
    if (!edge || edge>384 || !limits(f->width,f->height) ||
        (f->flags&AV_FRAME_FLAG_CORRUPT) || f->decode_error_flags) return 0;
    if (f->colorspace!=AVCOL_SPC_UNSPECIFIED && f->colorspace!=AVCOL_SPC_BT709 &&
        f->colorspace!=AVCOL_SPC_SMPTE170M && f->colorspace!=AVCOL_SPC_BT470BG) return 0;
    int w=f->width,h=f->height;
    int major=w>h?w:h;
    if (major>(int)edge) {
        w=(w*(int)edge+major/2)/major;
        h=(h*(int)edge+major/2)/major;
    }
    t->w=w;t->h=h;
    t->hd=f->colorspace==AVCOL_SPC_BT709 ||
        (f->colorspace==AVCOL_SPC_UNSPECIFIED && (f->width>=1280 || f->height>=720));
    t->full=f->color_range==AVCOL_RANGE_JPEG || f->format==AV_PIX_FMT_YUVJ420P;
    return w && h;
}
static int planar(const AVFrame *f,unsigned edge,uint8_t *out,HarepathFileInfo *meta) {
    VideoShape tile;
    if (!video_shape(f,edge,&tile)) return 0;
    const int uv=f->format==AV_PIX_FMT_NV12;
    if (!uv && f->format!=AV_PIX_FMT_YUV420P && f->format!=AV_PIX_FMT_YUVJ420P) return 0;
    const int srcw=f->width,srch=f->height;
    for (unsigned i=0;i<(uv?2u:3u);i++) {
        if (!f->data[i] || f->linesize[i]<(i?(srcw+1)/2*(uv+1):srcw) || f->linesize[i]>8192) return 0;
    }
    int w=tile.w,h=tile.h;
    int ax[384],bx[384];
    for (int x=0;x<w;x++) {
        ax[x]=(4*x+1)*srcw/(4*w);
        bx[x]=(4*x+3)*srcw/(4*w);
    }
    for (int y=0;y<h;y++) {
        int ay=(4*y+1)*srch/(4*h),by=(4*y+3)*srch/(4*h);
        const uint8_t *y0=f->data[0]+ay*f->linesize[0],*y1=f->data[0]+by*f->linesize[0];
        const uint8_t *u0=f->data[1]+(ay/2)*f->linesize[1],*u1=f->data[1]+(by/2)*f->linesize[1];
        const uint8_t *v0=uv?u0+1:f->data[2]+(ay/2)*f->linesize[2],*v1=uv?u1+1:f->data[2]+(by/2)*f->linesize[2];
        for (int x=0;x<w;x++) {
            int a=ax[x],b=bx[x];
            int l=(y0[a]+y0[b]+y1[a]+y1[b]+2)/4;
            int px=a/2*(uv+1),py=b/2*(uv+1);
            int u=(u0[px]+u1[py]+1)/2-128,v=(v0[px]+v1[py]+1)/2-128;
            unsigned pixel=v_rgba(l,u,v,tile.hd,tile.full);
            memcpy(out,&pixel,4);
            out+=4;
        }
    }
    meta->bytes=w;meta->stamp=h;
    return 1;
}

// Up to sixteen software contexts plus a pair of hardware contexts.
enum { BUFFER_COUNT=18 };
typedef struct {
    AVCodecContext *decoder;
    AVPacket *packet;
    AVFrame *frame,*local;
    ULONGLONG used;
    enum AVColorRange range;
    enum AVColorSpace matrix;
} Decoder;
static SRWLOCK frames_lock=SRWLOCK_INIT;
static Decoder inactive[BUFFER_COUNT];
static unsigned idle;
static PTP_TIMER timer;
static BOOL armed;
static INIT_ONCE init=INIT_ONCE_STATIC_INIT;
static void dispose(Decoder d) {
    avcodec_free_context(&d.decoder);
    av_packet_free(&d.packet);
    av_frame_free(&d.frame);
    av_frame_free(&d.local);
}
static void schedule(void) {
    ULARGE_INTEGER delay={.QuadPart=(ULONGLONG)-10000000LL};
    FILETIME when={delay.LowPart,delay.HighPart};
    SetThreadpoolTimer(timer,&when,0,100);
    armed=TRUE;
}
#include "video_assist.h"

static void CALLBACK retire(PTP_CALLBACK_INSTANCE instance,void *arg,PTP_TIMER clock) {
    (void)instance;(void)arg;
    Decoder old[BUFFER_COUNT];
    unsigned count=0;
    AcquireSRWLockExclusive(&frames_lock);
    ULONGLONG now=GetTickCount64();
    for(unsigned i=idle;i>0;) {
        if (now-inactive[--i].used<1000) continue;
        old[count++]=inactive[i];
        inactive[i]=inactive[--idle];
    }
    VideoBoard old_board={0};
    if (assist.board.context && !assist.busy && now-assist.touched>=1500) {
        old_board=assist.board;
        assist.board=(VideoBoard){0};
        assist.streak=0;
    }
    armed=FALSE;
    if ((idle || assist.board.context) && clock==timer) schedule();
    ReleaseSRWLockExclusive(&frames_lock);
    for(unsigned i=0;i<count;i++) dispose(old[i]);
    drop_board(old_board);
}

static BOOL CALLBACK initialize(PINIT_ONCE flag,void *p,void **result) {
    (void)flag;(void)p;(void)result;
    if (avcodec_version()>>16==LIBAVCODEC_VERSION_MAJOR &&
        avformat_version()>>16==LIBAVFORMAT_VERSION_MAJOR &&
        avutil_version()>>16==LIBAVUTIL_VERSION_MAJOR) {
        // These DLLs are private to the optional adapter. Cap any single
        // allocation and silence malformed-media diagnostics.
        av_max_alloc(64u*1024*1024);
        av_log_set_level(AV_LOG_QUIET);
        timer=CreateThreadpoolTimer(retire,NULL,NULL);
        if (timer) assist.boot=boot_job();
    }
    return TRUE;
}

static Decoder take_decoder(const AVCodecParameters *par,AVBufferRef *dev) {
    Decoder slot={0},old={0};
    AcquireSRWLockExclusive(&frames_lock);
    for (unsigned i=idle;i>0;) {
        AVCodecContext *c=inactive[--i].decoder;
        if ((dev==NULL)==(c->hw_device_ctx==NULL) && c->width==par->width && c->height==par->height &&
            inactive[i].range==par->color_range && inactive[i].matrix==par->color_space &&
            par->extradata_size==c->extradata_size && c->extradata &&
            !memcmp(par->extradata,c->extradata,par->extradata_size)) {
            slot=inactive[i];
            inactive[i]=inactive[--idle];
            break;
        }
    }
    if (!slot.decoder && idle==BUFFER_COUNT) old=inactive[--idle];
    ReleaseSRWLockExclusive(&frames_lock);
    if (old.decoder) dispose(old);
    if (slot.decoder) return slot;
    const AVCodec *codec=avcodec_find_decoder(AV_CODEC_ID_H264);
    if(!codec) return slot;
    slot.decoder=avcodec_alloc_context3(codec);
    slot.frame=av_frame_alloc();
    slot.packet=av_packet_alloc();
    AVCodecContext *c=slot.decoder;
    if (!c || !slot.frame || !slot.packet || avcodec_parameters_to_context(c,par)<0) goto fail;
    slot.range=par->color_range;
    slot.matrix=par->color_space;
    if (dev) {
        c->hw_device_ctx=av_buffer_ref(dev);
        c->get_format=gpu_format;
        slot.local=av_frame_alloc();
        if (!slot.local || !c->hw_device_ctx) goto fail;
    }
    c->thread_count=1;
    c->flags|=AV_CODEC_FLAG_LOW_DELAY;
    c->max_pixels=4096*2304;
    c->skip_frame=AVDISCARD_NONKEY;
    c->skip_loop_filter=AVDISCARD_ALL;
    if (avcodec_open2(c,codec,NULL)<0) goto fail;
    return slot;
fail:
    dispose(slot);
    return (Decoder){0};
}

static void put_decoder(Decoder slot) {
    av_packet_unref(slot.packet);
    av_frame_unref(slot.frame);
    if (slot.local) av_frame_unref(slot.local);
    avcodec_flush_buffers(slot.decoder);
    AcquireSRWLockExclusive(&frames_lock);
    if (idle<BUFFER_COUNT) {
        slot.used=GetTickCount64();
        inactive[idle++]=slot;
        slot.decoder=NULL;
        if (!armed) schedule();
    }
    ReleaseSRWLockExclusive(&frames_lock);
    if (slot.decoder) dispose(slot);
}

// Flushing clears reference pictures but parameter sets can persist. Only
// reuse contexts which decoded independent IDR data, with all SPS/PPS in
// the matched configuration record. Other packets retire the context after use.
static int independent(const AVPacket *pkt,const AVCodecParameters *par) {
    if (par->extradata_size<7 || par->extradata[0]!=1 ||
        av_packet_get_side_data(pkt,AV_PKT_DATA_NEW_EXTRADATA,NULL)) return 0;
    unsigned n=(par->extradata[4]&3)+1;
    int seen=0;
    unsigned pos=0,end=pkt->size;
    for (unsigned count=0;count<128 && end-pos>n;count++) {
        unsigned length=0;
        for (unsigned j=0;j<n;j++) length=(length<<8)|pkt->data[pos++];
        if (!length || length>end-pos) return 0;
        unsigned kind=pkt->data[pos]&31;
        if (kind==5) seen=1;
        else if (kind!=6 && kind!=9 && kind!=12) return 0;
        pos+=length;
    }
    return seen && pos==end;
}
static int read_packet(AVFormatContext *ctx,unsigned stream,Decoder d,int *recycle) {
    for (unsigned i=0;i<96;i++) {
        if (av_read_frame(ctx,d.packet)<0) return 0;
        if (d.packet->stream_index==(int)stream) {
            if (d.packet->size<=0 || d.packet->size>16*1024*1024 ||
                !(d.packet->flags&AV_PKT_FLAG_KEY) || (d.packet->flags&AV_PKT_FLAG_CORRUPT)) return 0;
            *recycle=independent(d.packet,ctx->streams[stream]->codecpar);
            return 1;
        }
        av_packet_unref(d.packet);
    }
    return 0;
}

static int decode_tile(Decoder d,unsigned edge,uint8_t *out,HarepathFileInfo *meta) {
    if (avcodec_send_packet(d.decoder,d.packet)<0) return 0;
    int ret=avcodec_receive_frame(d.decoder,d.frame);
    if (ret==AVERROR(EAGAIN) && avcodec_send_packet(d.decoder,NULL)>=0)
        ret=avcodec_receive_frame(d.decoder,d.frame);
    if (ret!=0) return 0;
    AVFrame *f=d.frame;
    if (d.local) {
        if (gpu_sample(&assist.board.scale,f,edge,out,meta)) return 1;
        if (f->format!=AV_PIX_FMT_CUDA || !limits(f->width,f->height) ||
            av_hwframe_transfer_data(d.local,f,0)<0) return 0;
        d.local->colorspace=f->colorspace;
        d.local->color_range=f->color_range;
        d.local->flags=f->flags;
        d.local->decode_error_flags=f->decode_error_flags;
        f=d.local;
    }
    return planar(f,edge,out,meta);
}

static int local_frame(VSource *source,unsigned edge,uint8_t *out,HarepathFileInfo *meta) {
    const AVInputFormat *fmt=av_find_input_format("mov");
    if (!fmt) return 0;
    enum { INPUT_BUFFER=8192 };
    uint8_t *buf=av_malloc(INPUT_BUFFER);
    if (!buf) return 0;
    AVIOContext *io=avio_alloc_context(buf,INPUT_BUFFER,0,source,local_read,NULL,local_seek);
    if (!io) {av_free(buf);return 0;}
    AVFormatContext *ctx=avformat_alloc_context();
    Decoder d={0};
    int ok=0, recycle=0;
    AVBufferRef *dev=NULL;
    if (ctx) {
        ctx->pb=io;
        // MOV already delimits samples. Read the first sync sample directly,
        // with no audio parser or timestamp synthesis.
        ctx->flags|=AVFMT_FLAG_CUSTOM_IO|AVFMT_FLAG_NOPARSE|AVFMT_FLAG_NOFILLIN;
        ctx->io_open=reject_external;
        ctx->max_streams=64;
        ctx->max_index_size=4u*1024*1024;
        ctx->max_picture_buffer=16u*1024*1024;
        ctx->probesize=2*1024*1024;
        if (avformat_open_input(&ctx,"",fmt,NULL)>=0) {
            for (unsigned i=0;i<ctx->nb_streams;i++) {
                AVStream *stream=ctx->streams[i];
                const AVCodecParameters *par=stream->codecpar;
                if (par->codec_type!=AVMEDIA_TYPE_VIDEO || (stream->disposition&AV_DISPOSITION_ATTACHED_PIC)) continue;
                if (par->codec_id!=AV_CODEC_ID_H264 || !limits(par->width,par->height) ||
                    !par->extradata || par->extradata_size<=0 || par->extradata_size>4096) break;
                dev=claim_device(par);
                d=take_decoder(par,dev);
                if (dev && !d.decoder) {
                    return_device(0);
                    dev=NULL;
                    d=take_decoder(par,NULL);
                }
                if (!d.decoder || !read_packet(ctx,i,d,&recycle)) break;
                ok=decode_tile(d,edge,out,meta);
                if (dev && !ok) {
                    // Retry the same compressed sample without going back to
                    // the file (for example after a driver reset).
                    Decoder cpu=take_decoder(par,NULL);
                    if (cpu.decoder) av_packet_move_ref(cpu.packet,d.packet);
                    dispose(d);
                    d=cpu;
                    return_device(0);
                    dev=NULL;
                    if (d.decoder) ok=decode_tile(d,edge,out,meta);
                }
                if (ok) meta->flags=orientation(par);
                break;
            }
            avformat_close_input(&ctx);
        }
    }
    if (d.decoder) {
        if (ok && recycle) put_decoder(d);
        else dispose(d);
    }
    if (dev) return_device(1);
    av_free(io->buffer);
    avio_context_free(&io);
    return ok;
}

__declspec(dllexport) int WINAPI video_tile_v1(const wchar_t *path,UINT32 edge,uint8_t *out,HarepathFileInfo *meta) {
    if (!path || !edge || edge>384 || !out || !meta) return 0;
    if (!InitOnceExecuteOnce(&init,initialize,NULL,NULL) || !timer) return 0;
    HANDLE h=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
        NULL,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_OPEN_NO_RECALL,NULL);
    if (h==INVALID_HANDLE_VALUE) return 0;
    BY_HANDLE_FILE_INFORMATION info;
    int ok=0;
    if (GetFileType(h)==FILE_TYPE_DISK && GetFileInformationByHandle(h,&info) &&
        !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT|
            FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_RECALL_ON_OPEN|FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS))) {
        VSource src={.handle=h,.size=(int64_t)(((uint64_t)info.nFileSizeHigh<<32)|info.nFileSizeLow),.remaining=16*1024*1024};
        if(src.size>0) ok=local_frame(&src,edge,out,meta);
    }
    CloseHandle(h);
    return ok;
}

// Called once all application workers have joined, ahead of unloading the pack.
__declspec(dllexport) void WINAPI close_video_v1(void) {
    if (assist.boot) {
        WaitForThreadpoolWorkCallbacks(assist.boot,TRUE);
        CloseThreadpoolWork(assist.boot);
    }
    AcquireSRWLockExclusive(&frames_lock);
    PTP_TIMER old=timer;
    timer=NULL;
    ReleaseSRWLockExclusive(&frames_lock);
    if (old) {
        SetThreadpoolTimer(old,NULL,0,0);
        WaitForThreadpoolTimerCallbacks(old,TRUE);
        CloseThreadpoolTimer(old);
    }
    while (idle) dispose(inactive[--idle]);
    drop_board(assist.board);
    assist=(VideoAssist){0};
    armed=FALSE;
    InitOnceInitialize(&init);
}
