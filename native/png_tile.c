// PNG thumbnails for non-interlaced RGB8 and RGBA8 graphics. The PNG
// container, dimensions and chunk CRCs are checked in Blood. This path
// keeps only a bounded window of filtered bytes and two reconstructed
// scanlines. Its output is a straight-alpha image, area averaged in
// premultiplied form. Unsupported input goes back to the regular codec.
//
// Specifications: PNG sections 9 and 10, RFC 1950 and RFC 1951.
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#if defined(__x86_64__) && !defined(HAREPATH_PNG_PORTABLE)
#include <emmintrin.h>
#define PNG_SSE2 1
#endif

enum { SIDE=384, LINE=32768, WINDOW=32768, FLUSH=131072, SYMBOLS=32768 };

typedef struct {
    uint32_t r,g,b,a;
} Sample;
typedef struct {
    uint64_t r,g,b,a;
} Sum;
typedef struct {
    uint8_t lines[2][LINE];
    uint8_t bytes[FLUSH+258];
    uint16_t literal[SYMBOLS], distance[SYMBOLS];
    Sample stripe[SIDE];
    Sum sums[SIDE];
    unsigned sw,sh,w,h,channels;
    unsigned pending;
    unsigned current,read,done,unchanged,filled;
    unsigned start,end,window,capacity;
    uint32_t a,b;
    uint8_t *rgba;
} Tile;

// Each output column is exactly sw units wide. A source pixel occupies
// w units and can touch at most two output columns. Accumulate exact
// integer weights so neither edge needs padding or rounding.
static inline Sample sample(const uint8_t *p,unsigned n) {
    unsigned a=n==4?p[3]:255;
    return (Sample){a*p[0],a*p[1],a*p[2],a};
}
static inline void add(Sample *dst,Sample color,unsigned weight) {
    dst->r+=color.r*weight;
    dst->g+=color.g*weight;
    dst->b+=color.b*weight;
    dst->a+=color.a*weight;
}
// An unchanged run in a Sub row is encoded as zero bytes. In any
// reconstructed row the same run is visible one pixel apart. Find
// changes a group of bytes at a time, then add a single weighted
// sample for the whole run, including partial columns at both ends.
static inline unsigned run_length(const uint8_t *p,unsigned count,unsigned n,int sub) {
    unsigned stop=(count-1)*n,k=0;
#ifdef PNG_SSE2
    for (;k+16<=stop;k+=16) {
        __m128i x=_mm_loadu_si128((const __m128i*)(p+n+k));
        __m128i y=sub?_mm_setzero_si128():_mm_loadu_si128((const __m128i*)(p+k));
        unsigned m=65535^(unsigned)_mm_movemask_epi8(_mm_cmpeq_epi8(x,y));
        if (m) return 1+(k+__builtin_ctz(m))/n;
    }
#endif
    for (;k<stop;k++) if (p[n+k]!=(sub?0:p[k])) break;
    return 1+k/n;
}

static inline void horizontal(Tile *t,const uint8_t *p,unsigned n,int sub) {
    unsigned left=t->sw,rest=t->sw,x=0;
    Sample q={0};
    uint8_t px[4]={0};
    while (left) {
        unsigned run=run_length(p,left,n,sub);
        left-=run;
        if (sub) for (unsigned j=0;j<n;j++) px[j]+=p[j];
        Sample val=sample(sub?px:p,n);
        p+=n*run;
        unsigned weight=run*t->w;
        while (weight>=rest) {
            add(&q,val,rest);
            t->stripe[x++]=q;
            weight-=rest;
            rest=t->sw;
            q=(Sample){0};
        }
        add(&q,val,weight);
        rest-=weight;
    }
}

