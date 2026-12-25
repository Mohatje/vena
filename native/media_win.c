#include "win.h"
#include <wincodec.h>
#include <thumbcache.h>

// Keep a process-wide MTA alive and cache the agile IWICImagingFactory so
// thumbnail workers do not initialize/teardown COM and WIC on every image.
// All decoders, streams, shell items and bitmaps remain confined to the caller.
static SRWLOCK media_lock = SRWLOCK_INIT;
static CO_MTA_USAGE_COOKIE mta_cookie = NULL;
static IWICImagingFactory *shared_wic = NULL;

static int ensure_mta(void) {
    AcquireSRWLockExclusive(&media_lock);
    HRESULT hr = S_OK;
    if (!mta_cookie) hr = CoIncrementMTAUsage(&mta_cookie);
    ReleaseSRWLockExclusive(&media_lock);
    return SUCCEEDED(hr);
}

static IWICImagingFactory *get_wic_factory(void) {
    AcquireSRWLockExclusive(&media_lock);
    if (!mta_cookie && FAILED(CoIncrementMTAUsage(&mta_cookie))) {
        ReleaseSRWLockExclusive(&media_lock);
        return NULL;
    }
    if (!shared_wic) {
        (void)CoCreateInstance(&CLSID_WICImagingFactory,NULL,CLSCTX_INPROC_SERVER,
            &IID_IWICImagingFactory,(void**)&shared_wic);
    }
    IWICImagingFactory *f = shared_wic;
    if (f) IWICImagingFactory_AddRef(f);
    ReleaseSRWLockExclusive(&media_lock);
    return f;
}

void vena_close_media(void) {
    video_close();
    AcquireSRWLockExclusive(&media_lock);
    if (shared_wic) { IWICImagingFactory_Release(shared_wic); shared_wic = NULL; }
    if (mta_cookie) { CoDecrementMTAUsage(mta_cookie); mta_cookie = NULL; }
    ReleaseSRWLockExclusive(&media_lock);
}

// Ask the Windows WIC codec (JPEG or PNG) for a reduced RGBA raster. The stream
// borrows the checked, bounded file bytes only until the decoder finishes copying.
uint32_t vena_reduce(const uint8_t *data,size_t len,uint32_t sw,uint32_t sh,
                   uint32_t w,uint32_t h,uint8_t *out,size_t cap) {
    if (!data || len<8 || len>32u*1024*1024 || !out || !w || !h ||
        w>768 || h>768 || (uint64_t)sw*sh>32000000 || w>sw || h>sh || cap<4u*w*h) return 0;
    const GUID *container = NULL;
    if (data[0]==0xFF && data[1]==0xD8) container = &GUID_ContainerFormatJpeg;
    else if (data[0]==0x89 && data[1]=='P' && data[2]=='N' && data[3]=='G') container = &GUID_ContainerFormatPng;
    else return 0;

    IWICImagingFactory *f = get_wic_factory();
    if (!f) return 0;
    IWICStream *stream=NULL;
    IWICBitmapDecoder *decoder=NULL;
    IWICBitmapFrameDecode *frame=NULL;
    IWICBitmapScaler *scaler=NULL;
    IWICFormatConverter *convert=NULL;
    HRESULT hr=IWICImagingFactory_CreateStream(f,&stream);
    if (SUCCEEDED(hr)) hr=IWICStream_InitializeFromMemory(stream,(BYTE*)data,(DWORD)len);
    if (SUCCEEDED(hr)) hr=IWICImagingFactory_CreateDecoder(f,container,NULL,&decoder);
    if (SUCCEEDED(hr)) hr=IWICBitmapDecoder_Initialize(decoder,(IStream*)stream,WICDecodeMetadataCacheOnDemand);
    if (SUCCEEDED(hr)) hr=IWICBitmapDecoder_GetFrame(decoder,0,&frame);
    UINT width=0,height=0;
    if (SUCCEEDED(hr)) hr=IWICBitmapFrameDecode_GetSize(frame,&width,&height);
    if (SUCCEEDED(hr) && (width!=sw || height!=sh)) hr=E_INVALIDARG;
    IWICBitmapSource *source=(IWICBitmapSource*)frame;
    if (SUCCEEDED(hr) && (w!=width || h!=height)) {
        hr=IWICImagingFactory_CreateBitmapScaler(f,&scaler);
        // Area filtering prevents high-frequency patterns folding into false
        // details in the thumbnails and inspector when reducing large images.
        if (SUCCEEDED(hr)) hr=IWICBitmapScaler_Initialize(scaler,source,w,h,WICBitmapInterpolationModeFant);
        source=(IWICBitmapSource*)scaler;
    }
    if (SUCCEEDED(hr)) {
        WICPixelFormatGUID pf;
        if (SUCCEEDED(IWICBitmapSource_GetPixelFormat(source,&pf)) && IsEqualGUID(&pf,&GUID_WICPixelFormat32bppRGBA)) {
            hr=IWICBitmapSource_CopyPixels(source,NULL,4*w,4*w*h,out);
        } else {
            hr=IWICImagingFactory_CreateFormatConverter(f,&convert);
            if (SUCCEEDED(hr)) hr=IWICFormatConverter_Initialize(convert,source,&GUID_WICPixelFormat32bppRGBA,
                WICBitmapDitherTypeNone,NULL,0.0,WICBitmapPaletteTypeCustom);
            if (SUCCEEDED(hr)) hr=IWICFormatConverter_CopyPixels(convert,NULL,4*w,4*w*h,out);
        }
    }
    if (convert) IWICFormatConverter_Release(convert);
    if (scaler) IWICBitmapScaler_Release(scaler);
    if (frame) IWICBitmapFrameDecode_Release(frame);
    if (decoder) IWICBitmapDecoder_Release(decoder);
    if (stream) IWICStream_Release(stream);
    IWICImagingFactory_Release(f);
    return SUCCEEDED(hr);
}

