// Feed a single clean access unit from Media Foundation's MP4 reader to the
// Windows H.264 transform. The reader handles container parsing, sequence
// headers and the conversion to Annex B. A failed shortcut uses the ordinary
// reader with its built-in decoder and support for seeking past dark intros.
#include <mferror.h>
#include <wmcodecdsp.h>
#include <timeapi.h>

static HRESULT (WINAPI *new_sample)(IMFSample**);
static HRESULT (WINAPI *new_buffer)(DWORD,DWORD,IMFMediaBuffer**);

typedef struct {
    UINT64 dims, aspect;
    UINT32 matrix, range, interlace, n;
    BYTE header[512];
} StreamKey;

typedef struct {
    StreamKey input;
    IMFTransform *decoder;
    IMFMediaType *output;
    ULONGLONG used;
} FirstFrame;

// Only implicitly or explicitly MTA workers take leases. No reader, sample,
// output buffer or source file is shared. Reuse requires the exact SPS/PPS.
enum { STANDBY_LIMIT=12 };
static SRWLOCK pool_lock=SRWLOCK_INIT;
static FirstFrame standby[STANDBY_LIMIT];
static unsigned retained;
static PTP_TIMER expiry;
static BOOL armed, fine_clock;

static void drop_frame(FirstFrame f) {
    if (f.output) IMFMediaType_Release(f.output);
    if (f.decoder) IMFTransform_Release(f.decoder);
}

static void schedule_expiry(void) {
    ULARGE_INTEGER delay={.QuadPart=(ULONGLONG)-10000000LL};
    FILETIME when={delay.LowPart,delay.HighPart};
    SetThreadpoolTimer(expiry,&when,0,100);
    armed=TRUE;
}

static void CALLBACK retire_frames(PTP_CALLBACK_INSTANCE instance,void *arg,PTP_TIMER timer) {
    (void)instance;(void)arg;
    FirstFrame old[STANDBY_LIMIT];
    unsigned n=0;
    AcquireSRWLockExclusive(&pool_lock);
    ULONGLONG now=GetTickCount64();
    for (unsigned i=retained;i>0;) {
        --i;
        if (now-standby[i].used<1000) continue;
        old[n++]=standby[i];
        standby[i]=standby[--retained];
    }
    armed=FALSE;
    if (retained && timer==expiry) schedule_expiry();
    ReleaseSRWLockExclusive(&pool_lock);
    for (unsigned i=0;i<n;i++) drop_frame(old[i]);
}

static void start_frames(void) {
    new_sample=(void*)GetProcAddress(plat,"MFCreateSample");
    new_buffer=(void*)GetProcAddress(plat,"MFCreateAlignedMemoryBuffer");
    // On Windows 10 2004 and newer the timer request is scoped to the calling
    // process. A busy transform may otherwise wait an entire tick per frame.
    OSVERSIONINFOEXW os={.dwOSVersionInfoSize=sizeof(os),.dwBuildNumber=19041};
    fine_clock=VerifyVersionInfoW(&os,VER_BUILDNUMBER,VerSetConditionMask(0,VER_BUILDNUMBER,VER_GREATER_EQUAL));
    expiry=CreateThreadpoolTimer(retire_frames,NULL,NULL);
}

// Only called after all video work has joined. No new leases can start.
static void stop_frames(void) {
    AcquireSRWLockExclusive(&pool_lock);
    PTP_TIMER timer=expiry;
    expiry=NULL;
    ReleaseSRWLockExclusive(&pool_lock);
    if (timer) {
        SetThreadpoolTimer(timer,NULL,0,0);
        WaitForThreadpoolTimerCallbacks(timer,TRUE);
        CloseThreadpoolTimer(timer);
    }
    while (retained) drop_frame(standby[--retained]);
    armed=FALSE;
}

