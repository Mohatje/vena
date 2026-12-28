#pragma once

// Keep the overlapped window, its system menu, border, accessibility provider
// and placement. Blood draws the caption inside the same row as the tabs.
typedef struct {
    BOOL active, maximized, hold_size, nonclient;
    unsigned hot, pressed;
    int left, right, logo, height, button;
    UINT zoom;
} HarepathCaption;
static HarepathCaption frame;

static UINT window_dpi(HWND hwnd) {
    UINT dpi=GetDpiForWindow(hwnd);
    return dpi>=48?dpi:96;
}
static int window_points(int px,UINT dpi) {
    return MulDiv(px,96*1600,dpi*(frame.zoom?frame.zoom:100));
}
static int screen_pixels(int pts,UINT dpi) {
    return MulDiv(pts,dpi*(frame.zoom?frame.zoom:100),96*1600);
}
// All three caption buttons have ONE owner for hover. Windows sends
// non-client messages over maximize (Snap) and client messages over its
// neighbors. Either stream's delayed leave must not cancel the other.
static void caption_state(HWND hwnd,unsigned hot,unsigned pressed) {
    BOOL maximized=IsZoomed(hwnd);
    if (pressed && pressed!=hot) hot=0;
    if (frame.hot==hot && frame.pressed==pressed && frame.maximized==maximized) return;
    frame.hot=hot;
    frame.pressed=pressed;
    frame.maximized=maximized;
    blood_ui_post_event(window.host,V_FRAME,0,(maximized?1:0)|(pressed?2:0),hot);
}
static void toggle_max(HWND hwnd) {
    PostMessageW(hwnd,WM_SYSCOMMAND,IsZoomed(hwnd)?SC_RESTORE:SC_MAXIMIZE,0);
}
static unsigned caption_button_at(HWND hwnd,POINT pt) {
    RECT rc;
    if (!GetClientRect(hwnd,&rc) || !PtInRect(&rc,pt)) return 0;
    UINT dpi=window_dpi(hwnd);
    if (pt.y>=screen_pixels(frame.height,dpi)) return 0;
    int x=rc.right-pt.x;
    if (x<=screen_pixels(16+frame.button,dpi)) return 3;
    if (x<=screen_pixels(16+frame.button*2,dpi)) return 2;
    if (x<=screen_pixels(16+frame.button*3,dpi)) return 1;
    return 0;
}
static LRESULT caption_hit(HWND hwnd,POINT pt) {
    RECT rc;
    if (!GetClientRect(hwnd,&rc) || !PtInRect(&rc,pt)) return HTNOWHERE;
    UINT dpi=window_dpi(hwnd);
    if (!(GetWindowLongPtrW(hwnd,GWL_STYLE)&WS_CAPTION)) return HTCLIENT;
    if (!IsZoomed(hwnd) && pt.y<MulDiv(4,dpi,96)) {
        int corner=MulDiv(10,dpi,96);
        return pt.x<corner?HTTOPLEFT:pt.x>=rc.right-corner?HTTOPRIGHT:HTTOP;
    }
    if (pt.y>=screen_pixels(frame.height,dpi)) return HTCLIENT;
    // HTMAXBUTTON enables the Windows 11 Snap Layouts flyout.
    if (caption_button_at(hwnd,pt)==2) return HTMAXBUTTON;
    if (pt.x<screen_pixels(frame.logo,dpi) ||
        (pt.x>=screen_pixels(frame.left,dpi) && pt.x<rc.right-screen_pixels(frame.right,dpi)))
        return HTCAPTION;
    return HTCLIENT;
}
static LRESULT caption_message(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp,BOOL *handled) {
    *handled=TRUE;
    switch (msg) {
        case WM_NCCALCSIZE: {
            if (!(GetWindowLongPtrW(hwnd,GWL_STYLE)&WS_CAPTION)) break;
            RECT *rc=(RECT*)lp; // Also the first member of NCCALCSIZE_PARAMS.
            LONG top=rc->top;
            DefSubclassProc(hwnd,msg,wp,lp);
            if (IsZoomed(hwnd)) {
                UINT dpi=window_dpi(hwnd);
                top+=GetSystemMetricsForDpi(SM_CYSIZEFRAME,dpi)+GetSystemMetricsForDpi(SM_CXPADDEDBORDER,dpi);
                MONITORINFO mi={.cbSize=sizeof(mi)};
                if (GetMonitorInfoW(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST),&mi) && top<mi.rcWork.top)
                    top=mi.rcWork.top;
            }
            rc->top=top;
            return 0;
        }
        case WM_WINDOWPOSCHANGING:
            // A zoom changes the logical size and scaling together. Keep the
            // outer frame still, including when snapped or maximized.
            if (frame.hold_size) {
                ((WINDOWPOS*)lp)->flags|=SWP_NOMOVE|SWP_NOSIZE;
                return 0;
            }
            break;
        case WM_NCHITTEST: {
            POINT pt={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
            ScreenToClient(hwnd,&pt);
            LRESULT hit=caption_hit(hwnd,pt);
            if (hit!=HTNOWHERE) return hit;
            break;
        }
        case WM_SIZE:
        case WM_KILLFOCUS:
        case WM_CANCELMODE:
            caption_state(hwnd,0,0);
            break;
        case WM_NCMOUSEMOVE:
            if (wp==HTMAXBUTTON && (!frame.nonclient || frame.hot!=2)) {
                TRACKMOUSEEVENT track={sizeof(track),TME_NONCLIENT|TME_LEAVE,hwnd,0};
                TrackMouseEvent(&track);
            }
            frame.nonclient=TRUE;
            caption_state(hwnd,wp==HTMAXBUTTON?2:0,frame.pressed);
            break;
        case WM_NCMOUSELEAVE:
            if (frame.nonclient) caption_state(hwnd,0,frame.pressed);
            break;
        case WM_MOUSELEAVE:
            if (!frame.nonclient) caption_state(hwnd,0,frame.pressed);
            // Blood resets its tracking flag but sends no leave to the view.
            if (GetCapture()!=hwnd) blood_ui_post_event(window.host,V_POINTER_MOVE,0,-16,-16);
            break;
        case WM_NCLBUTTONDOWN:
        case WM_NCLBUTTONDBLCLK:
            if (wp==HTMAXBUTTON) {
                SetCapture(hwnd);
                frame.nonclient=TRUE;
                caption_state(hwnd,2,GetCapture()==hwnd?2:0);
                return 0;
            }
            break;
        case WM_CAPTURECHANGED:
            if (frame.pressed) caption_state(hwnd,0,0);
            break;
        case WM_LBUTTONDOWN:
        case WM_MOUSEMOVE:
        case WM_LBUTTONUP: {
            POINT pt={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
            unsigned hot=pt.y>=0 && pt.y<screen_pixels(frame.height,window_dpi(hwnd))?
                caption_button_at(hwnd,pt):0;
            frame.nonclient=FALSE;
            if (frame.pressed==2) {
                if (msg==WM_LBUTTONUP) {
                    caption_state(hwnd,0,0);
                    if (GetCapture()==hwnd) ReleaseCapture();
                    if (hot==2) toggle_max(hwnd);
                } else caption_state(hwnd,hot,2);
                return 0;
            }
            // Let Blood route normal clicks. Entering the maximize hit box
            // under capture cannot start another press.
            unsigned down=msg==WM_LBUTTONDOWN && hot!=2?hot:msg==WM_LBUTTONUP?0:frame.pressed;
            if (hot || frame.hot || down || frame.pressed) caption_state(hwnd,hot,down);
            break;
        }
        case WM_NCRBUTTONUP:
            if (wp==HTCAPTION) {
                HMENU menu=GetSystemMenu(hwnd,FALSE);
                UINT verb=TrackPopupMenuEx(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,
                    GET_X_LPARAM(lp),GET_Y_LPARAM(lp),hwnd,NULL);
                if (verb) PostMessageW(hwnd,WM_SYSCOMMAND,verb,lp);
                return 0;
            }
            break;
    }
    *handled=FALSE;
    return 0;
}

uint32_t harepath_caption(int32_t left,int32_t right,int32_t logo,int32_t height,int32_t button,uint32_t zoom) {
    HWND hwnd=window.hwnd;
    if (!hwnd || !window.subclassed || zoom<75 || zoom>160) return 0;
    frame.left=left;
    frame.right=right;
    frame.logo=logo;
    frame.height=height;
    frame.button=button;
    frame.zoom=zoom;
    if (!frame.active) {
        RECT full,client;
        if (!GetWindowRect(hwnd,&full) || !GetClientRect(hwnd,&client)) return 0;
        frame.active=TRUE;
        frame.maximized=IsZoomed(hwnd);
        // Keep the requested content dimensions exactly. Non-client borders
        // remain managed by Windows on the left, right and bottom.
        POINT corner={0,client.bottom};
        ClientToScreen(hwnd,&corner);
        int height_px=client.bottom+(full.bottom-corner.y);
        UINT flags=SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOMOVE|SWP_FRAMECHANGED;
        if (frame.maximized) flags|=SWP_NOSIZE;
        if (!SetWindowPos(hwnd,NULL,0,0,full.right-full.left,height_px,flags)) {
            frame.active=FALSE;
            return 0;
        }
    }
    return IsZoomed(hwnd)?3:1;
}

// Measure the real content area. A monitor can clamp the initial request,
// and repeated fractional zoom steps must not accumulate rounding errors.
uint64_t harepath_client_span(uint32_t zoom) {
    HWND hwnd=window.hwnd;
    RECT rc;
    if (!hwnd || zoom<75 || zoom>160 || !GetClientRect(hwnd,&rc) ||
        rc.right<=0 || rc.bottom<=0 || IsIconic(hwnd)) return 0;
    int factor=(int)(window_dpi(hwnd)*zoom);
    int w=MulDiv(rc.right,9600,factor),h=MulDiv(rc.bottom,9600,factor);
    if (w<=0 || h<=0) return 0;
    return ((uint64_t)(uint32_t)w<<32)|(uint32_t)h;
}

void harepath_window_action(uint32_t action) {
    HWND hwnd=window.hwnd;
    if (!hwnd) return;
    if (action==1) PostMessageW(hwnd,WM_SYSCOMMAND,SC_MINIMIZE,0);
    if (action==2) toggle_max(hwnd);
    if (action==3) PostMessageW(hwnd,WM_CLOSE,0,0);
    if (action==4) frame.hold_size=TRUE;
    if (action==5) frame.hold_size=FALSE;
}