static void vertical(Tile *t) {
    unsigned weight=t->unchanged*t->h;
    t->unchanged=0;
    while (weight) {
        unsigned free=t->sh-t->filled;
        unsigned dy=free<weight?free:weight;
        weight-=dy;
        t->filled+=dy;
        for (unsigned x=0;x<t->w;x++) {
            Sample p=t->stripe[x];
            Sum *v=t->sums+x;
            v->r+=(uint64_t)dy*p.r;
            v->g+=(uint64_t)dy*p.g;
            v->b+=(uint64_t)dy*p.b;
            v->a+=(uint64_t)dy*p.a;
        }
        if (t->filled==t->sh) {
            unsigned area=t->sw*t->sh;
            uint8_t *out=t->rgba+4*t->done*t->w;
            for (unsigned x=0;x<t->w;x++) {
                Sum v=t->sums[x];
                // The denominator is at most 255 * 12,582,912. A value
                // off a half-integer differs by over 1e-10. This bias
                // absorbs binary64 rounding on exact ties only.
                const double half=0.500000000001;
                double scale=1./(double)(v.a?v.a:1);
                out[4*x+0]=(uint8_t)(v.r*scale+half);
                out[4*x+1]=(uint8_t)(v.g*scale+half);
                out[4*x+2]=(uint8_t)(v.b*scale+half);
                out[4*x+3]=(uint8_t)(v.a*(1./area)+half);
                t->sums[x]=(Sum){0};
            }
            t->done++;
            t->filled=0;
        }
    }
}

static inline unsigned paeth(int x,int y,int z) {
    int a=abs(y-z), b=abs(x-z), c=abs(x+y-2*z);
    return a<=b && a<=c ? x : (b<=c ? y : z);
}
static inline void sub_line(uint8_t *dst,const uint8_t *src,unsigned size,unsigned n) {
    unsigned i=0;
#ifdef PNG_SSE2
    __m128i carry=_mm_setzero_si128();
    for (;i+16<=size;i+=16) {
        __m128i v=_mm_add_epi8(_mm_loadu_si128((const __m128i*)(src+i)),carry);
        if (n==3) {
            v=_mm_add_epi8(v,_mm_slli_si128(v,3));
            v=_mm_add_epi8(v,_mm_slli_si128(v,6));
            v=_mm_add_epi8(v,_mm_slli_si128(v,12));
            carry=_mm_srli_si128(v,13);
        } else {
            v=_mm_add_epi8(v,_mm_slli_si128(v,4));
            v=_mm_add_epi8(v,_mm_slli_si128(v,8));
            carry=_mm_srli_si128(v,12);
        }
        _mm_storeu_si128((__m128i*)(dst+i),v);
    }
#endif
    for (;i<size;i++) dst[i]=src[i]+(i<n?0:dst[i-n]);
}
static inline void line_filter(uint8_t *restrict dst,const uint8_t *src,const uint8_t *prev,
                               unsigned size,unsigned n,unsigned kind) {
    if (kind==0) {memcpy(dst,src,size);return;}
    if (kind==2) {
        for (unsigned i=0;i<size;i++) dst[i]=src[i]+prev[i];
        return;
    }
    for (unsigned i=0;i<n;i++)
        dst[i]=src[i]+(kind==3?prev[i]/2:prev[i]);
    if (kind==3) {
        for (unsigned i=n;i<size;i++) dst[i]=src[i]+(prev[i]+dst[i-n])/2;
    } else {
        unsigned i=n;
        for (;i+12<=size;) {
            // If left and upper-left are equal, Paeth chooses up.
            // Twelve zero deltas reproduce four RGB or three RGBA pixels.
            static const uint8_t zero[12];
            if (!memcmp(dst+i-n,prev+i-n,n) && !memcmp(src+i,zero,12)) {
                memcpy(dst+i,prev+i,12);i+=12;
                continue;
            }
            for (unsigned j=0;j<n;j++,i++) {
                int a=dst[i-n],b=prev[i],c=prev[i-n];
                dst[i]=src[i]+(b==c?a:paeth(a,b,c));
            }
        }
        for (;i<size;i++) dst[i]=src[i]+paeth(dst[i-n],prev[i],prev[i-n]);
    }
}