static FirstFrame borrow_frame(const StreamKey *key) {
    FirstFrame f={.input=*key},stale={0};
    AcquireSRWLockExclusive(&pool_lock);
    for (unsigned i=retained;i>0;) {
        --i;
        if (!memcmp(&standby[i].input,key,sizeof(*key))) {
            f=standby[i];
            standby[i]=standby[--retained];
            break;
        }
    }
    // A change of format must not double the decoder working set.
    if (!f.decoder && retained) stale=standby[--retained];
    ReleaseSRWLockExclusive(&pool_lock);
    drop_frame(stale);
    return f;
}

static void return_frame(FirstFrame f) {
    if (SUCCEEDED(IMFTransform_ProcessMessage(f.decoder,MFT_MESSAGE_COMMAND_FLUSH,0))) {
        AcquireSRWLockExclusive(&pool_lock);
        if (retained<STANDBY_LIMIT) {
            f.used=GetTickCount64();
            standby[retained++]=f;
            if (!armed) schedule_expiry();
            ReleaseSRWLockExclusive(&pool_lock);
            return;
        }
        ReleaseSRWLockExclusive(&pool_lock);
    }
    drop_frame(f);
}

static HRESULT set_nv12(FirstFrame *f) {
    for (unsigned i=0;i<16;i++) {
        IMFMediaType *type=NULL;
        if (FAILED(IMFTransform_GetOutputAvailableType(f->decoder,0,i,&type))) break;
        GUID codec;
        if (SUCCEEDED(IMFMediaType_GetGUID(type,&MF_MT_SUBTYPE,&codec)) &&
            IsEqualGUID(&codec,&MFVideoFormat_NV12) &&
            SUCCEEDED(IMFTransform_SetOutputType(f->decoder,0,type,0))) {
            if (f->output) IMFMediaType_Release(f->output);
            f->output=type;
            return S_OK;
        }
        IMFMediaType_Release(type);
    }
    return E_FAIL;
}

static HRESULT receive_frame(FirstFrame *f,IMFSample **image) {
    for (unsigned attempt=0;attempt<2;attempt++) {
        MFT_OUTPUT_STREAM_INFO info={0};
        HRESULT hr=IMFTransform_GetOutputStreamInfo(f->decoder,0,&info);
        if (FAILED(hr)) return hr;
        MFT_OUTPUT_DATA_BUFFER reply={0};
        if (!(info.dwFlags&(MFT_OUTPUT_STREAM_PROVIDES_SAMPLES|MFT_OUTPUT_STREAM_CAN_PROVIDE_SAMPLES))) {
            if (!info.cbSize || info.cbSize>32u*1024*1024 || info.cbAlignment>512) return E_FAIL;
            // MFCreateAlignedMemoryBuffer takes an alignment mask. The boundary
            // also covers the transform's smaller native SIMD alignment.
            IMFMediaBuffer *buf=NULL;
            hr=new_buffer(info.cbSize,MF_512_BYTE_ALIGNMENT,&buf);
            if (FAILED(hr)) return hr;
            hr=new_sample(&reply.pSample);
            if (SUCCEEDED(hr)) hr=IMFSample_AddBuffer(reply.pSample,buf);
            IMFMediaBuffer_Release(buf);
            if (FAILED(hr)) {
                if (reply.pSample) IMFSample_Release(reply.pSample);
                return hr;
            }
        }
        DWORD status=0;
        hr=IMFTransform_ProcessOutput(f->decoder,0,1,&reply,&status);
        if (reply.pEvents) IMFCollection_Release(reply.pEvents);
        if (SUCCEEDED(hr) && reply.pSample) {
            *image=reply.pSample;
            return S_OK;
        }
        if (reply.pSample) IMFSample_Release(reply.pSample);
        if (hr!=MF_E_TRANSFORM_STREAM_CHANGE || FAILED(set_nv12(f))) return E_FAIL;
    }
    return E_FAIL;
}

