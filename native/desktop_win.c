#include "win.h"
#include <commctrl.h>
#include <windowsx.h>
#include <shlguid.h>

// Blood's Win32 host owns its HWND and primary-button stream. The subclass
// adds desktop-only events and never touches the host's internal structs.
extern uint64_t blood_ui_post_event(uint64_t,uint64_t,uint64_t,int64_t,int64_t);
// blood_ui_post_event takes Blood's public event and modifier values.
enum { V_KEY=7,V_OPT=4 };
enum { V_POINTER_MOVE=3,V_RIGHT=202,V_MIDDLE,V_BACK,V_FORWARD,V_FILES,V_OVER,V_LEAVE,V_TAB,V_CONTEXT,V_WATCH,V_FRAME };
static struct {
    HWND hwnd;
    HICON small_icon,large_icon;
    uint64_t host;
    BOOL ole,registered,dragging,subclassed;
    IContextMenu3 *context;
    IContextMenu2 *context2;
} window;
#include "frame_win.h"
#include "icon_win.h"

static uint64_t send_event(UINT kind,LONG x,LONG y,UINT mods) {
    UINT dpi=window_dpi(window.hwnd);
    return blood_ui_post_event(window.host,kind,mods,window_points(x,dpi),window_points(y,dpi));
}
static BOOL CALLBACK find_window(HWND hwnd,LPARAM ctx) {
    wchar_t name[96];
    if (GetClassNameW(hwnd,name,96) && !wcscmp(name,L"BloodUiWindowClass")) {
        *(HWND*)ctx=hwnd;return FALSE;
    }
    return TRUE;
}
static BOOL path_chord(LPARAM lp) {
    return (lp&(1L<<29)) && !((GetKeyState(VK_CONTROL)|GetKeyState(VK_SHIFT)|
        GetKeyState(VK_LWIN)|GetKeyState(VK_RWIN))&0x8000);
}
static LRESULT CALLBACK handle(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR context) {
    (void)context;
    if (msg==WM_DPICHANGED) refresh_icons(hwnd,LOWORD(wp));
    if (msg==WM_APP+137) { // HAREPATH_DEVICE_READY from the staged D3D12 host.
        blood_ui_post_event(window.host,213,0,0,0);
        return 0;
    }
    if (frame.active) {
        BOOL handled;
        LRESULT result=caption_message(hwnd,msg,wp,lp,&handled);
        if (handled) return result;
    }
    if (window.context && (msg==WM_MENUCHAR || msg==WM_INITMENUPOPUP || msg==WM_DRAWITEM || msg==WM_MEASUREITEM)) {
        LRESULT result=0;
        if (IContextMenu3_HandleMenuMsg2(window.context,msg,wp,lp,&result)==S_OK) return result;
    }
    if (window.context2 && (msg==WM_INITMENUPOPUP || msg==WM_DRAWITEM || msg==WM_MEASUREITEM) &&
        IContextMenu2_HandleMenuMsg(window.context2,msg,wp,lp)==S_OK) return 0;
    switch(msg) {
        case WM_RBUTTONUP:
        case WM_MBUTTONUP:
            send_event(msg==WM_RBUTTONUP?V_RIGHT:V_MIDDLE,GET_X_LPARAM(lp),GET_Y_LPARAM(lp),(wp&MK_SHIFT)!=0);
            return 0;
        case WM_XBUTTONUP:
            send_event(GET_XBUTTON_WPARAM(wp)==XBUTTON1?V_BACK:V_FORWARD,0,0,0);
            return TRUE;
        case WM_CONTEXTMENU:
            if (lp==-1) send_event(V_CONTEXT,0,0,0);
            return 0;
        case WM_KEYUP:
            if (wp==VK_APPS) {send_event(V_CONTEXT,0,0,0);return 0;}
            break;
        case WM_KEYDOWN:
            if (wp==VK_APPS) return 0;
            break;
        case WM_SYSKEYDOWN:
            // Blood forwards named Alt keys but leaves printable menu
            // accelerators to Windows. Keep AltGr / Ctrl+Alt text intact.
            if (wp=='D' && path_chord(lp)) {
                if (!(lp&(1L<<30))) blood_ui_post_event(window.host,V_KEY,V_OPT,'d',0);
                return 0;
            }
            if (wp>='1' && wp<='9' && !(GetKeyState(VK_CONTROL)&0x8000)) {
                if (!(lp&(1L<<30))) blood_ui_post_event(window.host,V_TAB,0,wp-'1',0);
                return 0;
            }
            break;
        case WM_SYSCHAR:
            if ((wp>='1' && wp<='9') || ((wp=='D' || wp=='d') && path_chord(lp))) return 0;
            break;
        case WM_NCDESTROY: RemoveWindowSubclass(hwnd,handle,id);break;
    }
    return DefSubclassProc(hwnd,msg,wp,lp);
}