// Use the system's isolated media providers. WTS_EXTRACTDONOTCACHE avoids
// persistent thumbnail writes. Do not accept file-type icons as video frames.
uint32_t vena_poster(const uint8_t *s,size_t n,uint32_t edge,uint32_t still,uint8_t *out,size_t cap,
                     VenaFileInfo *meta) {
    if (!out || !edge || edge>768 || cap<edge*edge*4 || !meta) return 0;
    wchar_t *path=absolute_path(s,n);
    if (!path || wcslen(path)<3 || path[1]!=L':') { free(path);return 0; }
    wchar_t root[]={path[0],L':',L'\\',0};
    DWORD drive=GetDriveTypeW(root);
    DWORD attr=GetFileAttributesW(path);
    if ((drive!=DRIVE_FIXED && drive!=DRIVE_REMOVABLE) || attr==INVALID_FILE_ATTRIBUTES ||
        (attr&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_OFFLINE|
               FILE_ATTRIBUTE_RECALL_ON_OPEN|FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS))) {
        free(path);return 0;
    }
    if (!ensure_mta()) {free(path);return 0;}
    if (!still && video_frame(path,edge,out,meta)) {
        free(path);
        return 1;
    }
    IShellItem *item=NULL;
    IThumbnailCache *cache=NULL;
    ISharedBitmap *image=NULL;
    HBITMAP bitmap=NULL;
    HRESULT hr=SHCreateItemFromParsingName(path,NULL,&IID_IShellItem,(void**)&item);
    free(path);
    if (SUCCEEDED(hr)) hr=CoCreateInstance(&CLSID_LocalThumbnailCache,NULL,CLSCTX_INPROC_SERVER,
                                             &IID_IThumbnailCache,(void**)&cache);
    if (SUCCEEDED(hr)) hr=IThumbnailCache_GetThumbnail(cache,item,edge,
        WTS_EXTRACTDONOTCACHE|WTS_SCALETOREQUESTEDSIZE,&image,NULL,NULL);
    if (SUCCEEDED(hr) && image) hr=ISharedBitmap_GetSharedBitmap(image,&bitmap);
    uint32_t ok=0;
    BITMAP bm={0};
    if (SUCCEEDED(hr) && bitmap && GetObjectW(bitmap,sizeof(bm),&bm) &&
        bm.bmWidth>0 && bm.bmHeight>0 && (UINT)bm.bmWidth<=edge && (UINT)bm.bmHeight<=edge) {
        UINT w=bm.bmWidth,h=bm.bmHeight;
        BITMAPINFO b={0};
        b.bmiHeader=(BITMAPINFOHEADER){.biSize=sizeof(BITMAPINFOHEADER),.biWidth=bm.bmWidth,
            .biHeight=-bm.bmHeight,.biPlanes=1,.biBitCount=32,.biCompression=BI_RGB};
        HDC dc=CreateCompatibleDC(NULL);
        if (dc && GetDIBits(dc,bitmap,0,h,out,&b,DIB_RGB_COLORS)==(int)h) {
            for (size_t i=0;i<4*w*h;i+=4) {
                uint8_t tmp=out[i];out[i]=out[i+2];out[i+2]=tmp;out[i+3]=255;
            }
            meta->bytes=w;meta->stamp=h;ok=1;
        }
        if (dc) DeleteDC(dc);
    }
    // The bitmap belongs to ISharedBitmap.
    if (image) ISharedBitmap_Release(image);
    if (cache) IThumbnailCache_Release(cache);
    if (item) IShellItem_Release(item);
    return ok;
}
