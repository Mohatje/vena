// Optional acceleration build only. Resolve the matching private codec pack
// beside this executable. Never search the folder being browsed or PATH.
typedef int (WINAPI *MovieRead)(const wchar_t *,UINT32,uint8_t *,HarepathFileInfo *);
typedef void (WINAPI *MovieStop)(void);
static INIT_ONCE pack_once=INIT_ONCE_STATIC_INIT;
static HMODULE pack_module;
static MovieRead pack_read;
static MovieStop pack_stop;

static BOOL CALLBACK open_pack(PINIT_ONCE flag,void *arg,void **result) {
    (void)flag;(void)arg;(void)result;
    wchar_t *path=calloc(32768,sizeof(wchar_t));
    if (!path) return TRUE;
    DWORD length=GetModuleFileNameW(NULL,path,32768);
    if (length && length<32768) {
        wchar_t *slash=wcsrchr(path,L'\\');
        const wchar_t suffix[]=L"HarepathVideo\\HarepathVideo.dll";
        if (slash && (size_t)(slash-path)+1+ARRAYSIZE(suffix)<=32768) {
            memcpy(slash+1,suffix,sizeof(suffix));
            pack_module=LoadLibraryExW(path,NULL,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
        }
    }
    free(path);
    if (pack_module) {
        pack_stop=(void*)GetProcAddress(pack_module,"close_video_v1");
        if (pack_stop) pack_read=(void*)GetProcAddress(pack_module,"video_tile_v1");
    }
    return TRUE;
}

static void close_pack(void) {
    if (pack_read) pack_stop();
    if (pack_module) FreeLibrary(pack_module);
    pack_read=NULL;pack_stop=NULL;pack_module=NULL;
    InitOnceInitialize(&pack_once);
}

static int read_pack(const wchar_t *path,UINT32 edge,uint8_t *out,HarepathFileInfo *meta) {
    if (edge>384 || !InitOnceExecuteOnce(&pack_once,open_pack,NULL,NULL) || !pack_read) return 0;
    MEMORYSTATUSEX memory={.dwLength=sizeof(memory)};
    ULONGLONG ram=GlobalMemoryStatusEx(&memory)?memory.ullAvailPhys>>30:2;
    unsigned cost=ram<2?12:ram<4?6:ram<8?3:1;
    if (!acquire_decoder(cost)) return 0;
    int ok=pack_read(path,edge,out,meta);
    release_decoder(cost);
    if (!ok || !meta->bytes || !meta->stamp || meta->bytes>edge || meta->stamp>edge) return 0;
    // The Windows fallback can seek beyond a dark introduction.
    return !dark_frame(out,meta);
}
