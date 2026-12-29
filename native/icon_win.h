#pragma once

// Request both optical sizes explicitly rather than scaling a shared 32px
// icon down to the caption size. Only release the handles we created.
static void refresh_icon(HWND hwnd,UINT dpi,BOOL isSmall) {
    const int w=GetSystemMetricsForDpi(isSmall?SM_CXSMICON:SM_CXICON,dpi);
    const int h=GetSystemMetricsForDpi(isSmall?SM_CYSMICON:SM_CYICON,dpi);
    if(w<1 || h<1) return;
    HICON icon=(HICON)LoadImageW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(101),
                               IMAGE_ICON,w,h,LR_DEFAULTCOLOR);
    if(!icon) return;
    HICON *slot=isSmall?&window.small_icon:&window.large_icon;
    HICON prev=*slot;
    *slot=icon;
    SendMessageW(hwnd,WM_SETICON,isSmall?ICON_SMALL:ICON_BIG,(LPARAM)icon);
    if(prev) DestroyIcon(prev);
}
static void refresh_icons(HWND hwnd,UINT dpi) {
    refresh_icon(hwnd,dpi,TRUE);
    refresh_icon(hwnd,dpi,FALSE);
}
static void drop_icon(HWND hwnd,BOOL isSmall) {
    HICON *slot=isSmall?&window.small_icon:&window.large_icon;
    const WPARAM which=isSmall?ICON_SMALL:ICON_BIG;
    if(!*slot) return;
    if(IsWindow(hwnd) && (HICON)SendMessageW(hwnd,WM_GETICON,which,0)==*slot)
        SendMessageW(hwnd,WM_SETICON,which,0);
    DestroyIcon(*slot);
    *slot=NULL;
}
