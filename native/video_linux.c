#include "posix.h"

// Optional, in-process video previews. Headers select the ABI at build time.
// A machine without the matching libav libraries still runs the entire browser.
#if __has_include(<libavformat/avformat.h>) && __has_include(<libswscale/swscale.h>) && \
    __has_include(<libavcodec/avcodec.h>) && __has_include(<libavutil/display.h>)
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/display.h>
#include <libswscale/swscale.h>
#include <dlfcn.h>
#include <pthread.h>
#include <strings.h>
#endif

#if defined(LIBAVCODEC_VERSION_INT) && LIBAVCODEC_VERSION_INT >= 0x3c1f00 && LIBAVFORMAT_VERSION_MAJOR >= 60
#define SYMBOLS(F) \
    F(avformat_alloc_context) F(avformat_open_input) F(avformat_close_input) \
    F(av_find_input_format) F(av_read_frame) F(avio_alloc_context) F(avio_context_free) \
    F(avcodec_find_decoder) F(avcodec_alloc_context3) F(avcodec_parameters_to_context) \
    F(avcodec_open2) F(avcodec_free_context) F(avcodec_send_packet) F(avcodec_receive_frame) \
    F(av_packet_alloc) F(av_packet_free) F(av_packet_unref) F(av_packet_side_data_get) \
    F(av_frame_alloc) F(av_frame_free) F(av_malloc) F(av_free) F(av_display_rotation_get)
#define SCALER(F) F(sws_getContext) F(sws_scale) F(sws_freeContext) \
    F(sws_getCoefficients) F(sws_setColorspaceDetails)
#define DECLARE(name) static __typeof__(&name) p_##name;
SYMBOLS(DECLARE)
SCALER(DECLARE)
#undef DECLARE
static pthread_once_t once=PTHREAD_ONCE_INIT;
static int available;
static void *format,*scaler;
#define STR_HELPER(n) #n
#define STR(n) STR_HELPER(n)
static void enable_codec(void) {
    format=dlopen("libavformat.so." STR(LIBAVFORMAT_VERSION_MAJOR),RTLD_LOCAL|RTLD_NOW);
    if (!format) return;
    scaler=dlopen("libswscale.so." STR(LIBSWSCALE_VERSION_MAJOR),RTLD_LOCAL|RTLD_NOW);
    if (!scaler) return;
#define LOAD_AV(name) if (!(p_##name=dlsym(format,#name))) return;
#define LOAD_SWS(name) if (!(p_##name=dlsym(scaler,#name))) return;
    SYMBOLS(LOAD_AV)
    SCALER(LOAD_SWS)
#undef LOAD_AV
#undef LOAD_SWS
    available=1;
}
void harepath_close_media(void) {
    if (scaler) dlclose(scaler);
    if (format) dlclose(format);
    scaler=format=NULL;
    available=0;
    once=(pthread_once_t)PTHREAD_ONCE_INIT;
}

// Restrict each reader to one already-open regular file. No URL protocols,
// external media references, playlists, subprocesses or unbounded scans.
typedef struct {int fd; int64_t size,remaining;} Source;
static int read_local(void *p,uint8_t *dst,int n) {
    Source *source=p;
    if (n<=0 || source->remaining<=0) return AVERROR_EOF;
    if (n>source->remaining) n=(int)source->remaining;
    ssize_t count;
    do {count=read(source->fd,dst,(size_t)n);} while (count<0 && errno==EINTR);
    if (count<=0) return count<0 ? AVERROR(errno) : AVERROR_EOF;
    source->remaining-=count;
    return (int)count;
}
static int64_t seek_local(void *p,int64_t off,int whence) {
    Source *source=p;
    whence&=~AVSEEK_FORCE;
    if (whence==AVSEEK_SIZE) return source->size;
    if (whence!=SEEK_SET && whence!=SEEK_CUR && whence!=SEEK_END) return AVERROR(EINVAL);
    off_t pos=lseek(source->fd,off,whence);
    return pos<0 ? AVERROR(errno) : pos;
}
static int no_external(AVFormatContext *ctx,AVIOContext **io,const char *url,int flags,AVDictionary **options) {
    (void)ctx;(void)io;(void)url;(void)flags;(void)options;
    return AVERROR(EPERM);
}

