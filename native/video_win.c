#include "win.h"
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mftransform.h>
#include <codecapi.h>

// Media Foundation is optional on some editions of Windows. Resolve it only
// for a local video. Readers and samples never leave their worker.
static void start_frames(void);
static void stop_frames(void);
static INIT_ONCE once=INIT_ONCE_STATIC_INIT;
static HMODULE plat,rw;
static HRESULT (WINAPI *startup)(ULONG,DWORD);
static HRESULT (WINAPI *shutdown_mf)(void);
static HRESULT (WINAPI *open_file)(MF_FILE_ACCESSMODE,MF_FILE_OPENMODE,MF_FILE_FLAGS,LPCWSTR,IMFByteStream**);
static HRESULT (WINAPI *new_attrs)(IMFAttributes**,UINT32);
static HRESULT (WINAPI *new_type)(IMFMediaType**);
static HRESULT (WINAPI *new_reader)(IMFByteStream*,IMFAttributes*,IMFSourceReader**);
static BOOL available;

static BOOL CALLBACK initialize(PINIT_ONCE state,void *arg,void **result) {
    (void)state;(void)arg;(void)result;
    plat=LoadLibraryExW(L"mfplat.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
    rw=LoadLibraryExW(L"mfreadwrite.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!plat || !rw) return TRUE;
    startup=(void*)GetProcAddress(plat,"MFStartup");
    shutdown_mf=(void*)GetProcAddress(plat,"MFShutdown");
    open_file=(void*)GetProcAddress(plat,"MFCreateFile");
    new_attrs=(void*)GetProcAddress(plat,"MFCreateAttributes");
    new_type=(void*)GetProcAddress(plat,"MFCreateMediaType");
    new_reader=(void*)GetProcAddress(rw,"MFCreateSourceReaderFromByteStream");
    available=startup && shutdown_mf && open_file && new_attrs && new_type && new_reader &&
              SUCCEEDED(startup(MF_VERSION,MFSTARTUP_LITE));
    if (available) start_frames();
    return TRUE;
}

// Called after the inspector and all thumbnail workers have joined.
#ifdef HAREPATH_VIDEO_PACK
static void close_pack(void);
#endif
void video_close(void) {
#ifdef HAREPATH_VIDEO_PACK
    close_pack();
#endif
    if (available) { stop_frames(); shutdown_mf(); }
    if (rw) FreeLibrary(rw);
    if (plat) FreeLibrary(plat);
    available=FALSE;plat=NULL;rw=NULL;
    InitOnceInitialize(&once);
}

static uint8_t clamp8(int x) { return x<0 ? 0 : x>255 ? 255 : (uint8_t)x; }

// Convert only the output pixels. The NV12 buffer can include padding around
// the visible area. Validate both planes and all crop bounds before reading.
static int reduce_nv12(const BYTE *data,DWORD size,UINT32 stride,IMFMediaType *actual,UINT64 native,
                       UINT32 edge,uint8_t *out,HarepathFileInfo *meta) {
    GUID format;
    UINT64 dims=0;
    if (FAILED(IMFMediaType_GetGUID(actual,&MF_MT_SUBTYPE,&format)) ||
        !IsEqualGUID(&format,&MFVideoFormat_NV12) ||
        FAILED(IMFMediaType_GetUINT64(actual,&MF_MT_FRAME_SIZE,&dims))) return 0;
    UINT32 sw=native>>32,sh=(UINT32)native;
    UINT32 aw=dims>>32,ah=(UINT32)dims;
    if (!sw || !sh || aw<sw || ah<sh || aw>4352 || ah>4352 ||
        (aw&1) || (ah&1) || !data || size<aw*ah*3/2) return 0;
    UINT32 pitch=stride ? stride : aw;
    if (stride && (stride>8192 || size!=stride*ah*3/2)) return 0;
    if (!stride && size!=aw*ah*3/2) IMFMediaType_GetUINT32(actual,&MF_MT_DEFAULT_STRIDE,&pitch);
    if (pitch<aw || pitch>8192 || (pitch&1) || size<pitch*ah*3/2) return 0;
    UINT32 left=0,top=0;
    MFVideoArea view={0};
    if (SUCCEEDED(IMFMediaType_GetBlob(actual,&MF_MT_MINIMUM_DISPLAY_APERTURE,
                    (UINT8*)&view,sizeof(view),NULL)) &&
        view.OffsetX.value>=0 && view.OffsetY.value>=0 && view.Area.cx>0 && view.Area.cy>0 &&
        (UINT32)(view.OffsetX.value+view.Area.cx)<=aw && (UINT32)(view.OffsetY.value+view.Area.cy)<=ah) {
        left=view.OffsetX.value;top=view.OffsetY.value;sw=view.Area.cx;sh=view.Area.cy;
    }
    UINT32 matrix=0,range=0;
    IMFMediaType_GetUINT32(actual,&MF_MT_YUV_MATRIX,&matrix);
    IMFMediaType_GetUINT32(actual,&MF_MT_VIDEO_NOMINAL_RANGE,&range);
    BOOL hd=matrix ? matrix==MFVideoTransferMatrix_BT709 : sw>=1280 || sh>=720;
    BOOL full=range==MFNominalRange_0_255;
    UINT32 w=sw,h=sh;
    if (w>edge || h>edge) {
        UINT32 big=w>h?w:h;
        w=(w*edge+big/2)/big;
        h=(h*edge+big/2)/big;
    }
    if (!w || !h || w>edge || h>edge) return 0;
    const BYTE *uv=data+pitch*ah;
    for (UINT32 y=0;y<h;y++) {
        UINT32 ay=top+(4*y+1)*sh/(4*h),by=top+(4*y+3)*sh/(4*h);
        for (UINT32 x=0;x<w;x++) {
            UINT32 ax=left+(4*x+1)*sw/(4*w),bx=left+(4*x+3)*sw/(4*w);
            UINT32 i=ay*pitch+ax,j=by*pitch+bx;
            UINT32 u0=(ay/2)*pitch+(ax&~1u),u1=(by/2)*pitch+(bx&~1u);
            int l=(data[i]+data[j]+data[ay*pitch+bx]+data[by*pitch+ax]+2)/4;
            int u=(uv[u0]+uv[u1]+1)/2-128,v=(uv[u0+1]+uv[u1+1]+1)/2-128;
            int a=full ? l*256 : (l-16)*298;
            if (full) {u=u*224/255;v=v*224/255;}
            *out++=clamp8((a+(hd?459:409)*v+128)>>8);
            *out++=clamp8((a-(hd?55:100)*u-(hd?136:208)*v+128)>>8);
            *out++=clamp8((a+(hd?541:516)*u+128)>>8);
            *out++=255;
        }
    }
    meta->bytes=w;meta->stamp=h;
    return 1;
}

// Ask for a read-only surface first. Lock() can copy both complete planes
// out and back even when a thumbnail only touches a small sample of them.
// Use the generic lock for layouts where either plane offset is ambiguous.
static int from_buffer(IMFMediaBuffer *buffer,IMFMediaType *actual,UINT64 dims,UINT32 edge,
                       uint8_t *out,HarepathFileInfo *meta) {
    IMF2DBuffer2 *frame=NULL;
    BYTE *data=NULL;
    DWORD size=0;
    int ok=0;
    if (SUCCEEDED(IMFMediaBuffer_QueryInterface(buffer,&IID_IMF2DBuffer2,(void**)&frame))) {
        LONG pitch=0;
        BYTE *start=NULL;
        if (SUCCEEDED(IMF2DBuffer2_Lock2DSize(frame,MF2DBuffer_LockFlags_Read,&data,&pitch,&start,&size))) {
            if (data==start && pitch>0) {
                ok=reduce_nv12(data,size,(UINT32)pitch,actual,dims,edge,out,meta);
            }
            IMF2DBuffer2_Unlock2D(frame);
        }
        IMF2DBuffer2_Release(frame);
    }
    if (ok || FAILED(IMFMediaBuffer_Lock(buffer,&data,NULL,&size))) return ok;
    ok=reduce_nv12(data,size,0,actual,dims,edge,out,meta);
    IMFMediaBuffer_Unlock(buffer);
    return ok;
}

#include "first_frame_win.h"

// Use the H.264 transform's thumbnail mode. A worker count of 1 leaves
// thread selection to the decoder. Limit concurrent transforms separately.
static void thumbnail_mode(IMFSourceReader *reader, DWORD id) {
    IMFSourceReaderEx *ex=NULL;
    IMFTransform *dec=NULL;
    IMFAttributes *settings=NULL;
    GUID category;
    HRESULT a=IMFSourceReader_QueryInterface(reader,&IID_IMFSourceReaderEx,(void**)&ex);
    if (SUCCEEDED(a) && ex) a=IMFSourceReaderEx_GetTransformForStream(ex,id,0,&category,&dec);
    if (SUCCEEDED(a) && dec) a=IMFTransform_GetAttributes(dec,&settings);
    if (SUCCEEDED(a) && settings) {
        IMFAttributes_SetUINT32(settings,&CODECAPI_AVDecVideoThumbnailGenerationMode,TRUE);
        IMFAttributes_SetUINT32(settings,&CODECAPI_AVDecNumWorkerThreads,1);
    }
    if (settings) IMFAttributes_Release(settings);
    if (dec) IMFTransform_Release(dec);
    if (ex) IMFSourceReaderEx_Release(ex);
}

// Some phone clips and exports open on a black frame. Try one bounded
// seek in that case, keeping the original if the source cannot seek.
static int dark_frame(const uint8_t *rgba,const HarepathFileInfo *meta) {
    unsigned area=(unsigned)(meta->bytes*meta->stamp);
    if (!area) return 0;
    for (unsigned i=0;i<area;i+=1+area/100) {
        const uint8_t *p=rgba+i*4;
        if (p[0]>20 || p[1]>20 || p[2]>20) return 0;
    }
    return 1;
}

static int try_later(IMFSourceReader *reader,const uint8_t *rgba,HarepathFileInfo *meta) {
    if (!dark_frame(rgba,meta)) return 0;
    PROPVARIANT length={0};
    HRESULT hr=IMFSourceReader_GetPresentationAttribute(reader,MF_SOURCE_READER_MEDIASOURCE,
                                                       &MF_PD_DURATION,&length);
    UINT64 duration=SUCCEEDED(hr) && length.vt==VT_UI8?length.uhVal.QuadPart:0;
    PropVariantClear(&length);
    if (duration<5000000) return 0;
    PROPVARIANT pos={.vt=VT_I8};
    pos.hVal.QuadPart=duration>100000000?50000000:(LONGLONG)duration/2;
    return SUCCEEDED(IMFSourceReader_SetCurrentPosition(reader,&GUID_NULL,&pos));
}

// Queue in arrival order. Otherwise a newly opened lookahead video can
// repeatedly take the next free decoder ahead of a visible tile.
// Waiters live on their owner's stack and are unlinked under decoder_lock.
typedef struct DecoderWait {
    struct DecoderWait *next;
    unsigned required;
    int granted;
    CONDITION_VARIABLE ready;
} DecoderWait;
static SRWLOCK decoder_lock=SRWLOCK_INIT;
static DecoderWait *decoder_head, *decoder_tail;
enum { DECODER_SLOTS=24 };
static unsigned decoder_slots=DECODER_SLOTS;

static void admit_waiters(void) {
    while (decoder_head && decoder_slots>=decoder_head->required) {
        DecoderWait *next=decoder_head;
        decoder_head=next->next;
        if (!decoder_head) decoder_tail=NULL;
        decoder_slots-=next->required;
        next->granted=1;
        WakeConditionVariable(&next->ready);
    }
}

static int acquire_decoder(unsigned need) {
    if (!need || need>DECODER_SLOTS) return 0;
    AcquireSRWLockExclusive(&decoder_lock);
    if (!decoder_head && decoder_slots>=need) {
        decoder_slots-=need;
        ReleaseSRWLockExclusive(&decoder_lock);
        return 1;
    }
    DecoderWait waiter={.required=need};
    InitializeConditionVariable(&waiter.ready);
    if (decoder_tail) decoder_tail->next=&waiter;
    else decoder_head=&waiter;
    decoder_tail=&waiter;
    while (!waiter.granted) {
        if (!SleepConditionVariableSRW(&waiter.ready,&decoder_lock,INFINITE,0) && !waiter.granted) {
            // Unlink this stack object before returning, even on a wait error.
            DecoderWait *prev=NULL;
            for (DecoderWait *it=decoder_head; it!=&waiter; it=it->next) prev=it;
            if (prev) prev->next=waiter.next;
            else decoder_head=waiter.next;
            if (decoder_tail==&waiter) decoder_tail=prev;
            admit_waiters();
            break;
        }
    }
    ReleaseSRWLockExclusive(&decoder_lock);
    return waiter.granted;
}

static void release_decoder(unsigned slots) {
    AcquireSRWLockExclusive(&decoder_lock);
    decoder_slots+=slots;
    admit_waiters();
    ReleaseSRWLockExclusive(&decoder_lock);
}

// Budget 24 units across active transforms. On a roomy machine this is
// twelve 720p streams or eight 4K streams. With less available memory,
// fall back to six, four or two 4K streams. Each reservation keeps its
// original cost until the decoder releases its reference frames.
static unsigned decoder_cost(UINT32 pixels,ULONGLONG available_gib) {
    if (available_gib<2) return pixels>2100000 ? 12 : 6;
    if (pixels>2100000) {
        if (available_gib<6) return 6;
        return available_gib<12 ? 4 : 3;
    }
    return pixels<=1280*720 && available_gib>=6 ? 2 : 3;
}

#ifdef HAREPATH_VIDEO_PACK
#include "video_pack_win.h"
#endif

// Open a checked local file as raw bytes. Do not feed user paths to a URL
// resolver. The quick path handles H.264 in ISO-BMFF files only.
int video_frame(const wchar_t *path,UINT32 edge,uint8_t *out,HarepathFileInfo *meta) {
    const wchar_t *suffix=wcsrchr(path,L'.');
    if (!suffix || (_wcsicmp(suffix,L".mp4") && _wcsicmp(suffix,L".m4v") && _wcsicmp(suffix,L".mov"))) return 0;
    if (!edge || edge>768) return 0;
#ifdef HAREPATH_VIDEO_PACK
    if (read_pack(path,edge,out,meta)) return 1;
#endif
    if (!InitOnceExecuteOnce(&once,initialize,NULL,NULL) || !available) return 0;
    IMFByteStream *bytes=NULL;
    IMFAttributes *attr=NULL;
    IMFSourceReader *reader=NULL;
    IMFMediaType *source=NULL,*type=NULL,*actual=NULL;
    IMFSample *sample=NULL;
    IMFMediaBuffer *buffer=NULL;
    UINT64 dims=0;
    UINT32 rot=0;
    GUID codec;
    int ok=0;
    unsigned slots=0;
    const DWORD id=MF_SOURCE_READER_FIRST_VIDEO_STREAM;
#define REQUEST(expr) do {if (FAILED(expr)) goto done;} while(0)
    REQUEST(open_file(MF_ACCESSMODE_READ,MF_OPENMODE_FAIL_IF_NOT_EXIST,MF_FILEFLAGS_NONE,path,&bytes));
    unsigned char head[16]={0};ULONG got=0;
    REQUEST(IMFByteStream_Read(bytes,head,sizeof(head),&got));
    if (got<12 || memcmp(head+4,"ftyp",4)) goto done;
    REQUEST(IMFByteStream_SetCurrentPosition(bytes,0));
    REQUEST(new_attrs(&attr,2));
    REQUEST(IMFAttributes_SetUINT32(attr,&MF_LOW_LATENCY,TRUE));
    REQUEST(IMFAttributes_SetUINT32(attr,&MF_SOURCE_READER_DISABLE_DXVA,TRUE));
    REQUEST(new_reader(bytes,attr,&reader));
    REQUEST(IMFSourceReader_SetStreamSelection(reader,MF_SOURCE_READER_ALL_STREAMS,FALSE));
    REQUEST(IMFSourceReader_SetStreamSelection(reader,id,TRUE));
    REQUEST(IMFSourceReader_GetNativeMediaType(reader,id,0,&source));
    REQUEST(IMFMediaType_GetGUID(source,&MF_MT_SUBTYPE,&codec));
    if (!IsEqualGUID(&codec,&MFVideoFormat_H264)) goto done;
    REQUEST(IMFMediaType_GetUINT64(source,&MF_MT_FRAME_SIZE,&dims));
    UINT32 width=dims>>32,height=(UINT32)dims;
    if (!width || !height || width>4096 || height>4096 || width*height>4096*2304) goto done;
    MEMORYSTATUSEX memory={.dwLength=sizeof(memory)};
    ULONGLONG available_gib=GlobalMemoryStatusEx(&memory) ? memory.ullAvailPhys>>30 : 2;
    unsigned need=decoder_cost(width*height,available_gib);
    if (!acquire_decoder(need)) goto done;
    slots=need;
    IMFMediaType_GetUINT32(source,&MF_MT_VIDEO_ROTATION,&rot);
    ok=first_frame(reader,source,dims,edge,out,meta);
    if (ok) {
        if (!try_later(reader,out,meta)) goto done;
    } else {
        PROPVARIANT origin={.vt=VT_I8};
        REQUEST(IMFSourceReader_SetCurrentPosition(reader,&GUID_NULL,&origin));
    }
    REQUEST(new_type(&type));
    REQUEST(IMFMediaType_SetGUID(type,&MF_MT_MAJOR_TYPE,&MFMediaType_Video));
    REQUEST(IMFMediaType_SetGUID(type,&MF_MT_SUBTYPE,&MFVideoFormat_NV12));
    REQUEST(IMFSourceReader_SetCurrentMediaType(reader,id,NULL,type));
    thumbnail_mode(reader,id);
    for (int attempt=ok;attempt<2;attempt++) {
        for (int i=0;i<8 && !sample;i++) {
            DWORD flags=0;LONGLONG stamp=0;
            REQUEST(IMFSourceReader_ReadSample(reader,id,0,NULL,&flags,&stamp,&sample));
            if (flags&(MF_SOURCE_READERF_ERROR|MF_SOURCE_READERF_ENDOFSTREAM)) break;
        }
        if (!sample) goto done;
        REQUEST(IMFSourceReader_GetCurrentMediaType(reader,id,&actual));
        REQUEST(IMFSample_ConvertToContiguousBuffer(sample,&buffer));
        ok=from_buffer(buffer,actual,dims,edge,out,meta);
        if (!ok || attempt || !try_later(reader,out,meta)) break;
        IMFMediaBuffer_Release(buffer);buffer=NULL;
        IMFSample_Release(sample);sample=NULL;
        IMFMediaType_Release(actual);actual=NULL;
    }
done:
#undef REQUEST
    // MF describes the stored orientation. Apply its inverse for display.
    if (ok) meta->flags=rot==90?6:rot==270?8:rot==180?3:1;
    if (buffer) IMFMediaBuffer_Release(buffer);
    if (sample) IMFSample_Release(sample);
    if (actual) IMFMediaType_Release(actual);
    if (type) IMFMediaType_Release(type);
    if (source) IMFMediaType_Release(source);
    if (reader) IMFSourceReader_Release(reader);
    if (attr) IMFAttributes_Release(attr);
    if (bytes) IMFByteStream_Release(bytes);
    if (slots) release_decoder(slots);
    return ok;
}
