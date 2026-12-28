// In-memory ownership test for Harepath's Windows clipboard adapter. Use the real
// Windows HGLOBAL, DROPFILES and format conversions. Keep the system clipboard
// untouched, including when a simulated second application replaces a cut.
#include "../native/win.h"
#include <assert.h>

enum { preferred = 0xcafe };
static struct {
    BOOL busy;
    BOOL open;
    BOOL reject_effect;
    DWORD sequence;
    HGLOBAL files;
    HGLOBAL effect;
} local;

static BOOL begin(HWND owner) {
    assert(owner && !local.open);
    return local.open=!local.busy;
}
static void end(void) { assert(local.open);local.open=FALSE; }
static BOOL empty(void) {
    assert(local.open);
    if (local.files) assert(!GlobalFree(local.files));
    if (local.effect) assert(!GlobalFree(local.effect));
    local.files=local.effect=NULL;
    local.sequence++;
    return TRUE;
}
static HGLOBAL store(UINT format,HGLOBAL value) {
    assert(local.open);
    if (format==CF_HDROP) local.files=value;
    else {
        assert(format==preferred);
        if (local.reject_effect) return NULL;
        local.effect=value;
    }
    local.sequence++;
    return value;
}
static HGLOBAL read_format(UINT format) {
    assert(local.open && (format==CF_HDROP || format==preferred));
    return format==CF_HDROP?local.files:local.effect;
}
#define GetActiveWindow() ((HWND)(void*)&local)
#define OpenClipboard(owner) begin(owner)
#define EmptyClipboard() empty()
#define CloseClipboard() end()
#define GetClipboardSequenceNumber() local.sequence
#define RegisterClipboardFormatW(name) preferred
#define SetClipboardData(format,value) store((format),(value))
#define GetClipboardData(format) read_format(format)
#include "../native/clipboard_win.c"

int main(void) {
    const uint8_t sample[]="C:\\Data\\日本語.txt\0D:\\A \\🪟.txt";
    const uint8_t next[]="C:\\Data\\new.txt";
    const size_t n=sizeof(sample)-1;
    uint8_t output[128]={0};
    HarepathFileInfo meta={0};
    local.busy=TRUE;
    assert(!harepath_clip_set(sample,n,1));
    assert(!harepath_payload(0,&meta) && meta.error==ERROR_BUSY);
    local.busy=FALSE;
    meta=(HarepathFileInfo){0};
    uint64_t cut=harepath_clip_set(sample,n,1);
    assert(cut && !local.open);
    assert(harepath_payload(0,&meta)==n && meta.stamp==cut && meta.flags==1);
    // Paste has already been submitted when the owner changes.
    uint64_t newer=harepath_clip_set(next,sizeof(next)-1,0);
    assert(newer>cut && !local.open);
    assert(harepath_take(0,output,sizeof(output))==n && !memcmp(output,sample,n));
    harepath_clip_finish(cut);
    assert(harepath_payload(0,&meta)==sizeof(next)-1 && meta.stamp==newer && meta.flags==0);
    assert(harepath_take(0,output,sizeof(output))==sizeof(next)-1 && !memcmp(output,next,sizeof(next)-1));
    cut=harepath_clip_set(sample,n,1);
    assert(cut>newer);
    local.busy=TRUE;
    harepath_clip_finish(cut);
    assert(local.files && local.effect);
    local.busy=FALSE;
    harepath_clip_finish(cut);
    assert(!local.files && !local.effect && !local.open && !harepath_payload(0,&meta));
    // A clipboard host may accept the filenames but reject the move flag.
    local.reject_effect=TRUE;
    assert(!harepath_clip_set(sample,n,1) && !local.open);
    assert(harepath_payload(0,&meta)==n && meta.flags==0);
    assert(!harepath_take(0,output,1) && !harepath_take(0,output,sizeof(output)));
    assert(begin(GetActiveWindow()) && empty());
    end();
    clear_files();
    puts("Private clipboard sequence, intervening copy, busy owner and format rejection OK");
    return 0;
}