static int first_frame(IMFSourceReader *reader,IMFMediaType *source,UINT64 dims,UINT32 edge,
                       uint8_t *out,HarepathFileInfo *meta) {
    if (!new_sample || !new_buffer) return 0;
    IMFSample *packet=NULL,*image=NULL;
    IMFMediaBuffer *buffer=NULL;
    FirstFrame f={0};
    DWORD flags=0; LONGLONG stamp=0;
    UINT32 clean=0;
    int ok=0,reuse=0;
    BOOL timed=FALSE;
    StreamKey key={.dims=dims};
    APTTYPE apartment;
    APTTYPEQUALIFIER kind;
#define TAKE(expr) do {if (FAILED(expr)) goto done;} while(0)
    TAKE(IMFSourceReader_ReadSample(reader,MF_SOURCE_READER_FIRST_VIDEO_STREAM,0,NULL,&flags,&stamp,&packet));
    if (!packet || flags) goto done;
    TAKE(IMFSample_GetUINT32(packet,&MFSampleExtension_CleanPoint,&clean));
    if (!clean) goto done;
    if (expiry && SUCCEEDED(CoGetApartmentType(&apartment,&kind)) && apartment==APTTYPE_MTA &&
        SUCCEEDED(IMFMediaType_GetBlob(source,&MF_MT_MPEG_SEQUENCE_HEADER,key.header,sizeof(key.header),&key.n)) &&
        key.n>0) {
        IMFMediaType_GetUINT64(source,&MF_MT_PIXEL_ASPECT_RATIO,&key.aspect);
        IMFMediaType_GetUINT32(source,&MF_MT_YUV_MATRIX,&key.matrix);
        IMFMediaType_GetUINT32(source,&MF_MT_VIDEO_NOMINAL_RANGE,&key.range);
        IMFMediaType_GetUINT32(source,&MF_MT_INTERLACE_MODE,&key.interlace);
        f=borrow_frame(&key);
        reuse=1;
    }
    if (!f.decoder) {
        TAKE(CoCreateInstance(&CLSID_CMSH264DecoderMFT,NULL,CLSCTX_INPROC_SERVER,
                              &IID_IMFTransform,(void**)&f.decoder));
        IMFAttributes *settings=NULL;
        TAKE(IMFTransform_GetAttributes(f.decoder,&settings));
        IMFAttributes_SetUINT32(settings,&CODECAPI_AVDecVideoThumbnailGenerationMode,TRUE);
        IMFAttributes_SetUINT32(settings,&CODECAPI_AVDecNumWorkerThreads,1);
        IMFAttributes_SetUINT32(settings,&MF_LOW_LATENCY,TRUE);
        IMFAttributes_Release(settings);
        TAKE(IMFTransform_SetInputType(f.decoder,0,source,0));
        TAKE(set_nv12(&f));
        TAKE(IMFTransform_ProcessMessage(f.decoder,MFT_MESSAGE_NOTIFY_BEGIN_STREAMING,0));
    }
    if (fine_clock) timed=timeBeginPeriod(1)==0;
    TAKE(IMFTransform_ProcessMessage(f.decoder,MFT_MESSAGE_NOTIFY_START_OF_STREAM,0));
    TAKE(IMFTransform_ProcessInput(f.decoder,0,packet,0));
    TAKE(IMFTransform_ProcessMessage(f.decoder,MFT_MESSAGE_NOTIFY_END_OF_STREAM,0));
    TAKE(IMFTransform_ProcessMessage(f.decoder,MFT_MESSAGE_COMMAND_DRAIN,0));
    TAKE(receive_frame(&f,&image));
    TAKE(IMFSample_ConvertToContiguousBuffer(image,&buffer));
    ok=from_buffer(buffer,f.output,dims,edge,out,meta);
done:
#undef TAKE
    if (timed) timeEndPeriod(1);
    if (buffer) IMFMediaBuffer_Release(buffer);
    if (image) IMFSample_Release(image);
    if (packet) IMFSample_Release(packet);
    if (ok && reuse) return_frame(f);
    else drop_frame(f);
    return ok;
}
