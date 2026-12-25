#pragma once

// Keep the overlapped window, its system menu, border, accessibility provider
// and placement. Blood draws the caption inside the same row as the tabs.
typedef struct {
    BOOL active, maximized, hot, pressed, hold_size;
    int left, right, logo, height, button;
    UINT zoom;
} VenaCaption;
static VenaCaption frame;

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
static void caption_state(HWND hwnd,BOOL hot,BOOL pressed) {
    BOOL maximized=IsZoomed(hwnd);
    if (frame.hot==hot && frame.pressed==pressed && frame.maximized==maximized) return;
    frame.hot=hot;
    frame.pressed=pressed;
    frame.maximized=maximized;
    blood_ui_post_event(window.host,V_FRAME,0,(maximized?1:0)|(hot?2:0)|(pressed?4:0),0);
}
static void toggle_max(HWND hwnd) {
    PostMessageW(hwnd,WM_SYSCOMMAND,IsZoomed(hwnd)?SC_RESTORE:SC_MAXIMIZE,0);
}
static BOOL over_max(HWND hwnd,POINT pt) {
    RECT rc;
    if (!GetClientRect(hwnd,&rc) || !PtInRect(&rc,pt)) return FALSE;
    UINT dpi=window_dpi(hwnd);
    int end=rc.right-screen_pixels(16+frame.button,dpi);
    return pt.y<screen_pixels(frame.height,dpi) && pt.x<end &&
        pt.x>=rc.right-screen_pixels(16+frame.button*2,dpi);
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
    if (over_max(hwnd,pt)) return HTMAXBUTTON;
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
            if (wp!=SIZE_MINIMIZED) caption_state(hwnd,FALSE,FALSE);
            break;
        case WM_NCMOUSEMOVE:
            if (wp==HTMAXBUTTON && !frame.hot) {
                TRACKMOUSEEVENT track={sizeof(track),TME_NONCLIENT|TME_LEAVE,hwnd,0};
                TrackMouseEvent(&track);
            }
            caption_state(hwnd,wp==HTMAXBUTTON,frame.pressed);
            break;
        case WM_NCMOUSELEAVE:
            caption_state(hwnd,FALSE,frame.pressed);
            break;
        case WM_NCLBUTTONDOWN:
        case WM_NCLBUTTONDBLCLK:
            if (wp==HTMAXBUTTON) {
                SetCapture(hwnd);
                caption_state(hwnd,TRUE,GetCapture()==hwnd);
                return 0;
            }
            break;
        case WM_CAPTURECHANGED:
        case WM_CANCELMODE:
            if (frame.pressed) caption_state(hwnd,FALSE,FALSE);
            break;
        case WM_MOUSEMOVE:
        case WM_LBUTTONUP:
            if (frame.pressed) {
                POINT pt={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
                BOOL hot=over_max(hwnd,pt);
                if (msg==WM_LBUTTONUP) {
                    caption_state(hwnd,FALSE,FALSE);
                    if (GetCapture()==hwnd) ReleaseCapture();
                    if (hot) toggle_max(hwnd);
                } else caption_state(hwnd,hot,TRUE);
                return 0;
            }
            if (frame.hot) caption_state(hwnd,FALSE,FALSE);
            break;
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

uint32_t vena_caption(int32_t left,int32_t right,int32_t logo,int32_t height,int32_t button,uint32_t zoom) {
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
uint64_t vena_client_span(uint32_t zoom) {
    HWND hwnd=window.hwnd;
    RECT rc;
    if (!hwnd || zoom<75 || zoom>160 || !GetClientRect(hwnd,&rc) ||
        rc.right<=0 || rc.bottom<=0 || IsIconic(hwnd)) return 0;
    int factor=(int)(window_dpi(hwnd)*zoom);
    int w=MulDiv(rc.right,9600,factor),h=MulDiv(rc.bottom,9600,factor);
    if (w<=0 || h<=0) return 0;
    return ((uint64_t)(uint32_t)w<<32)|(uint32_t)h;
}

void vena_window_action(uint32_t action) {
    HWND hwnd=window.hwnd;
    if (!hwnd) return;
    if (action==1) PostMessageW(hwnd,WM_SYSCOMMAND,SC_MINIMIZE,0);
    if (action==2) toggle_max(hwnd);
    if (action==3) PostMessageW(hwnd,WM_CLOSE,0,0);
    if (action==4) frame.hold_size=TRUE;
    if (action==5) frame.hold_size=FALSE;
}
