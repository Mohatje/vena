// Optional NV12 downsampling with the CUDA driver. Only single-context,
// standard NV12 device buffers are eligible. Missing symbols, unsupported
// layouts, etc. keep the full-frame download and software sampler.
#include <ffnvcodec/dynlink_cuda.h>
#include <libavutil/hwcontext_cuda.h>
#include "sample_ptx.h"

typedef struct {
    tcuCtxPushCurrent_v2 *push;
    tcuCtxPopCurrent_v2 *pop;
    tcuModuleLoadData *load;
    tcuModuleUnload *unload;
    tcuModuleGetFunction *find;
    tcuLaunchKernel *run;
    tcuMemAlloc_v2 *alloc;
    tcuMemFree_v2 *free;
    tcuMemcpyDtoH_v2 *read;
    tcuStreamSynchronize *sync;
    CUcontext context;
    CUmodule module;
    CUfunction kernel;
    CUdeviceptr buf;
} VideoScale;
// Serialize access to the board's one small reply buffer. No file IO,
// decoder call or work on the CPU path requires this lock.
static SRWLOCK scale_lock=SRWLOCK_INIT;

static void close_scale(VideoScale *s) {
    if (!s->context || s->push(s->context)!=CUDA_SUCCESS) return;
    if (s->buf) s->free(s->buf);
    if (s->module) s->unload(s->module);
    CUcontext previous;
    s->pop(&previous);
}

static void open_scale(VideoScale *s,HMODULE driver,AVBufferRef *dev) {
    AVHWDeviceContext *d=(AVHWDeviceContext*)dev->data;
    if (!d || d->type!=AV_HWDEVICE_TYPE_CUDA || !d->hwctx) return;
    AVCUDADeviceContext *cuda=d->hwctx;
    if (!cuda->cuda_ctx || cuda->stream) return;
#define LINK(field,name) if (!(s->field=(void*)GetProcAddress(driver,"cu" #name))) return
    LINK(push,CtxPushCurrent_v2);
    LINK(pop,CtxPopCurrent_v2);
    LINK(load,ModuleLoadData);
    LINK(unload,ModuleUnload);
    LINK(find,ModuleGetFunction);
    LINK(run,LaunchKernel);
    LINK(alloc,MemAlloc_v2);
    LINK(free,MemFree_v2);
    LINK(read,MemcpyDtoH_v2);
    LINK(sync,StreamSynchronize);
#undef LINK
    if (s->push(cuda->cuda_ctx)!=CUDA_SUCCESS) return;
    s->context=cuda->cuda_ctx;
    // A partially initialized driver need not preserve an output argument
    // on failure. Only publish handles after the corresponding call succeeds.
    CUmodule module;
    if (s->load(&module,scale_ptx)==CUDA_SUCCESS) {
        s->module=module;
        CUfunction kernel;
        CUdeviceptr buf;
        if (s->find(&kernel,module,"harepath_sample")==CUDA_SUCCESS &&
            s->alloc(&buf,384*384*4)==CUDA_SUCCESS) {
            s->kernel=kernel;
            s->buf=buf;
        }
    }
    CUcontext previous;
    s->pop(&previous);
}

static int gpu_sample(VideoScale *s,const AVFrame *f,unsigned edge,uint8_t *out,HarepathFileInfo *meta) {
    VideoShape tile;
    if (!s->buf || !f->hw_frames_ctx || !f->data[0] || !f->data[1] ||
        f->format!=AV_PIX_FMT_CUDA || !video_shape(f,edge,&tile)) return 0;
    AVHWFramesContext *pool=(AVHWFramesContext*)f->hw_frames_ctx->data;
    if (!pool || pool->sw_format!=AV_PIX_FMT_NV12 || pool->format!=AV_PIX_FMT_CUDA ||
        pool->width<f->width || pool->height<f->height || !pool->device_ctx ||
        pool->device_ctx->type!=AV_HWDEVICE_TYPE_CUDA || !pool->device_ctx->hwctx) return 0;
    AVCUDADeviceContext *cuda=pool->device_ctx->hwctx;
    if (cuda->cuda_ctx!=s->context || cuda->stream ||
        f->linesize[0]<f->width || f->linesize[1]<((f->width+1)&~1) ||
        f->linesize[0]>8192 || f->linesize[1]>8192) return 0;
    if (s->push(s->context)!=CUDA_SUCCESS) return 0;
    unsigned srcw=f->width,srch=f->height,w=tile.w,h=tile.h,hd=tile.hd,full=tile.full;
    CUdeviceptr y=(uintptr_t)f->data[0],uv=(uintptr_t)f->data[1];
    unsigned sy=f->linesize[0],suv=f->linesize[1];
    void *args[]={&y,&uv,&s->buf,&sy,&suv,&srcw,&srch,&w,&h,&hd,&full};
    AcquireSRWLockExclusive(&scale_lock);
    // The device uses the default stream. The synchronous device-to-host
    // copy completes before the AVFrame can return to the decoder.
    int ok=s->run(s->kernel,(w+31)/32,(h+3)/4,1,32,4,1,0,NULL,args,NULL)==CUDA_SUCCESS &&
           s->read(out,s->buf,4*w*h)==CUDA_SUCCESS;
    if (!ok) s->sync(NULL);
    ReleaseSRWLockExclusive(&scale_lock);
    CUcontext previous;
    s->pop(&previous);
    if (ok) {meta->bytes=w;meta->stamp=h;}
    return ok;
}
