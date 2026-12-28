// Optional, disposable thumbnail storage. One file, one writer, no paths or
// filenames. Blood owns the preference and supplies the exact source version
// and requested box. The fixed-size index and byte ring have independent
// limits. The file grows as images arrive, up to 1 GiB including the index.
//
// Never trust the index or a partially written tile. Both carry checksums.
// The last completed index remains readable until a clean close. Interrupted
// overwrites are misses. This is a cache, not a transaction log.
#include "bridge.h"

#ifdef _WIN32
#include "win.h"
typedef HANDLE File;
#define CLOSED INVALID_HANDLE_VALUE
static SRWLOCK lock=SRWLOCK_INIT;
static void enter(void) {AcquireSRWLockExclusive(&lock);}
static void leave(void) {ReleaseSRWLockExclusive(&lock);}
static void reader(void) {AcquireSRWLockShared(&lock);}
static void finish_read(void) {ReleaseSRWLockShared(&lock);}
static void close_file(File file) {CloseHandle(file);}
static int seek_file(File file,uint64_t pos) {
    return SetFilePointerEx(file,(LARGE_INTEGER){.QuadPart=(LONGLONG)pos},NULL,FILE_BEGIN);
}
static int read_at(File file,uint64_t pos,void *dst,size_t n) {
    DWORD got=0;
    OVERLAPPED at={.Offset=(DWORD)pos};
    return ReadFile(file,dst,(DWORD)n,&got,&at) && got==n;
}
static int write_at(File file,uint64_t pos,const void *src,size_t n) {
    DWORD put=0;
    OVERLAPPED at={.Offset=(DWORD)pos};
    return WriteFile(file,src,(DWORD)n,&put,&at) && put==n;
}
static int reset_file(File file) {return seek_file(file,0) && SetEndOfFile(file);}
static int drive(const uint8_t *s,size_t n) {
    if (n<3 || s[1]!=':' || s[2]!='\\') return -1;
    int letter=(s[0]|32)-'a';
    return letter>=0 && letter<26?letter:-1;
}
static int fixed(int disk) {
    if (disk<0) return 0;
    wchar_t root[]={(wchar_t)(L'A'+disk),L':',L'\\',0};
    return GetDriveTypeW(root)==DRIVE_FIXED;
}
static File open_file(const uint8_t *s,size_t n,uint64_t *size) {
    if (!fixed(drive(s,n))) return CLOSED;
    wchar_t *path=extended(s,n,0);
    if (!path) return CLOSED;
    File file=CreateFileW(path,GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ,NULL,OPEN_ALWAYS,
        FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_OPEN_NO_RECALL|FILE_ATTRIBUTE_NOT_CONTENT_INDEXED,NULL);
    free(path);
    if (file!=CLOSED) {
        BY_HANDLE_FILE_INFORMATION info;
        if (GetFileType(file)!=FILE_TYPE_DISK || !GetFileInformationByHandle(file,&info) ||
            info.nNumberOfLinks!=1 || info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY|
            FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_RECALL_ON_OPEN|
            FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS)) {
            close_file(file);
            return CLOSED;
        }
        *size=((uint64_t)info.nFileSizeHigh<<32)|info.nFileSizeLow;
    }
    return file;
}
#else
#include "posix.h"
#include <sys/file.h>
#include <pthread.h>
typedef int File;
#define CLOSED (-1)
static pthread_rwlock_t lock=PTHREAD_RWLOCK_INITIALIZER;
static void enter(void) {pthread_rwlock_wrlock(&lock);}
static void leave(void) {pthread_rwlock_unlock(&lock);}
static void reader(void) {pthread_rwlock_rdlock(&lock);}
static void finish_read(void) {pthread_rwlock_unlock(&lock);}
static void close_file(File file) {close(file);}
static int read_at(File file,uint64_t pos,void *dst,size_t n) {
    return pread(file,dst,n,(off_t)pos)==(ssize_t)n;
}
static int write_at(File file,uint64_t pos,const void *src,size_t n) {
    return pwrite(file,src,n,(off_t)pos)==(ssize_t)n;
}
static int reset_file(File file) {return !ftruncate(file,0);}
static File open_file(const uint8_t *s,size_t n,uint64_t *size) {
    char *path=posix_path(s,n);
    if (!path) return CLOSED;
    File file=open(path,O_RDWR|O_CREAT|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK,0600);
    free(path);
    if (file!=CLOSED) {
        struct stat st;
        if (fstat(file,&st) || !S_ISREG(st.st_mode) || st.st_nlink!=1 || st.st_uid!=geteuid() ||
            (st.st_mode&0077) || flock(file,LOCK_EX|LOCK_NB)) {
            close_file(file);
            return CLOSED;
        }
        *size=(uint64_t)st.st_size;
    }
    return file;
}
#endif

