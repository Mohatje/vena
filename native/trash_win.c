#include "win.h"

// A per-item shell sink vetoes non-recyclable operations and captures the actual
// recycled shell item. This PIDL is kept only in the in-memory undo journal.
typedef IFileOperationProgressSink Sink;
typedef struct { Sink api; LONG references; HRESULT status; PIDLIST_ABSOLUTE recycled; DWORD flags; } Watch;

static HRESULT STDMETHODCALLTYPE query(Sink *s, REFIID iid, void **out) {
    if (!out) return E_POINTER;
    *out=NULL;
    if (!IsEqualIID(iid,&IID_IUnknown) && !IsEqualIID(iid,&IID_IFileOperationProgressSink)) return E_NOINTERFACE;
    IFileOperationProgressSink_AddRef(s);
    *out=s;
    return S_OK;
}
static ULONG STDMETHODCALLTYPE retain(Sink *s) { return InterlockedIncrement(&((Watch*)s)->references); }
static ULONG STDMETHODCALLTYPE release(Sink *s) { return InterlockedDecrement(&((Watch*)s)->references); }

static HRESULT STDMETHODCALLTYPE pre_delete(Sink *s,DWORD flags,IShellItem *item) {
    (void)item;
    Watch *w=(Watch*)s;
    w->flags=flags;
    if (harepath_stopped() || !(flags&TSF_DELETE_RECYCLE_IF_POSSIBLE)) {
        w->status=HRESULT_FROM_WIN32(harepath_stopped()?ERROR_CANCELLED:ERROR_NOT_SUPPORTED);
        return E_ABORT;
    }
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE post_delete(Sink *s,DWORD flags,IShellItem *item,HRESULT hr,IShellItem *created) {
    (void)flags;(void)item;
    Watch *w=(Watch*)s;
    w->status=hr;
    if (SUCCEEDED(hr) && created) {
        CoTaskMemFree((void*)w->recycled);
        w->recycled=NULL;
        w->status=SHGetIDListFromObject((IUnknown*)created,&w->recycled);
    }
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE tick(Sink *s,UINT total,UINT done) {
    (void)s;(void)done;(void)total;return harepath_stopped()?E_ABORT:S_OK;
}
static HRESULT STDMETHODCALLTYPE no_args(Sink *s) { (void)s;return S_OK; }
static HRESULT STDMETHODCALLTYPE finished(Sink *s,HRESULT hr) { (void)s;(void)hr;return S_OK; }
static HRESULT STDMETHODCALLTYPE pre_name(Sink*,DWORD,IShellItem*,LPCWSTR) { return S_OK; }
static HRESULT STDMETHODCALLTYPE post_name(Sink*,DWORD,IShellItem*,LPCWSTR,HRESULT,IShellItem*) { return S_OK; }
static HRESULT STDMETHODCALLTYPE pre_move(Sink*,DWORD,IShellItem*,IShellItem*,LPCWSTR) { return S_OK; }
static HRESULT STDMETHODCALLTYPE post_move(Sink*,DWORD,IShellItem*,IShellItem*,LPCWSTR,HRESULT,IShellItem*) { return S_OK; }
static HRESULT STDMETHODCALLTYPE post_new(Sink*,DWORD,IShellItem*,LPCWSTR,LPCWSTR,DWORD,HRESULT,IShellItem*) { return S_OK; }

static IFileOperationProgressSinkVtbl events={
    query,retain,release,no_args,finished,pre_name,post_name,pre_move,post_move,pre_move,post_move,
    pre_delete,post_delete,pre_name,post_new,tick,no_args,no_args,no_args
};
static HRESULT run_op(IFileOperation *operation) {
    HRESULT hr=IFileOperation_PerformOperations(operation);
    BOOL aborted=TRUE;
    if (SUCCEEDED(hr)) hr=IFileOperation_GetAnyOperationsAborted(operation,&aborted);
    if (SUCCEEDED(hr) && aborted) hr=HRESULT_FROM_WIN32(ERROR_CANCELLED);
    return hr;
}
static HRESULT create_op(IFileOperation **op,DWORD flags) {
    HRESULT hr=CoCreateInstance(&CLSID_FileOperation,NULL,CLSCTX_INPROC_SERVER,&IID_IFileOperation,(void**)op);
    if (SUCCEEDED(hr)) hr=IFileOperation_SetOperationFlags(*op,flags|FOF_NOERRORUI|FOF_SILENT|FOFX_EARLYFAILURE);
    return hr;
}
uint64_t harepath_trash(const uint8_t *s,size_t n,uint8_t *out,size_t cap,HarepathFileInfo *meta) {
    wchar_t *path=absolute_path(s,n);
    if (!path || wcslen(path)<=3 || path[1]!=L':' || path[2]!=L'\\') {
        free(path);meta->error=ERROR_NOT_SUPPORTED;return 0;
    }
    wchar_t root[]={path[0],L':',L'\\',0};
    if (GetDriveTypeW(root)!=DRIVE_FIXED) {free(path);meta->error=ERROR_NOT_SUPPORTED;return 0;}
    HRESULT init=CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);
    if (FAILED(init)) {free(path);meta->error=win_hresult(init);return 0;}
    SHQUERYRBINFO info={.cbSize=sizeof(info)};
    HRESULT hr=SHQueryRecycleBinW(root,&info);
    IShellItem *item=NULL;
    IFileOperation *op=NULL;
    Watch w={.api={&events},.references=1,.status=E_PENDING};
    if (SUCCEEDED(hr)) hr=SHCreateItemFromParsingName(path,NULL,&IID_IShellItem,(void**)&item);
    if (SUCCEEDED(hr)) hr=create_op(&op,FOFX_RECYCLEONDELETE|FOFX_ADDUNDORECORD|FOF_NOCONFIRMATION|FOF_WANTNUKEWARNING);
    if (SUCCEEDED(hr)) hr=IFileOperation_DeleteItem(op,item,&w.api);
    if (SUCCEEDED(hr)) hr=run_op(op);
    if (w.status!=E_PENDING && (SUCCEEDED(hr)||FAILED(w.status))) hr=w.status;
    size_t written=0;
    if (w.recycled) {
        size_t len=ILGetSize(w.recycled);
        if (len<=cap) {memcpy(out,(void*)w.recycled,len);written=len;}
        CoTaskMemFree((void*)w.recycled);
    }
    meta->flags=w.flags;
    meta->error=win_hresult(hr);
    if (op) IFileOperation_Release(op);
    if (item) IShellItem_Release(item);
    CoUninitialize();free(path);
    return written;
}

uint32_t harepath_restore(const uint8_t *s,size_t n,const uint8_t *pidl,size_t size) {
    if (size<4 || size>65536) return ERROR_INVALID_DATA;
    wchar_t *path=absolute_path(s,n);
    if (!path) return ERROR_INVALID_NAME;
    if (GetFileAttributesW(path)!=INVALID_FILE_ATTRIBUTES) {free(path);return ERROR_ALREADY_EXISTS;}
    wchar_t *name=wcsrchr(path,L'\\');
    if (!name || name==path || name[1]==0) {free(path);return ERROR_INVALID_NAME;}
    *name++=0;
    wchar_t root[]={path[0],L':',L'\\',0};
    HRESULT init=CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);
    if (FAILED(init)) {free(path);return win_hresult(init);}
    IShellItem *item=NULL,*folder=NULL;
    IFileOperation *op=NULL;
    HRESULT hr=SHCreateItemFromIDList((PCIDLIST_ABSOLUTE)pidl,&IID_IShellItem,(void**)&item);
    if (SUCCEEDED(hr)) hr=SHCreateItemFromParsingName(wcslen(path)==2?root:path,NULL,&IID_IShellItem,(void**)&folder);
    // Even if something appeared between the guard and this call, never replace it.
    if (SUCCEEDED(hr)) hr=create_op(&op,FOF_RENAMEONCOLLISION|FOF_NOCONFIRMMKDIR);
    if (SUCCEEDED(hr)) hr=IFileOperation_MoveItem(op,item,folder,name,NULL);
    if (SUCCEEDED(hr)) hr=run_op(op);
    if (op) IFileOperation_Release(op);
    if (folder) IShellItem_Release(folder);
    if (item) IShellItem_Release(item);
    CoUninitialize();free(path);
    return win_hresult(hr);
}
