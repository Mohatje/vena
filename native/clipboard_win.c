#include "win.h"
#include <shlobj_core.h>

#define MAX_PAYLOAD (64u<<20)
typedef struct { uint8_t *paths; size_t len; uint32_t move; uint64_t stamp; } Payload;
static Payload waiting[2];

static void clear(Payload *data) { free(data->paths); *data=(Payload){0}; }
void clear_files(void) {clear(&waiting[0]);clear(&waiting[1]);}

static HGLOBAL build_drop(const uint8_t *s,size_t n) {
    if (!n || n>MAX_PAYLOAD || !s[n-1]) return NULL;
    int nchars=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(LPCCH)s,(int)n,NULL,0);
    if (!nchars) return NULL;
    HGLOBAL mem=GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,sizeof(DROPFILES)+(nchars+2)*sizeof(wchar_t));
    if (!mem) return NULL;
    DROPFILES *drop=GlobalLock(mem);
    if (!drop) {GlobalFree(mem);return NULL;}
    drop->pFiles=sizeof(*drop);
    drop->fWide=TRUE;
    int converted=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(LPCCH)s,(int)n,(wchar_t*)(drop+1),nchars);
    GlobalUnlock(mem);
    if (converted!=nchars) {GlobalFree(mem);return NULL;}
    return mem;
}
static int unpack(Payload *data,HGLOBAL mem) {
    clear(data);
    if (!mem) return 0;
    SIZE_T size=GlobalSize(mem);
    if (size<sizeof(DROPFILES)+2 || size>MAX_PAYLOAD*2) return 0;
    DROPFILES *packet=GlobalLock(mem);
    if (!packet) return 0;
    if (packet->pFiles>=sizeof(*packet) && packet->pFiles<size-1 && packet->fWide &&
        packet->pFiles%2==0) {
        size_t length=(size-packet->pFiles)/2;
        const wchar_t *ws=(const wchar_t*)((uint8_t*)packet+packet->pFiles);
        size_t end=0;
        while (end+1<length && (ws[end] || ws[end+1])) end++;
        if (end && end+1<length) {
            int need=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,ws,(int)end,NULL,0,NULL,NULL);
            if (need>0 && (unsigned)need<=MAX_PAYLOAD) {
                data->paths=malloc(need);
                if (data->paths) data->len=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,ws,(int)end,
                    (LPSTR)data->paths,need,NULL,NULL);
            }
        }
    }
    GlobalUnlock(mem);
    return data->len!=0;
}
int accept_drop(HGLOBAL mem,int move) {
    if (!unpack(&waiting[1],mem)) return 0;
    waiting[1].move=move;
    return 1;
}
uint64_t harepath_clip_set(const uint8_t *s,size_t n,uint32_t cut) {
    HGLOBAL files=build_drop(s,n);
    if (!files) return 0;
    HGLOBAL effect=GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,sizeof(DWORD));
    DWORD *value=effect?GlobalLock(effect):NULL;
    if (!value) {GlobalFree(files);if (effect) GlobalFree(effect);return 0;}
    *value=cut?DROPEFFECT_MOVE:DROPEFFECT_COPY;
    GlobalUnlock(effect);
    UINT format=RegisterClipboardFormatW(CFSTR_PREFERREDDROPEFFECT);
    HWND owner=GetActiveWindow();
    if (!format || !owner || !OpenClipboard(owner)) {GlobalFree(files);GlobalFree(effect);return 0;}
    uint64_t seq=0;
    if (EmptyClipboard() && SetClipboardData(CF_HDROP,files)) {
        files=NULL;
        if (SetClipboardData(format,effect)) {
            effect=NULL;
            seq=GetClipboardSequenceNumber();
        }
    }
    CloseClipboard();
    if (files) GlobalFree(files);
    if (effect) GlobalFree(effect);
    return seq;
}
uint64_t harepath_payload(uint32_t dropped,HarepathFileInfo *meta) {
    Payload *data=&waiting[dropped?1:0];
    if (!dropped) {
        clear(data);
        if (!OpenClipboard(GetActiveWindow())) {meta->error=ERROR_BUSY;return 0;}
        if (unpack(data,GetClipboardData(CF_HDROP))) {
            HGLOBAL pref=GetClipboardData(RegisterClipboardFormatW(CFSTR_PREFERREDDROPEFFECT));
            if (pref && GlobalSize(pref)>=sizeof(DWORD)) {
                DWORD *effect=GlobalLock(pref);
                if (effect) {data->move=(*effect&DROPEFFECT_MOVE)!=0;GlobalUnlock(pref);}
            }
            data->stamp=GetClipboardSequenceNumber();
        }
        CloseClipboard();
    }
    meta->flags=data->move;
    meta->stamp=data->stamp;
    return data->len;
}
uint64_t harepath_take(uint32_t dropped,uint8_t *out,size_t cap) {
    Payload *data=&waiting[dropped?1:0];
    size_t n=data->len;
    if (n>cap) n=0;
    if (n) memcpy(out,data->paths,n);
    clear(data);
    return n;
}
void harepath_clip_finish(uint64_t seq) {
    if (seq && OpenClipboard(GetActiveWindow())) {
        if (seq==GetClipboardSequenceNumber()) EmptyClipboard();
        CloseClipboard();
    }
}