// Only numeric fields cross a process boundary. The pixel record is either
// RGBA or RGB plus a common alpha value. Both reproduce every byte exactly.
typedef struct {
    uint64_t folder, name, version;
} Key;

typedef struct {
    Key key;
    uint64_t start, checksum;
    uint16_t width,height;
    uint8_t channels,alpha;
    uint16_t cost; // upper four bits are the requested box size class
} Record;
typedef struct {
    uint64_t magic, count, cursor, checksum;
} Header;
_Static_assert(sizeof(Record)==48 && sizeof(Header)==32,"tile cache version");

#define MAGIC UINT64_C(0x0153454c49544e56)
#ifndef HAREPATH_TILE_RECORDS
#define HAREPATH_TILE_RECORDS 65536u
#endif
#ifndef HAREPATH_TILE_BYTES
#define HAREPATH_TILE_BYTES (1024u*1024u*1024u)
#endif
#define BUCKETS (2u*HAREPATH_TILE_RECORDS)
#define START (4096u+HAREPATH_TILE_RECORDS*sizeof(Record))
#define RING (HAREPATH_TILE_BYTES-START)
_Static_assert((BUCKETS&(BUCKETS-1))==0 && START+384*384*4<HAREPATH_TILE_BYTES,"tile limits");

typedef struct {
    File file;
    uint64_t epoch, cursor, total_cost;
    unsigned skipped;
    uint64_t recent[256]; // skipped keys only, never persisted
    unsigned first, count, dirty, full;
    unsigned pending;
    uint8_t buffer[1024*1024];
#ifdef _WIN32
    LONG local[26];
    File reads[16];
#endif
    // Hash chains refer to record number + 1. Zero is an empty link.
    uint32_t head[BUCKETS], link[HAREPATH_TILE_RECORDS];
    Record records[HAREPATH_TILE_RECORDS];
} Store;

static Store *store;
static uint64_t generation;

// Non-cryptographic fingerprints detect stale or damaged data. They neither
// encrypt nor authenticate the images.
static uint64_t hash_bytes(const void *src,size_t length,uint64_t seed) {
    const uint64_t prime=UINT64_C(0x9e3779b185ebca87);
    const uint8_t *p=src;
    uint64_t a=seed+length*prime,b=~seed;
    while (length>=16) {
        uint64_t x,y;
        memcpy(&x,p,8);
        memcpy(&y,p+8,8);
        a=(a^x)*prime;
        b=(b^y)*prime;
        p+=16;
        length-=16;
    }
    while (length--) a=(a^*p++)*prime;
    a^=(b<<17)|(b>>47);
    a=(a^(a>>33))*UINT64_C(0xc2b2ae3d27d4eb4f);
    return a^(a>>29);
}
static int separator(uint8_t c) {
#ifdef _WIN32
    return c=='\\' || c=='/';
#else
    return c=='/';
#endif
}
static uint64_t folder_id(const uint8_t *s,size_t n) {
    while (n && separator(s[n-1])) --n;
    return hash_bytes(s,n,MAGIC);
}
static Key identify(const uint8_t *s,size_t n,uint64_t bytes,uint64_t stamp,uint32_t w,uint32_t h) {
    size_t dir=n;
    while (dir && !separator(s[dir-1])) --dir;
    // Keep the record layout stable. Revision 4 reduces opaque WebP
    // directly in YUV. Older cached pixels must not mask a decoder change.
    uint64_t version[]={bytes,stamp,((uint64_t)w<<32)|h,4};
    return (Key){folder_id(s,dir),hash_bytes(s,n,bytes),hash_bytes(version,sizeof(version),MAGIC)};
}
static unsigned bucket(Key key) {return (unsigned)(key.name^key.version)&(BUCKETS-1);}
static unsigned ordinal(Store *d,unsigned pos) {return (d->first+pos)&(HAREPATH_TILE_RECORDS-1);}
static uint32_t length(Record r) {return r.width*(uint32_t)r.height*r.channels;}
static uint64_t offset(Record r) {return START+r.start%RING;}
static void insert(Store *d,unsigned i) {
    unsigned b=bucket(d->records[i].key);
    d->link[i]=d->head[b];
    d->head[b]=i+1;
    d->total_cost+=d->records[i].cost&4095u;
}
static unsigned lookup(Store *d,Key key) {
    unsigned it=d->head[bucket(key)];
    while (it) {
        if (!memcmp(&d->records[it-1].key,&key,sizeof(Key))) break;
        it=d->link[it-1];
    }
    return it;
}
static void forget(Store *d,unsigned i) {
    Record *r=d->records+i;
    if (!r->width) return;
    uint32_t *p=&d->head[bucket(r->key)];
    while (*p && *p!=i+1) p=&d->link[*p-1];
    if (*p) *p=d->link[i];
    d->total_cost-=r->cost&4095u;
    r->cost=0;
    r->width=0;
    d->dirty=1;
}