typedef struct {
    IDropTarget api;
    LONG references;
    BOOL accepts;
    DWORD allowed;
} DropTarget;
static ULONG STDMETHODCALLTYPE retain(IDropTarget *t) {
    return InterlockedIncrement(&((DropTarget*)t)->references);
}
static ULONG STDMETHODCALLTYPE release(IDropTarget *t) {
    return InterlockedDecrement(&((DropTarget*)t)->references);
}
static HRESULT STDMETHODCALLTYPE query(IDropTarget *t,REFIID iid,void **out) {
    if (!out) return E_POINTER;
    *out=NULL;
    if (!IsEqualIID(iid,&IID_IUnknown) && !IsEqualIID(iid,&IID_IDropTarget)) return E_NOINTERFACE;
    retain(t);*out=t;return S_OK;
}
static FORMATETC hdrop={CF_HDROP,NULL,DVASPECT_CONTENT,-1,TYMED_HGLOBAL};
static POINT client(POINTL p) {
    POINT pt={p.x,p.y};
    ScreenToClient(window.hwnd,&pt);
    return pt;
}
static DWORD effect_for(DropTarget *d,DWORD keys) {
    if (!d->accepts || !(d->allowed&DROPEFFECT_COPY)) return DROPEFFECT_NONE;
    return (keys&MK_SHIFT) && (d->allowed&DROPEFFECT_MOVE) ? DROPEFFECT_MOVE : DROPEFFECT_COPY;
}
static HRESULT STDMETHODCALLTYPE over(IDropTarget *t,DWORD keys,POINTL p,DWORD *effect) {
    DropTarget *d=(DropTarget*)t;
    *effect=effect_for(d,keys);
    // SHDoDragDrop runs its own nested loop. The Blood event consumer is
    // suspended during a drag that began here. Keep space for the actual
    // drop, even after thousands of moves across our own window.
    if (*effect && !window.dragging) {
        POINT pt=client(p);
        send_event(V_OVER,pt.x,pt.y,*effect==DROPEFFECT_MOVE);
    }
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE enter(IDropTarget *t,IDataObject *obj,DWORD keys,POINTL p,DWORD *effect) {
    DropTarget *d=(DropTarget*)t;
    d->accepts=IDataObject_QueryGetData(obj,&hdrop)==S_OK;
    d->allowed=*effect;
    return over(t,keys,p,effect);
}
static HRESULT STDMETHODCALLTYPE leave(IDropTarget *t) {
    ((DropTarget*)t)->accepts=FALSE;
    if (!window.dragging) send_event(V_LEAVE,0,0,0);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE drop(IDropTarget *t,IDataObject *obj,DWORD keys,POINTL p,DWORD *effect) {
    DropTarget *d=(DropTarget*)t;
    DWORD desired=effect_for(d,keys);
    *effect=DROPEFFECT_NONE;
    if (desired) {
        STGMEDIUM data={0};
        if (SUCCEEDED(IDataObject_GetData(obj,&hdrop,&data))) {
            if (data.tymed==TYMED_HGLOBAL && accept_drop(data.hGlobal,desired==DROPEFFECT_MOVE)) {
                POINT pt=client(p);
                // Harepath owns asynchronous source removal. Never tell a source
                // to delete its copy before our I/O worker has succeeded.
                if (send_event(V_FILES,pt.x,pt.y,desired==DROPEFFECT_MOVE)) *effect=DROPEFFECT_COPY;
            }
            ReleaseStgMedium(&data);
        }
    }
    return leave(t);
}
static IDropTargetVtbl methods={query,retain,release,enter,over,leave,drop};
static DropTarget target={.api={&methods},.references=1};

uint32_t harepath_attach(uint64_t host) {
    if (!host) return ERROR_INVALID_HANDLE;
    window.host=host;
    EnumThreadWindows(GetCurrentThreadId(),find_window,(LPARAM)&window.hwnd);
    if (!window.hwnd) return ERROR_INVALID_WINDOW_HANDLE;
    if (!SetWindowSubclass(window.hwnd,handle,1,0)) return ERROR_INVALID_FUNCTION;
    window.subclassed=TRUE;
    refresh_icons(window.hwnd,window_dpi(window.hwnd));
    HRESULT hr=OleInitialize(NULL);
    if (FAILED(hr)) return win_hresult(hr);
    window.ole=TRUE;
    hr=RegisterDragDrop(window.hwnd,&target.api);
    window.registered=SUCCEEDED(hr);
    return win_hresult(hr);
}
void harepath_detach(void) {
    drop_icon(window.hwnd,TRUE);
    drop_icon(window.hwnd,FALSE);
    if (window.registered) RevokeDragDrop(window.hwnd);
    if (window.hwnd) RemoveWindowSubclass(window.hwnd,handle,1);
    if (window.ole) OleUninitialize();
    clear_files();
    memset(&frame,0,sizeof(frame));
    memset(&window,0,sizeof(window));
}

// The window owns the notification handles. A thread pool callback posts
// only a hint. The main thread still consumes every change, including when
// checking a cached listing before a queued hint arrives.
typedef struct {
    HANDLE change;
    PTP_WAIT wait;
} DirectoryWatch;

static VOID CALLBACK directory_ready(PTP_CALLBACK_INSTANCE instance, PVOID host,
                                     PTP_WAIT wait, TP_WAIT_RESULT status) {
    (void)instance;
    (void)wait;
    if (status==WAIT_OBJECT_0)
        blood_ui_post_event((uint64_t)(uintptr_t)host,V_WATCH,0,0,0);
}

// Network shares are explicitly refreshed on focus, never watched on the UI thread.
static uint64_t start_watch(const uint8_t *s,size_t n,FileStatus *before) {
    if (n<3 || s[1]!=':') return 0;
    wchar_t root[]={s[0],L':',L'\\',0};
    if (GetDriveTypeW(root)!=DRIVE_FIXED) return 0;
    DWORD flags=FILE_NOTIFY_CHANGE_FILE_NAME|FILE_NOTIFY_CHANGE_DIR_NAME|FILE_NOTIFY_CHANGE_SIZE|
        FILE_NOTIFY_CHANGE_LAST_WRITE|FILE_NOTIFY_CHANGE_ATTRIBUTES;
    if (before) {
        // Record the root on both sides of subscribing. A directory can be
        // replaced by another with the same spelling between the two calls.
        harepath_identify(s,n,before);
        if (before->error || !before->serial || before->flags!=VF_DIR) return 0;
        flags|=FILE_NOTIFY_CHANGE_CREATION|FILE_NOTIFY_CHANGE_SECURITY;
    }
    wchar_t *path=extended(s,n,0);
    if (!path) return 0;
    HANDLE h=FindFirstChangeNotificationW(path,before!=NULL,flags);
    free(path);
    if (h==INVALID_HANDLE_VALUE) return 0;
    DirectoryWatch *w=calloc(1,sizeof(*w));
    if (!w) {FindCloseChangeNotification(h);return 0;}
    w->change=h;
    // Headless callers and a failed wait allocation retain regular polling.
    if (!before && window.host) {
        w->wait=CreateThreadpoolWait(directory_ready,(PVOID)(uintptr_t)window.host,NULL);
        if (w->wait) SetThreadpoolWait(w->wait,h,NULL);
    }
    return (uintptr_t)w;
}
uint64_t harepath_watch(const uint8_t *s,size_t n) {
    return start_watch(s,n,NULL);
}
// Polled only when a subsequent query could reuse a complete listing.
// A single event in any descendant invalidates the whole record.
uint64_t harepath_watch_tree(const uint8_t *s,size_t n,FileStatus *before) {
    return start_watch(s,n,before);
}
int32_t harepath_watch_descriptor(uint64_t ref) { (void)ref;return -1; }
uint32_t harepath_changed(uint64_t ref) {
    DirectoryWatch *w=(DirectoryWatch*)(uintptr_t)ref;
    if (!w) return 2;
    DWORD status=WaitForSingleObject(w->change,0);
    if (status==WAIT_TIMEOUT) return 0;
    if (status!=WAIT_OBJECT_0 || !FindNextChangeNotification(w->change)) return 2;
    if (w->wait) SetThreadpoolWait(w->wait,w->change,NULL);
    return 1;
}
void harepath_unwatch(uint64_t ref) {
    DirectoryWatch *w=(DirectoryWatch*)(uintptr_t)ref;
    if (!w) return;
    if (w->wait) {
        SetThreadpoolWait(w->wait,NULL,NULL);
        WaitForThreadpoolWaitCallbacks(w->wait,TRUE);
        CloseThreadpoolWait(w->wait);
    }
    FindCloseChangeNotification(w->change);
    free(w);
}

static HRESULT shell_items(const uint8_t *s,size_t n,IShellItemArray **out) {
    *out=NULL;
    if (!n || n>(64u<<20)) return E_INVALIDARG;
    UINT count=1;
    for (size_t i=0;i<n;++i) if (!s[i]) count++;
    if (count>100000) return E_INVALIDARG;
    PIDLIST_ABSOLUTE *ids=calloc(count,sizeof(*ids));
    if (!ids) return E_OUTOFMEMORY;
    HRESULT hr=S_OK;
    size_t start=0;
    for (UINT i=0;i<count && SUCCEEDED(hr);++i) {
        const uint8_t *sep=memchr(s+start,0,n-start);
        size_t end=sep?(size_t)(sep-s):n;
        wchar_t *path=absolute_path(s+start,end-start);
        hr=path?SHParseDisplayName(path,NULL,&ids[i],0,NULL):E_INVALIDARG;
        free(path);start=end+1;
    }
    if (SUCCEEDED(hr)) hr=SHCreateShellItemArrayFromIDLists(count,(PCIDLIST_ABSOLUTE*)ids,out);
    for (UINT i=0;i<count;++i) CoTaskMemFree((void*)ids[i]);
    free(ids);
    return hr;
}
uint32_t harepath_drag(const uint8_t *s,size_t n) {
    if (!window.ole || !(GetKeyState(VK_LBUTTON)&0x8000)) return ERROR_CANCELLED;
    IShellItemArray *items=NULL;
    IDataObject *data=NULL;
    HRESULT hr=shell_items(s,n,&items);
    if (SUCCEEDED(hr)) hr=IShellItemArray_BindToHandler(items,NULL,&BHID_DataObject,&IID_IDataObject,(void**)&data);
    if (SUCCEEDED(hr)) {
        DWORD effect=0;
        ReleaseCapture();
        window.dragging=TRUE;
        hr=SHDoDragDrop(window.hwnd,data,NULL,DROPEFFECT_COPY|DROPEFFECT_MOVE|DROPEFFECT_LINK,&effect);
        window.dragging=FALSE;
    }
    if (data) IDataObject_Release(data);
    if (items) IShellItemArray_Release(items);
    return win_hresult(hr);
}
// Query the folder itself for a background menu. Binding a selection array
// instead gives the menu for the folder *as an item in its parent*.
enum {
    CON_BACKGROUND=1, CON_DIRECTORY=2, CON_RENAME=4, CON_EXTENDED=8,
    APP_FIRST=0x8000, APP_OPEN=0x9000, APP_RENAME, APP_REFRESH, APP_PASTE
};
static HRESULT context_for(IShellItemArray *items,UINT flags,IContextMenu **menu) {
    *menu=NULL;
    if (!(flags&CON_BACKGROUND))
        return IShellItemArray_BindToHandler(items,NULL,&BHID_SFUIObject,&IID_IContextMenu,(void**)menu);
    IShellItem *item=NULL;
    IShellFolder *folder=NULL;
    HRESULT hr=IShellItemArray_GetItemAt(items,0,&item);
    if (SUCCEEDED(hr)) hr=IShellItem_BindToHandler(item,NULL,&BHID_SFObject,&IID_IShellFolder,(void**)&folder);
    if (SUCCEEDED(hr)) {
        hr=IShellFolder_CreateViewObject(folder,window.hwnd,&IID_IContextMenu,(void**)menu);
        if (FAILED(hr)) {
            IShellView *view=NULL;
            hr=IShellFolder_CreateViewObject(folder,window.hwnd,&IID_IShellView,(void**)&view);
            if (SUCCEEDED(hr)) {
                hr=IShellView_GetItemObject(view,SVGIO_BACKGROUND,&IID_IContextMenu,(void**)menu);
                IShellView_Release(view);
            }
        }
        IShellFolder_Release(folder);
    }
    if (item) IShellItem_Release(item);
    return hr;
}

// The app owns the labels and dispatches the selected action in Blood.
// Extension verbs stay in their original order and ID range.
static BOOL add_harepath_menu(HMENU popup,const uint8_t *labels,size_t length) {
    if (!length) return TRUE;
    if (length>65536) return FALSE;
    HMENU extra=CreatePopupMenu();
    if (!extra) return FALSE;
    UINT id=APP_FIRST;
    for (size_t offset=0;offset<length;) {
        const uint8_t *end=memchr(labels+offset,0,length-offset);
        size_t next=end?(size_t)(end-labels):length;
        wchar_t *label=wide(labels+offset,next-offset);
        BOOL ok=label && *label && id<APP_OPEN && AppendMenuW(extra,MF_STRING,id++,label);
        free(label);
        if (!ok) {DestroyMenu(extra);return FALSE;}
        offset=next+1;
    }
    if (GetMenuItemCount(popup)>0) AppendMenuW(popup,MF_SEPARATOR,0,NULL);
    if (!AppendMenuW(popup,MF_POPUP,(UINT_PTR)extra,L"&Harepath")) {
        DestroyMenu(extra);
        return FALSE;
    }
    return TRUE; // popup now owns extra
}
static HRESULT populate_menu(IContextMenu *menu,HMENU popup,UINT flags,const uint8_t *labels,size_t length) {
    UINT request=CMF_NORMAL|CMF_EXPLORE;
    if (flags&CON_RENAME) request|=CMF_CANRENAME;
    if (flags&CON_EXTENDED) request|=CMF_EXTENDEDVERBS;
    HRESULT hr=IContextMenu_QueryContextMenu(menu,popup,0,1,APP_FIRST-1,request);
    if (FAILED(hr)) return hr;
    if (GetMenuItemCount(popup)<=0) return E_NOINTERFACE;
    if (!add_harepath_menu(popup,labels,length)) return E_OUTOFMEMORY;
    return S_OK;
}
static UINT app_verb(IContextMenu *menu,UINT id,UINT flags) {
    if (!id || id>=APP_FIRST) return id;
    wchar_t verb[128]={0};
    if (FAILED(IContextMenu_GetCommandString(menu,id-1,GCS_VERBW,NULL,(LPSTR)verb,127))) return 0;
    verb[127]=0;
    if ((flags&CON_RENAME) && !_wcsicmp(verb,L"rename")) return APP_RENAME;
    if ((flags&CON_DIRECTORY) && !_wcsicmp(verb,L"open")) return APP_OPEN;
    if (flags&CON_BACKGROUND) {
        if (!_wcsicmp(verb,L"refresh")) return APP_REFRESH;
        if (!_wcsicmp(verb,L"paste")) return APP_PASTE;
    }
    return 0;
}
static HRESULT invoke_shell(IContextMenu *menu,UINT verb,POINT pos,UINT flags) {
    CMINVOKECOMMANDINFOEX info={0};
    info.cbSize=sizeof(info);
    info.hwnd=window.hwnd;
    info.fMask=CMIC_MASK_UNICODE|CMIC_MASK_PTINVOKE;
    if (flags&CON_EXTENDED) info.fMask|=CMIC_MASK_SHIFT_DOWN;
    if (GetKeyState(VK_CONTROL)&0x8000) info.fMask|=CMIC_MASK_CONTROL_DOWN;
    info.lpVerb=MAKEINTRESOURCEA(verb-1);
    info.lpVerbW=MAKEINTRESOURCEW(verb-1);
    info.nShow=SW_SHOWNORMAL;
    info.ptInvoke=pos;
    return IContextMenu_InvokeCommand(menu,(CMINVOKECOMMANDINFO*)&info);
}

// Return zero for cancel/success, a menu id for an application command,
// or a Win32 error in the high word. A displayed menu must never be retried.
uint64_t harepath_context(const uint8_t *s,size_t n,const uint8_t *labels,size_t length,
                      uint32_t flags,int32_t x,int32_t y) {
    IShellItemArray *items=NULL;
    IContextMenu *menu=NULL;
    HMENU popup=NULL;
    uint64_t result=0;
    BOOL shown=FALSE;
    HRESULT hr=window.hwnd && window.ole?shell_items(s,n,&items):E_UNEXPECTED;
    if (SUCCEEDED(hr)) hr=context_for(items,flags,&menu);
    if (SUCCEEDED(hr)) {
        popup=CreatePopupMenu();
        if (!popup) hr=E_OUTOFMEMORY;
    }
    if (SUCCEEDED(hr)) {
        if (FAILED(IContextMenu_QueryInterface(menu,&IID_IContextMenu3,(void**)&window.context)))
            IContextMenu_QueryInterface(menu,&IID_IContextMenu2,(void**)&window.context2);
        hr=populate_menu(menu,popup,flags,labels,length);
    }
    if (SUCCEEDED(hr)) {
        UINT dpi=window_dpi(window.hwnd);
        POINT pt={screen_pixels(x,dpi),screen_pixels(y,dpi)};
        if (x<0 || y<0) GetCursorPos(&pt);
        else ClientToScreen(window.hwnd,&pt);
        ReleaseCapture();
        shown=TRUE;
        UINT verb=TrackPopupMenuEx(popup,TPM_RETURNCMD|TPM_RIGHTBUTTON,pt.x,pt.y,window.hwnd,NULL);
        if (verb) {
            result=app_verb(menu,verb,flags);
            if (!result) hr=invoke_shell(menu,verb,pt,flags);
        }
    }
    if (popup) DestroyMenu(popup);
    if (window.context) {IContextMenu3_Release(window.context);window.context=NULL;}
    if (window.context2) {IContextMenu2_Release(window.context2);window.context2=NULL;}
    if (menu) IContextMenu_Release(menu);
    if (items) IShellItemArray_Release(items);
    if (FAILED(hr) && hr!=HRESULT_FROM_WIN32(ERROR_CANCELLED))
        return ((uint64_t)win_hresult(hr)<<32)|(shown?1u:0u);
    return result;
}
uint32_t harepath_menu(const uint8_t *s,size_t n) {
    return (uint32_t)(harepath_context(s,n,NULL,0,0,-1,-1)>>32);
}
