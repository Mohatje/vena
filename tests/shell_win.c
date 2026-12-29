// Real shell data objects, protected against changing the user's clipboard.
// Compile only for this test so the static format converters are exercised.
#include "../native/clipboard_win.c"
#include "../native/desktop_win.c"
#include <assert.h>

static unsigned event_kind;
uint64_t blood_ui_post_event(uint64_t host,uint64_t kind,uint64_t mods,int64_t x,int64_t y) {
    (void)host;(void)mods;(void)x;(void)y;
    event_kind=(unsigned)kind;
    return 1;
}


static void test_popup(const uint8_t *paths,size_t n,UINT flags) {
    IShellItemArray *items=NULL;
    IContextMenu *menu=NULL;
    assert(SUCCEEDED(shell_items(paths,n,&items)));
    assert(SUCCEEDED(context_for(items,flags,&menu)) && menu);
    HMENU popup=CreatePopupMenu();
    assert(popup);
    const uint8_t commands[]="Open in new tab\tCtrl+Enter\0Copy path\0Pin folder";
    assert(SUCCEEDED(populate_menu(menu,popup,flags,commands,sizeof(commands)-1)));
    int total=GetMenuItemCount(popup);
    assert(total>2);
    HMENU extra=GetSubMenu(popup,total-1);
    assert(extra && GetMenuItemCount(extra)==3 && GetMenuItemID(extra,0)==APP_FIRST);
    assert(app_verb(menu,GetMenuItemID(extra,2),flags)==APP_FIRST+2);
    assert(!app_verb(menu,0,flags));
    printf("Shell popup flags %u has %d Windows slots and %d Harepath entries\n",flags,total-2,GetMenuItemCount(extra));
    DestroyMenu(popup);
    IContextMenu_Release(menu);
    IShellItemArray_Release(items);
}

static void test_location(const char *relative) {
    wchar_t *absolute=absolute_path((const uint8_t*)relative,strlen(relative));
    assert(absolute);
    uint8_t path[32768];
    size_t n=utf8(absolute,path,sizeof(path));
    free(absolute);
    assert(n);
    test_popup(path,n,CON_BACKGROUND);
    test_popup(path,n,CON_DIRECTORY);
}

int main(void) {
    HRESULT hr=OleInitialize(NULL);
    assert(SUCCEEDED(hr));
    const uint8_t sample[]="C:\\Data\\日本語.txt\0D:\\A \\🪟.txt";
    uint8_t result[8192]={0};
    HarepathFileInfo meta={0};
    HGLOBAL blob=build_drop(sample,sizeof(sample)-1);
    assert(blob && accept_drop(blob,1));
    assert(harepath_payload(1,&meta)==sizeof(sample)-1 && meta.flags==1);
    assert(harepath_take(1,result,sizeof(result))==sizeof(sample)-1);
    assert(!memcmp(result,sample,sizeof(sample)-1));
    assert(harepath_payload(1,&meta)==0);
    GlobalFree(blob);
    assert(!build_drop(sample,sizeof(sample)));
    HGLOBAL bad=GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,64);
    assert(!accept_drop(bad,0));
    GlobalFree(bad);

    // Only query immutable local test sources. Never display or invoke a verb.
    const char *names[]={"tests\\shell_win.c","tests\\recycle_win.c"};
    uint8_t paths[8192];
    size_t count=0;
    for (unsigned i=0;i<2;++i) {
        wchar_t *absolute=absolute_path((const uint8_t*)names[i],strlen(names[i]));
        assert(absolute && GetFileAttributesW(absolute)!=INVALID_FILE_ATTRIBUTES);
        size_t used=utf8(absolute,paths+count,sizeof(paths)-count);
        assert(used);
        count+=used+(i==0);
        free(absolute);
    }
    IShellItemArray *items=NULL;
    hr=shell_items(paths,count,&items);
    assert(SUCCEEDED(hr) && items);
    DWORD files=0;
    assert(SUCCEEDED(IShellItemArray_GetCount(items,&files)) && files==2);
    IDataObject *data=NULL;
    hr=IShellItemArray_BindToHandler(items,NULL,&BHID_DataObject,&IID_IDataObject,(void**)&data);
    assert(SUCCEEDED(hr) && data);
    POINTL pt={0,0};
    DWORD effect=DROPEFFECT_COPY|DROPEFFECT_MOVE;
    IDropTarget *dest=&target.api;
    assert(SUCCEEDED(IDropTarget_DragEnter(dest,data,0,pt,&effect)));
    assert(effect==DROPEFFECT_COPY && event_kind==V_OVER);
    assert(SUCCEEDED(IDropTarget_DragOver(dest,MK_SHIFT,pt,&effect)) && effect==DROPEFFECT_MOVE);
    assert(SUCCEEDED(IDropTarget_Drop(dest,data,MK_SHIFT,pt,&effect)));
    assert(effect==DROPEFFECT_COPY && event_kind==V_LEAVE);
    assert(harepath_payload(1,&meta)==count && meta.flags==1);
    assert(harepath_take(1,result,sizeof(result))==count && !memcmp(paths,result,count));
    window.dragging=TRUE;
    effect=DROPEFFECT_COPY|DROPEFFECT_MOVE;
    event_kind=0;
    assert(SUCCEEDED(IDropTarget_DragEnter(dest,data,0,pt,&effect)));
    for (int i=0;i<10000;i++) {
        pt.x=i%1000;
        assert(SUCCEEDED(IDropTarget_DragOver(dest,0,pt,&effect)));
    }
    assert(!event_kind);
    assert(SUCCEEDED(IDropTarget_Drop(dest,data,0,pt,&effect)));
    assert(effect==DROPEFFECT_COPY && event_kind==V_FILES);
    assert(harepath_payload(1,&meta)==count && !meta.flags);
    assert(harepath_take(1,result,sizeof(result))==count && !memcmp(paths,result,count));
    window.dragging=FALSE;
    IDataObject_Release(data);
    IContextMenu *menu=NULL;
    hr=IShellItemArray_BindToHandler(items,NULL,&BHID_SFUIObject,&IID_IContextMenu,(void**)&menu);
    assert(SUCCEEDED(hr) && menu);
    HMENU popup=CreatePopupMenu();
    assert(popup);
    hr=IContextMenu_QueryContextMenu(menu,popup,0,1,0x7fff,CMF_NORMAL|CMF_EXPLORE);
    assert(SUCCEEDED(hr) && GetMenuItemCount(popup)>0);
    printf("2 paths, clipboard round trip, shell drop and %d native menu entries OK\n",GetMenuItemCount(popup));
    DestroyMenu(popup);
    IContextMenu_Release(menu);
    IShellItemArray_Release(items);
    test_popup(paths,strlen((char*)paths),CON_RENAME);
    test_popup(paths,count,CON_EXTENDED);
    test_location("tests");
    test_location("\\");
    clear_files();
    OleUninitialize();
    return 0;
}