static int allowed(Store *d,const uint8_t *s,size_t n) {
#ifdef _WIN32
    int disk=drive(s,n);
    if (disk<0) return 0;
    LONG found=InterlockedCompareExchange(&d->local[disk],0,0);
    if (!found) {found=fixed(disk)?1:-1;InterlockedExchange(&d->local[disk],found);}
    return found>0;
#else
    (void)d;
    return n && s[0]=='/' && !(n>=9 && !memcmp(s,"/Volumes/",9)) &&
           !(n>=7 && !memcmp(s,"/media/",7)) && !(n>=11 && !memcmp(s,"/run/media/",11));
#endif
}

// On disk the index is always in age order. Rebuild the chains in memory,
// never from persisted pointers, offsets into structures or bucket numbers.
static int load_index(Store *d,uint64_t size) {
    Header h={.magic=MAGIC};
    if (!size) return write_at(d->file,0,&h,sizeof(h));
    if (size>HAREPATH_TILE_BYTES || size<sizeof(h) ||
        !read_at(d->file,0,&h,sizeof(h)) || h.magic!=MAGIC) return 0;
    if (!h.count || h.count>HAREPATH_TILE_RECORDS || h.cursor>UINT64_MAX/2) return 1;
    size_t bytes=h.count*sizeof(Record);
    if (!read_at(d->file,sizeof(h),d->records,bytes) ||
        hash_bytes(d->records,bytes,h.cursor)!=h.checksum) return 1;
    uint64_t end=0;
    for (unsigned i=0;i<h.count;i++) {
        Record r=d->records[i];
        if (!r.width || !r.height || r.width>384 || r.height>384 ||
            (r.channels!=3 && r.channels!=4) || r.start<end ||
            r.start>h.cursor || h.cursor-r.start>RING ||
            offset(r)+length(r)>size || r.start+length(r)>h.cursor) return 1;
        end=r.start+length(r);
    }
    for (unsigned i=0;i<h.count;i++) insert(d,i);
    d->cursor=h.cursor;
    d->count=(unsigned)h.count;
    return 1;
}

// Write contiguous runs together. A thumbnail is immediately readable
// from the tail buffer even if it has not reached the file yet.
static int flush(Store *d) {
    if (!d->pending) return 1;
    uint64_t pos=START+(d->cursor-d->pending)%RING;
    if (!write_at(d->file,pos,d->buffer,d->pending)) {d->full=1;return 0;}
    d->pending=0;
    return 1;
}

static int save_index(Store *d) {
    if (!flush(d)) return 0;
    if (!d->dirty) return 1;
    Record *copy=malloc(d->count*sizeof(Record));
    if (!copy && d->count) return 0;
    Header h={.magic=MAGIC,.cursor=d->cursor};
    for (unsigned pos=0;pos<d->count;pos++) {
        Record r=d->records[ordinal(d,pos)];
        if (r.width) copy[h.count++]=r;
    }
    size_t bytes=h.count*sizeof(Record);
    h.checksum=hash_bytes(copy,bytes,h.cursor);
    int ok=(!bytes || write_at(d->file,sizeof(h),copy,bytes)) && write_at(d->file,0,&h,sizeof(h));
    free(copy);
    return ok;
}