// Bounds on 'a' and 'b' after at most 4096 unsigned bytes of value 255
// fit in 32 bits. Zero Up rows have a constant checksum contribution.
static inline void checksum(Tile *t,const uint8_t *p,unsigned n) {
    uint32_t a=t->a,b=t->b;
    while (n) {
        unsigned count=n<4096?n:4096;
        n-=count;
#ifdef PNG_SSE2
        if (count>=16) {
            const __m128i hi=_mm_setr_epi16(16,15,14,13,12,11,10,9);
            const __m128i lo=_mm_setr_epi16(8,7,6,5,4,3,2,1);
            const __m128i zero=_mm_setzero_si128();
            __m128i sums=zero,before=zero,weight=zero;
            b+=a*(count&~15u);
            for (;count>=16;count-=16) {
                __m128i v=_mm_loadu_si128((const __m128i*)p);
                p+=16;
                before=_mm_add_epi32(before,sums);
                sums=_mm_add_epi32(sums,_mm_sad_epu8(v,zero));
                weight=_mm_add_epi32(weight,_mm_madd_epi16(_mm_unpacklo_epi8(v,zero),hi));
                weight=_mm_add_epi32(weight,_mm_madd_epi16(_mm_unpackhi_epi8(v,zero),lo));
            }
            __m128i q=_mm_add_epi32(_mm_slli_epi32(before,4),weight);
            q=_mm_add_epi32(q,_mm_srli_si128(q,8));
            b+=_mm_cvtsi128_si32(_mm_add_epi32(q,_mm_srli_si128(q,4)));
            a+=_mm_cvtsi128_si32(_mm_add_epi32(sums,_mm_srli_si128(sums,8)));
        }
#endif
        for (unsigned i=0;i<count;i++) {a+=*p++;b+=a;}
        a%=65521;
        b%=65521;
    }
    t->a=a;t->b=b;
}
static int scanline(Tile *t,const uint8_t *p) {
    static const uint8_t zero[LINE];
    unsigned n=t->channels;
    unsigned size=t->sw*n;
    unsigned kind=*p;
    if (kind>4 || t->read>=t->sh) return 0;
    const uint8_t *prev=t->lines[t->current];
    if (kind==2 && t->read && !memcmp(p+1,zero,size)) {
        t->a=(t->a+2)%65521;
        t->b=(t->b+t->a*(size+1))%65521;
    } else {
        checksum(t,p,size+1);
        if (kind!=1 || !t->pending || memcmp(prev,p+1,size)) {
            vertical(t);
            t->current^=1;
            uint8_t *dst=t->lines[t->current];
            if (kind==1) {
                // Reconstruct lazily if a later row needs the pixels.
                memcpy(dst,p+1,size);
                if (n==3) horizontal(t,dst,3,1);
                else horizontal(t,dst,4,1);
            } else {
                if (t->pending && kind) {
                    if (n==3) sub_line(t->lines[t->current^1],prev,size,3);
                    else sub_line(t->lines[t->current^1],prev,size,4);
                }
                if (n==3) {
                    line_filter(dst,p+1,prev,size,3,kind);
                    horizontal(t,dst,3,0);
                } else {
                    line_filter(dst,p+1,prev,size,4,kind);
                    horizontal(t,dst,4,0);
                }
            }
            t->pending=kind==1;
        }
    }
    t->unchanged++;
    t->read++;
    return 1;
}

// Keep the last complete DEFLATE window even when a match refers into
// a scanline already processed. The unfiltered rows are always separate.
static int consume(Tile *t) {
    unsigned stride=t->sw*t->channels+1;
    while (t->end-t->start>=stride) {
        if (!scanline(t,t->bytes+t->start)) return 0;
        t->start+=stride;
    }
    if (t->end>=FLUSH) {
        // Partial scanline is at most LINE bytes, never more than WINDOW.
        unsigned drop=t->end-WINDOW;
        memmove(t->bytes,t->bytes+drop,WINDOW);
        t->start-=drop;
        t->end=WINDOW;
    }
    return 1;
}

