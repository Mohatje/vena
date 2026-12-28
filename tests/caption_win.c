// Check the Win32 contract without showing a window or moving the real pointer.
#include "../native/clipboard_win.c"
#include "../native/desktop_win.c"
#include <assert.h>

static unsigned event_kind;
static int64_t event_x,event_y;
uint64_t blood_ui_post_event(uint64_t host,uint64_t kind,uint64_t mods,int64_t x,int64_t y) {
    (void)mods;
    assert(host==123);
    event_kind=(unsigned)kind;event_x=x;event_y=y;
    if (kind==V_FRAME) assert(y>=0 && y<=3);
    return 1;
}

static LRESULT hit(HWND h,int x,int y) {
    POINT pt={x,y};
    assert(ClientToScreen(h,&pt));
    return SendMessageW(h,WM_NCHITTEST,0,MAKELPARAM(pt.x,pt.y));
}

int main(void) {
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    WNDCLASSW cls={.lpfnWndProc=DefWindowProcW,.hInstance=GetModuleHandleW(NULL),.lpszClassName=L"BloodUiWindowClass"};
    assert(RegisterClassW(&cls));
    HWND h=CreateWindowExW(0,cls.lpszClassName,L"Harepath caption test",WS_OVERLAPPEDWINDOW,40,40,1200,750,NULL,NULL,cls.hInstance,NULL);
    assert(h && !IsWindowVisible(h));
    RECT before,after,full,stable;
    assert(GetClientRect(h,&before));
    assert(!harepath_attach(123));
    assert(harepath_caption(340*16,310*16,110*16,30*16,43*16,100)==1);
    assert(GetClientRect(h,&after) && EqualRect(&before,&after));
    assert(GetWindowRect(h,&full));
    POINT origin={0,0};
    assert(ClientToScreen(h,&origin) && origin.y==full.top);
    UINT dpi=window_dpi(h);
    for (unsigned zoom=75;zoom<=160;zoom+=5) {
        UINT flags=harepath_caption(300*16,220*16,110*16,30*16,43*16,zoom);
        assert(flags==1);
        int y=screen_pixels(15*16,dpi);
        assert(hit(h,screen_pixels(54*16,dpi),y)==HTCAPTION);
        assert(hit(h,screen_pixels(175*16,dpi),y)==HTCLIENT);
        if (screen_pixels(545*16,dpi)<before.right)
            assert(hit(h,screen_pixels(317*16,dpi),y)==HTCAPTION);
        assert(hit(h,before.right-screen_pixels(65*16,dpi),y)==HTMAXBUTTON);
        assert(hit(h,before.right-screen_pixels(20*16,dpi),y)==HTCLIENT);
        // The middle control is non-client (Snap). A late leave from
        // either side must not wipe out the adjacent button's new hover.
        int minimize=before.right-screen_pixels(110*16,dpi);
        int maximize=before.right-screen_pixels(66*16,dpi);
        int close=before.right-screen_pixels(22*16,dpi);
        for (int repeat=0;repeat<6;++repeat) {
            SendMessageW(h,WM_MOUSEMOVE,0,MAKELPARAM(minimize,y));
            assert(frame.hot==1 && event_kind==V_FRAME && event_y==1);
            POINT pt={maximize,y};
            assert(ClientToScreen(h,&pt));
            SendMessageW(h,WM_NCMOUSEMOVE,HTMAXBUTTON,MAKELPARAM(pt.x,pt.y));
            assert(frame.hot==2 && event_kind==V_FRAME && event_y==2);
            SendMessageW(h,WM_MOUSELEAVE,0,0);
            assert(frame.hot==2 && !frame.pressed);
            SendMessageW(h,WM_MOUSEMOVE,0,MAKELPARAM(close,y));
            assert(frame.hot==3 && event_kind==V_FRAME && event_y==3);
            SendMessageW(h,WM_NCMOUSELEAVE,0,0);
            assert(frame.hot==3 && !frame.pressed);
            SendMessageW(h,WM_MOUSELEAVE,0,0);
            assert(!frame.hot && !frame.pressed);
            SendMessageW(h,WM_NCMOUSEMOVE,HTMAXBUTTON,MAKELPARAM(pt.x,pt.y));
            SendMessageW(h,WM_NCMOUSELEAVE,0,0);
            assert(!frame.hot && !frame.pressed);
            SendMessageW(h,WM_MOUSEMOVE,0,MAKELPARAM(close,y));
            SendMessageW(h,WM_KILLFOCUS,0,0);
            assert(!frame.hot && !frame.pressed);
        }
        assert(hit(h,before.right/2,1)==HTTOP);
        assert(hit(h,1,1)==HTTOPLEFT);
        assert(hit(h,before.right-1,1)==HTTOPRIGHT);
        assert(hit(h,25,screen_pixels(100*16,dpi))==HTCLIENT);
        SendMessageW(h,WM_RBUTTONUP,0,MAKELPARAM(screen_pixels(50*16,dpi),y));
        assert(event_kind==V_RIGHT && abs((int)event_x-800)<=12 && abs((int)event_y-240)<=12);
    }
    harepath_window_action(4);
    assert(SetWindowPos(h,NULL,0,0,1536,962,SWP_NOZORDER|SWP_NOACTIVATE));
    harepath_window_action(5);
    assert(GetWindowRect(h,&stable) && EqualRect(&stable,&full));
    assert(!IsWindowVisible(h));
    harepath_detach();
    assert(DestroyWindow(h));
    assert(UnregisterClassW(cls.lpszClassName,cls.hInstance));
    printf("Single Windows caption, header hit tests, zoom and client dimensions verified\n");
}