// Epochs prevent old workers from writing across a clear, refresh or toggle.
uint64_t harepath_tiles_open(const uint8_t *path,size_t n) {
    if (!path || !n) return 0;
    enter();
    uint64_t epoch=0;
    Store *d=store?NULL:calloc(1,sizeof(Store));
    if (d) {
        uint64_t size=0;
        d->file=open_file(path,n,&size);
        if (d->file!=CLOSED && load_index(d,size)) {
#ifdef _WIN32
            // Windows sync handles serialize positioned reads. Give the worker
            // pool independent file positions on a repeat visit. Fall back to
            // the writer handle if an additional handle is unavailable.
            if (size>START) for (unsigned i=0;i<16;i++) {
                d->reads[i]=ReOpenFile(d->file,GENERIC_READ,
                    FILE_SHARE_READ|FILE_SHARE_WRITE,FILE_FLAG_RANDOM_ACCESS);
            }
#endif
            store=d;
            epoch=d->epoch=++generation;
        } else {
            if (d->file!=CLOSED) close_file(d->file);
            free(d);
        }
    }
    leave();
    return epoch;
}

uint32_t harepath_tiles_close(uint64_t epoch,uint32_t clear) {
    enter();
    Store *d=store;
    int ok=d && epoch==d->epoch;
    if (ok) {
#ifdef _WIN32
        for (unsigned i=0;i<16;i++) {
            if (d->reads[i] && d->reads[i]!=CLOSED) close_file(d->reads[i]);
        }
#endif
        ok=clear?reset_file(d->file):save_index(d);
        close_file(d->file);
        free(d);
        store=NULL;
    }
    leave();
    return ok;
}

uint64_t harepath_tiles_forget(uint64_t epoch,const uint8_t *folder,size_t n) {
    if (!folder || !n) return 0;
    uint64_t id=folder_id(folder,n), result=0;
    enter();
    Store *d=store;
    if (d && d->epoch==epoch) {
        for (unsigned pos=0;pos<d->count;pos++) {
            unsigned i=ordinal(d,pos);
            if (d->records[i].key.folder==id) forget(d,i);
        }
        result=d->epoch=++generation;
    }
    leave();
    return result;
}

static uint64_t check(Record r,const uint8_t *p) {
    uint64_t shape=((uint64_t)r.width<<32)|((uint64_t)r.height<<16)|(r.channels<<8)|r.alpha;
    return hash_bytes(p,length(r),r.key.version^r.key.name^r.key.folder^shape);
}

uint32_t harepath_tile_get(uint64_t epoch,const uint8_t *path,size_t n,uint64_t bytes,uint64_t stamp,
                       uint32_t w,uint32_t h,uint8_t *out,size_t cap,HarepathFileInfo *meta) {
    if (!epoch || !path || !n || !stamp || !bytes || !w || !h || w>384 || h>384 ||
        !out || !meta || cap<4u*w*h) return 0;
    Key key=identify(path,n,bytes,stamp,w,h);
    reader();
    Store *d=store;
    unsigned match=d && d->epoch==epoch && allowed(d,path,n)?lookup(d,key):0;
    if (!match) {finish_read();return 0;}
    Record r=d->records[match-1];
    File use=d->file;
#ifdef _WIN32
    static LONG issued;
    static _Thread_local unsigned worker;
    if (!worker) worker=((unsigned)InterlockedIncrement(&issued)&15)+1;
    File stream=d->reads[worker-1];
    if (stream && stream!=CLOSED) use=stream;
#endif
    int read=r.width<=w && r.height<=h;
    if (read) {
        uint64_t tail=d->cursor-d->pending;
        if (r.start>=tail) memcpy(out,d->buffer+(r.start-tail),length(r));
        else read=read_at(use,offset(r),out,length(r));
    }
    finish_read();
    if (!read || check(r,out)!=r.checksum) {
        enter();
        if (store && store->epoch==epoch && store->records[match-1].start==r.start)
            forget(store,match-1);
        leave();
        return 0;
    }
    if (r.channels==3) {
        // Expand in place from the end without aliasing the next pixel.
        for (unsigned i=r.width*r.height;i>0;) {
            --i;
            uint8_t a=out[3*i],b=out[3*i+1],c=out[3*i+2];
            out[4*i]=a;out[4*i+1]=b;out[4*i+2]=c;out[4*i+3]=r.alpha;
        }
    }
    *meta=(HarepathFileInfo){.bytes=r.width,.stamp=r.height};
    return 1;
}

