#include "win.h"
#include <wincodec.h>
#include <thumbcache.h>

// All work is confined to the calling worker. Never hand a COM pointer,
// decoder, shell item, file handle or HBITMAP across an executor boundary.
static HRESULT start_apartment(void) {
    return CoInitializeEx(NULL,COINIT_MULTITHREADED|COINIT_DISABLE_OLE1DDE);
}

// Ask the Windows JPEG codec for a reduced raster. The stream borrows the
// checked, bounded file bytes only until the decoder has finished copying.
uint32_t vena_jpeg(const uint8_t *data,size_t len,uint32_t sw,uint32_t sh,
                   uint32_t w,uint32_t h,uint8_t *out,size_t cap) {
    if (!data || len<3 || len>32u*1024*1024 || !out || !w || !h ||
        w>768 || h>768 || (uint64_t)sw*sh>32000000 || w>sw || h>sh || cap<4u*w*h) return 0;
    HRESULT init=start_apartment();
    if (FAILED(init) && init!=RPC_E_CHANGED_MODE) return 0;
    IWICImagingFactory *f=NULL;
    IWICStream *stream=NULL;
    IWICBitmapDecoder *decoder=NULL;
    IWICBitmapFrameDecode *frame=NULL;
    IWICBitmapScaler *scaler=NULL;
    IWICFormatConverter *convert=NULL;
    HRESULT hr=CoCreateInstance(&CLSID_WICImagingFactory,NULL,CLSCTX_INPROC_SERVER,
        &IID_IWICImagingFactory,(void**)&f);
    if (SUCCEEDED(hr)) hr=IWICImagingFactory_CreateStream(f,&stream);
    if (SUCCEEDED(hr)) hr=IWICStream_InitializeFromMemory(stream,(BYTE*)data,(DWORD)len);
    if (SUCCEEDED(hr)) hr=CoCreateInstance(&CLSID_WICJpegDecoder,NULL,CLSCTX_INPROC_SERVER,
        &IID_IWICBitmapDecoder,(void**)&decoder);
    if (SUCCEEDED(hr)) hr=IWICBitmapDecoder_Initialize(decoder,(IStream*)stream,WICDecodeMetadataCacheOnDemand);
    if (SUCCEEDED(hr)) hr=IWICBitmapDecoder_GetFrame(decoder,0,&frame);
    UINT width=0,height=0;
    if (SUCCEEDED(hr)) hr=IWICBitmapFrameDecode_GetSize(frame,&width,&height);
    if (SUCCEEDED(hr) && (width!=sw || height!=sh)) hr=E_INVALIDARG;
    IWICBitmapSource *source=(IWICBitmapSource*)frame;
    if (SUCCEEDED(hr) && (w!=width || h!=height)) {
        hr=IWICImagingFactory_CreateBitmapScaler(f,&scaler);
        if (SUCCEEDED(hr)) hr=IWICBitmapScaler_Initialize(scaler,source,w,h,WICBitmapInterpolationModeFant);
        source=(IWICBitmapSource*)scaler;
    }
    if (SUCCEEDED(hr)) hr=IWICImagingFactory_CreateFormatConverter(f,&convert);
    if (SUCCEEDED(hr)) hr=IWICFormatConverter_Initialize(convert,source,&GUID_WICPixelFormat32bppRGBA,
        WICBitmapDitherTypeNone,NULL,0.0,WICBitmapPaletteTypeCustom);
    if (SUCCEEDED(hr)) hr=IWICFormatConverter_CopyPixels(convert,NULL,4*w,4*w*h,out);
    if (convert) IWICFormatConverter_Release(convert);
    if (scaler) IWICBitmapScaler_Release(scaler);
    if (frame) IWICBitmapFrameDecode_Release(frame);
    if (decoder) IWICBitmapDecoder_Release(decoder);
    if (stream) IWICStream_Release(stream);
    if (f) IWICImagingFactory_Release(f);
    if (SUCCEEDED(init)) CoUninitialize();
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
    HRESULT init=start_apartment();
    if (FAILED(init) && init!=RPC_E_CHANGED_MODE) {free(path);return 0;}
    if (!still && video_frame(path,edge,out,meta)) {
        free(path);
        if (SUCCEEDED(init)) CoUninitialize();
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
    if (SUCCEEDED(init)) CoUninitialize();
    return ok;
}