// The last four bytes are the zlib check value. They make it safe to
// look ahead even for a code ending in the last byte. No bits from
// the check value are allowed to be consumed.
typedef struct {
    const uint8_t *p;
    unsigned at,limit;
} Bits;
static inline unsigned peek(Bits *b) {
    if (b->at>b->limit) return 0;
    uint32_t v;
    memcpy(&v,b->p+b->at/8,4);
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    v=__builtin_bswap32(v);
#endif
    return v>>(b->at&7);
}
static inline unsigned take(Bits *b,unsigned n) {
    unsigned v=peek(b)&((1u<<n)-1);
    b->at+=n;
    return v;
}
static inline unsigned symbol(Bits *b,const uint16_t *table,unsigned mask) {
    uint16_t code=table[peek(b)&mask];
    b->at+=code&15;
    return code && b->at<=b->limit?code>>4:512;
}

// Expand a canonical prefix into the table slots that start with it. Limit
// total table construction separately from the compressed block count.
static unsigned make_table(Tile *t,uint16_t *table,const uint8_t *width,unsigned count,unsigned max) {
    unsigned used[16]={0},next[16]={0},top=0;
    for (unsigned i=0;i<count;i++) {
        unsigned n=width[i];
        if (n>max) return 0;
        used[n]++;
        if (n>top) top=n;
    }
    if (!top || (1u<<top)>t->capacity) return 0;
    t->capacity-=1u<<top;
    unsigned code=0;
    for (unsigned n=1;n<=top;n++) {
        code<<=1;
        next[n]=code;
        code+=used[n];
        if (code>(1u<<n)) return 0;
    }
    if (code!=(1u<<top) && !(top==1 && max==15)) return 0;
    if (top==1) table[1]=0;
    for (unsigned i=0;i<count;i++) {
        unsigned n=width[i];
        if (!n) continue;
        unsigned pos=__builtin_bitreverse16((uint16_t)next[n]++)>>(16-n);
        unsigned value=i*16+n;
        for (;pos<(1u<<top);pos+=1u<<n) table[pos]=(uint16_t)value;
    }
    return (1u<<top)-1;
}
static int tables(Tile *t,Bits *b,unsigned type,unsigned *lmask,unsigned *dmask) {
    uint8_t lengths[320];
    unsigned lit=288,dist=32;
    if (type==1) {
        memset(lengths,8,144);
        memset(lengths+144,9,112);
        memset(lengths+256,7,24);
        memset(lengths+280,8,8);
        memset(lengths+288,5,32);
    } else {
        static const uint8_t order[19]={16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
        unsigned n;
        lit=257+take(b,5);
        dist=1+take(b,5);
        n=4+take(b,4);
        if (lit>286 || dist>30) return 0;
        uint8_t widths[19]={0};
        for (unsigned k=0;k<n;k++) widths[order[k]]=(uint8_t)take(b,3);
        uint16_t codes[128];
        unsigned mask=make_table(t,codes,widths,19,7);
        if (!mask) return 0;
        unsigned i=0;
        while (i<lit+dist) {
            unsigned s=symbol(b,codes,mask);
            if (s<=15) {lengths[i++]=(uint8_t)s;continue;}
            if (s>18 || (s==16 && !i)) return 0;
            unsigned u=s==16?3+take(b,2):s==17?3+take(b,3):11+take(b,7);
            if (u>lit+dist-i) return 0;
            memset(lengths+i,s==16?lengths[i-1]:0,u);
            i+=u;
        }
    }
    if (!lengths[256] || b->at>b->limit) return 0;
    *lmask=make_table(t,t->literal,lengths,lit,15);
    *dmask=make_table(t,t->distance,lengths+lit,dist,15);
    return *lmask && *dmask;
}
static inline void repeat(uint8_t *p,unsigned count,unsigned distance) {
    if (distance==1) {memset(p,p[-1],count);return;}
    while (count>distance) {
        memcpy(p,p-distance,distance);
        p+=distance;
        count-=distance;
        distance*=2;
    }
    memcpy(p,p-distance,count);
}
static int block(Tile *t,Bits *b,unsigned type) {
    unsigned lm,dm;
    if (!tables(t,b,type,&lm,&dm)) return 0;
    for (;;) {
        unsigned s=symbol(b,t->literal,lm);
        if (s<256) {
            t->bytes[t->end++]=(uint8_t)s;
        } else {
            if (s==256) return 1;
            if (s>285) return 0;
            unsigned len=s-254;
            if (s==285) len=258;
            else if (s>=265) {
                unsigned n=(s-261)>>2;
                len=3+((4+((s-265)&3))<<n)+take(b,n);
            }
            unsigned code=symbol(b,t->distance,dm);
            if (code>29) return 0;
            unsigned d=code+1;
            if (code>3) {
                unsigned n=(code>>1)-1;
                d=1+((2+(code&1))<<n)+take(b,n);
            }
            if (d>t->end || d>t->window || b->at>b->limit) return 0;
            repeat(t->bytes+t->end,len,d);
            t->end+=len;
        }
        if (t->end>=FLUSH && !consume(t)) return 0;
    }
}
static int plain(Tile *t,Bits *b) {
    b->at=(b->at+7)&~7u;
    unsigned n=take(b,16);
    if ((n^take(b,16))!=65535 || b->at+8*n>b->limit) return 0;
    while (n) {
        unsigned k=FLUSH-t->end;
        if (k>n) k=n;
        memcpy(t->bytes+t->end,b->p+b->at/8,k);
        b->at+=8*k;
        t->end+=k;
        n-=k;
        if (t->end>=FLUSH && !consume(t)) return 0;
    }
    return 1;
}

static int inflate_tile(Tile *t,const uint8_t *z,size_t n) {
    Bits b={z+2,0,(unsigned)(n-6)*8};
    for (unsigned i=0;i<4096;i++) {
        unsigned final=take(&b,1);
        unsigned type=take(&b,2);
        if (type==3 || b.at>b.limit || !(type?block(t,&b,type):plain(t,&b))) return 0;
        if (final) {
            if ((b.at+7)/8!=b.limit/8 || !consume(t) || t->read!=t->sh ||
                t->start!=t->end || t->b!=256u*z[n-4]+z[n-3] || t->a!=256u*z[n-2]+z[n-1]) return 0;
            vertical(t);
            return t->done==t->h && t->filled==0;
        }
    }
    return 0;
}

uint32_t harepath_png_tile(const uint8_t *z,size_t n,uint32_t sw,uint32_t sh,uint32_t channels,
                       uint32_t w,uint32_t h,uint8_t *out,size_t cap) {
    if (!z || n<8 || n>4u*1024*1024 || !out || !w || !h || !sw || !sh ||
        w>SIDE || h>SIDE || w>sw || h>sh || cap<4u*w*h ||
        sw>8192 || sh>32768 || sw*sh>12582912 || (channels!=3 && channels!=4) ||
        (z[0]&15)!=8 || z[0]>120 || (z[1]&32) || (256u*z[0]+z[1])%31) return 0;
    Tile *t=malloc(sizeof(*t));
    if (!t) return 0;
    memset(t->lines[0],0,sw*channels);
    memset((uint8_t*)t+offsetof(Tile,sums),0,sizeof(*t)-offsetof(Tile,sums));
    t->sw=sw;t->sh=sh;t->channels=channels;
    t->w=w;t->h=h;t->rgba=out;
    t->a=1;
    t->capacity=1u<<25;
    t->window=256u<<(z[0]>>4);
    int ok=inflate_tile(t,z,n);
    free(t);
    return (uint32_t)ok;
}