// A monotonic cursor in a circular byte stream keeps eviction independent
// of image dimensions. Never let a record straddle the end of the file.
static int append(Store *d,Record r,const uint8_t *payload) {
    uint32_t bytes=length(r);
    r.start=d->cursor;
    if (offset(r)+bytes>HAREPATH_TILE_BYTES) r.start+=HAREPATH_TILE_BYTES-offset(r);
    uint64_t end=r.start+bytes;
    // Large folders can evict an entire sequential pass just before its
    // next read. Under pressure in one folder and size class, keep tiles
    // that saved more work per byte than the current mean. Give a skipped
    // key a second chance on a quick revisit, and let the ring age slowly.
    if ((r.cost&4095u) && d->count &&
        (d->count==HAREPATH_TILE_RECORDS || end-d->records[d->first].start>RING)) {
        Record oldest=d->records[d->first];
        if (oldest.width && r.key.folder==oldest.key.folder && (r.cost>>12)==(oldest.cost>>12) &&
            (r.cost&4095u)*d->count <= d->total_cost) {
            uint64_t key=r.key.name ^ r.key.version;
            unsigned slot=(unsigned)key & 255;
            if (d->recent[slot]!=key && (++d->skipped & 255)) {
                d->recent[slot]=key;
                return 0;
            }
        }
    }
    while (d->count && (d->count==HAREPATH_TILE_RECORDS || end-d->records[d->first].start>RING)) {
        forget(d,d->first);
        d->first=ordinal(d,1);
        --d->count;
    }
    // An exact fit also ends a run, even though no padding was needed.
    if ((r.start!=d->cursor || offset(r)==START || d->pending+bytes>sizeof(d->buffer)) &&
        !flush(d)) return 0;
    memcpy(d->buffer+d->pending,payload,bytes);
    d->pending+=bytes;
    unsigned i=ordinal(d,d->count);
    d->records[i]=r;
    insert(d,i);
    d->cursor=end;
    d->count++;
    d->dirty=1;
    return 1;
}

uint32_t harepath_tile_put(uint64_t epoch,const uint8_t *path,size_t n,uint64_t bytes,uint64_t stamp,
                       uint32_t w,uint32_t h,uint32_t width,uint32_t height,
                       const uint8_t *pixels,size_t count,uint64_t us) {
    if (!epoch || !path || !n || !stamp || !bytes || !width || !height || !pixels ||
        width>w || height>h || w>384 || h>384 || count!=4u*width*height) return 0;
    Record r={.key=identify(path,n,bytes,stamp,w,h),.width=(uint16_t)width,
        .height=(uint16_t)height,.channels=3,.alpha=pixels[3]};
    for (size_t i=7;i<count;i+=4) if (pixels[i]!=r.alpha) {r.channels=4;break;}
    // Cost in microseconds per KiB. Saturate long stalls.
    uint64_t cost=(us>1000000?1000000:us)*1024/length(r);
    if (us && !cost) cost=1;
    unsigned group=((w>h?w:h)-1)/24;
    r.cost=(uint16_t)((group<<12)|(cost>4095?4095:cost));
    uint8_t *rgb=NULL;
    if (r.channels==3) {
        rgb=malloc(length(r));
        if (!rgb) return 0;
        for (unsigned i=0;i<width*height;i++) memcpy(rgb+3*i,pixels+4*i,3);
        pixels=rgb;
    }
    r.checksum=check(r,pixels);
    enter();
    Store *d=store;
    int ok=d && d->epoch==epoch && !d->full && allowed(d,path,n) && !lookup(d,r.key) &&
        append(d,r,pixels);
    leave();
    free(rgb);
    return ok;
}