static int allowed(enum AVCodecID id) {
    return id==AV_CODEC_ID_H264 || id==AV_CODEC_ID_HEVC || id==AV_CODEC_ID_AV1 ||
        id==AV_CODEC_ID_VP9 || id==AV_CODEC_ID_VP8 || id==AV_CODEC_ID_MPEG4 ||
        id==AV_CODEC_ID_MJPEG || id==AV_CODEC_ID_WMV3;
}
static int dimensions(int w,int h) {
    return w>0 && h>0 && w<=4096 && h<=4096 && w*h<=4096*2304;
}

static int first_frame(AVFormatContext *ctx,int stream,AVCodecContext *decoder,AVFrame *frame) {
    AVPacket *pkt=p_av_packet_alloc();
    if (!pkt) return 0;
    int success=0;
    for (int i=0;i<96;i++) {
        int eof=p_av_read_frame(ctx,pkt)<0;
        if (eof || pkt->stream_index==stream) {
            if (p_avcodec_send_packet(decoder,eof?NULL:pkt)<0) break;
            int result=p_avcodec_receive_frame(decoder,frame);
            if (result==0) {success=1;break;}
            if (eof || result!=AVERROR(EAGAIN)) break;
        }
        p_av_packet_unref(pkt);
    }
    p_av_packet_free(&pkt);
    return success;
}

static uint32_t rotation(const AVCodecParameters *par) {
    const AVPacketSideData *side=p_av_packet_side_data_get(par->coded_side_data,
        par->nb_coded_side_data,AV_PKT_DATA_DISPLAYMATRIX);
    if (!side || side->size<9*sizeof(int32_t)) return 1;
    int32_t matrix[9];
    memcpy(matrix,side->data,sizeof(matrix));
    double angle=p_av_display_rotation_get(matrix);
    if (angle>89 && angle<91) return 8;
    if (angle< -89 && angle> -91) return 6;
    if (angle>179 || angle< -179) return 3;
    return 1;
}

static int render_frame(AVFormatContext *ctx,int stream,unsigned edge,uint8_t *out,HarepathFileInfo *meta) {
    const AVCodecParameters *par=ctx->streams[stream]->codecpar;
    if (!allowed(par->codec_id) || !dimensions(par->width,par->height)) return 0;
    const AVCodec *codec=p_avcodec_find_decoder(par->codec_id);
    if (!codec) return 0;
    AVCodecContext *decoder=p_avcodec_alloc_context3(codec);
    AVFrame *frame=p_av_frame_alloc();
    int ok=0;
    if (!decoder || !frame || p_avcodec_parameters_to_context(decoder,par)<0) goto done;
    decoder->thread_count=1;
    decoder->max_pixels=4096*2304;
    if (p_avcodec_open2(decoder,codec,NULL)<0 || !first_frame(ctx,stream,decoder,frame)) goto done;
    int w=frame->width,h=frame->height;
    if (!dimensions(w,h)) goto done;
    int major=w>h?w:h;
    if (major>(int)edge) {
        w=(w*(int)edge+major/2)/major;
        h=(h*(int)edge+major/2)/major;
    }
    if (!w || !h) goto done;
    struct SwsContext *scale=p_sws_getContext(frame->width,frame->height,frame->format,
        w,h,AV_PIX_FMT_RGBA,SWS_FAST_BILINEAR,NULL,NULL,NULL);
    if (!scale) goto done;
    // The raw plane API does not receive AVFrame color metadata. Use the
    // declared matrix and range when converting tagged video to RGB.
    if (frame->colorspace==AVCOL_SPC_BT709 || frame->colorspace==AVCOL_SPC_BT2020_NCL ||
        frame->color_range==AVCOL_RANGE_JPEG) {
        int matrix=frame->colorspace==AVCOL_SPC_BT709 ? SWS_CS_ITU709 :
                   frame->colorspace==AVCOL_SPC_BT2020_NCL ? SWS_CS_BT2020 : SWS_CS_DEFAULT;
        const int *coeff=p_sws_getCoefficients(matrix);
        if (!coeff || p_sws_setColorspaceDetails(scale,coeff,frame->color_range==AVCOL_RANGE_JPEG,
                                                  coeff,1,0,1<<16,1<<16)<0) {
            p_sws_freeContext(scale);
            goto done;
        }
    }
    // Leave SIMD padding outside the caller's exact RGBA slice.
    int stride=(w*4+63)&~63;
    uint8_t *pixels=p_av_malloc((size_t)stride*h+64);
    if (pixels) {
        uint8_t *output[4]={pixels,NULL,NULL,NULL};
        int strides[4]={stride,0,0,0};
        if (p_sws_scale(scale,(const uint8_t *const*)frame->data,frame->linesize,0,
                        frame->height,output,strides)==h) {
            for (int l=0;l<h;l++) memcpy(out+l*w*4,pixels+l*stride,w*4);
            meta->bytes=w;meta->stamp=h;meta->flags=rotation(par);ok=1;
        }
        p_av_free(pixels);
    }
    p_sws_freeContext(scale);
done:
    p_av_frame_free(&frame);
    p_avcodec_free_context(&decoder);
    return ok;
}

