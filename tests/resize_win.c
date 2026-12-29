// Appended only to the diagnostic build of desktop_win.c. Never touches
// another process or the system pointer. Use the actual subclass and pump.
enum { TRIAL_MESSAGE=WM_APP+791 };
static unsigned trial_done;
static LRESULT CALLBACK trial_proc(HWND h,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR ctx) {
    (void)ctx;
    (void)id;
    // The real pointer never enters this hidden window. TrackMouseEvent
    // posts an immediate leave in that case. Discard its asynchronous
    // response and feed the intended crossings synchronously below.
    if ((msg==WM_MOUSELEAVE || msg==WM_NCMOUSELEAVE) && trial_done==1) return 0;
    if (msg==WM_GETMINMAXINFO) {
        // Headless CI desktops can be only 1024x768. Let this hidden
        // window exercise the same range of sizes as a larger monitor.
        LRESULT result=DefSubclassProc(h,msg,wp,lp);
        MINMAXINFO *size=(MINMAXINFO *)lp;
        size->ptMaxTrackSize.x=8192;
        size->ptMaxTrackSize.y=8192;
        return result;
    }
    if (msg!=TRIAL_MESSAGE) return DefSubclassProc(h,msg,wp,lp);
    RECT client,full;
    trial_done=2;
    if (h!=window.hwnd || IsWindowVisible(h) || !GetClientRect(h,&client) || !GetWindowRect(h,&full)) return 0;
    UINT dpi=window_dpi(h);
    if (!wp && lp>=4) {
        // Use the keyboard state of this test thread only. No system
        // input is sent and the hidden HWND never takes focus.
        static const UINT keys[]={'D',VK_ESCAPE,'E','I','S','I','S',VK_RETURN,'L'};
        if (lp-4>=(LPARAM)(sizeof(keys)/sizeof(*keys))) return 0;
        BYTE saved[256],local[256]={0};
        if (!GetKeyboardState(saved)) return 0;
        const BOOL alt=lp==4;
        if (alt) local[VK_MENU]=local[VK_LMENU]=0x80;
        else if (lp!=5) local[VK_CONTROL]=local[VK_LCONTROL]=0x80;
        if (lp==7 || lp==10) local[VK_SHIFT]=local[VK_LSHIFT]=0x80;
        if (!SetKeyboardState(local)) return 0;
        UINT vk=keys[lp-4];
        LPARAM code=1|(MapVirtualKeyW(vk,MAPVK_VK_TO_VSC)<<16)|(alt?(1L<<29):0);
        SendMessageW(h,alt?WM_SYSKEYDOWN:WM_KEYDOWN,vk,code);
        SendMessageW(h,alt?WM_SYSKEYUP:WM_KEYUP,vk,code|0xc0000000U);
        if (!SetKeyboardState(saved)) return 0;
    } else if (wp!=0) {
        int w=screen_pixels(16*LOWORD(wp),dpi)+full.right-full.left-client.right;
        int height=screen_pixels(16*HIWORD(wp),dpi)+full.bottom-full.top-client.bottom;
        if (!SetWindowPos(h,NULL,0,0,w,height,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE)) return 0;
    } else {
        int y=screen_pixels(15*16,dpi);
        int x=client.right-screen_pixels(((3-(int)lp)*43+22)*16,dpi);
        if (lp==2) {
            POINT pt={x,y};
            if (!ClientToScreen(h,&pt)) return 0;
            LRESULT ht=SendMessageW(h,WM_NCHITTEST,0,MAKELPARAM(pt.x,pt.y));
            if (ht!=HTMAXBUTTON) return 0;
            SendMessageW(h,WM_NCMOUSEMOVE,ht,MAKELPARAM(pt.x,pt.y));
            SendMessageW(h,WM_MOUSELEAVE,0,0);
        } else if (lp) {
            SendMessageW(h,WM_MOUSEMOVE,0,MAKELPARAM(x,y));
            SendMessageW(h,WM_NCMOUSELEAVE,0,0);
        } else {
            SendMessageW(h,WM_MOUSELEAVE,0,0);
            SendMessageW(h,WM_NCMOUSELEAVE,0,0);
        }
    }
    trial_done=1;
    return 0;
}
uint32_t harepath_test_queue(uint32_t w,uint32_t h,uint32_t button) {
    trial_done=0;
    if (!window.hwnd || !window.subclassed || !frame.active) return 0;
    if (!SetWindowSubclass(window.hwnd,trial_proc,42,0)) return 0;
    return PostMessageW(window.hwnd,TRIAL_MESSAGE,MAKELONG(w,h),button)!=0;
}
uint32_t harepath_test_done(void) {return trial_done;}