static int local_frame(Source *source,const char *kind,unsigned edge,uint8_t *out,HarepathFileInfo *meta) {
    const AVInputFormat *fmt=p_av_find_input_format(kind);
    if (!fmt) return 0;
    uint8_t *buf=p_av_malloc(32768);
    if (!buf) return 0;
    AVIOContext *io=p_avio_alloc_context(buf,32768,0,source,read_local,NULL,seek_local);
    if (!io) {p_av_free(buf);return 0;}
    AVFormatContext *ctx=p_avformat_alloc_context();
    int ok=0;
    if (ctx) {
        ctx->pb=io;
        ctx->flags|=AVFMT_FLAG_CUSTOM_IO;
        ctx->io_open=no_external;
        ctx->max_streams=64;
        ctx->probesize=2*1024*1024;
        if (p_avformat_open_input(&ctx,"",fmt,NULL)>=0) {
            for (unsigned i=0;i<ctx->nb_streams && !ok;i++) {
                AVStream *stream=ctx->streams[i];
                if (stream->codecpar->codec_type==AVMEDIA_TYPE_VIDEO &&
                    !(stream->disposition&AV_DISPOSITION_ATTACHED_PIC))
                    ok=render_frame(ctx,(int)i,edge,out,meta);
            }
            p_avformat_close_input(&ctx);
        }
    }
    p_av_free(io->buffer);
    p_avio_context_free(&io);
    return ok;
}

uint32_t harepath_poster(const uint8_t *s,size_t n,uint32_t edge,uint32_t still,uint8_t *out,size_t cap,HarepathFileInfo *meta) {
    if (!n || s[0]!='/' || !out || !meta || !edge || edge>768 || cap<edge*edge*4) return 0;
    if (still && (n<5 || strncasecmp((const char*)s+n-5,".avif",5))) return 0;
    pthread_once(&once,enable_codec);
    if (!available) return 0;
    char *path=posix_path(s,n);
    if (!path) return 0;
    const char *ext=strrchr(path,'.');
    const char *kind="mov";
    if (ext && (!strcasecmp(ext,".mkv") || !strcasecmp(ext,".webm"))) kind="matroska";
    else if (ext && !strcasecmp(ext,".avi")) kind="avi";
    else if (ext && !strcasecmp(ext,".wmv")) kind="asf";
    int fd=open(path,O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
    free(path);
    if (fd<0) return 0;
    struct stat st;
    int ok=0;
    if (!fstat(fd,&st) && S_ISREG(st.st_mode) && st.st_size>0) {
        Source src={fd,st.st_size,16*1024*1024};
        ok=local_frame(&src,kind,edge,out,meta);
    }
    close(fd);
    return ok;
}
#else
void harepath_close_media(void) {}
uint32_t harepath_poster(const uint8_t *s,size_t n,uint32_t edge,uint32_t still,uint8_t *out,size_t cap,HarepathFileInfo *meta) {
    (void)s;(void)n;(void)edge;(void)still;(void)out;(void)cap;(void)meta;
    return 0;
}
#endif
