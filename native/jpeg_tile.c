// Tile-only reduced JPEG decode (ITU-T T.81, annexes B, F, G). Unsupported
// layouts and invalid streams fall back to the normal decoder in Blood.
//
// A grid cell rarely needs the high frequencies of an 8x8 block. Decode its
// low corner and fold both the inverse cosine transform and chroma upsampling
// into the separable resize filter. No full-size image or coefficient array.
// The inspector and opening the original are independent of this approximation.
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <stdatomic.h>

// Keep a portable path for older processors and for non-x86 builds.
#if defined(__x86_64__) && defined(__clang__) && !defined(HAREPATH_JPEG_PORTABLE)
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#ifdef PF_AVX2_INSTRUCTIONS_AVAILABLE
#define HAREPATH_USE_AVX2() IsProcessorFeaturePresent(PF_AVX2_INSTRUCTIONS_AVAILABLE)
#endif
#else
#define HAREPATH_USE_AVX2() __builtin_cpu_supports("avx2")
#endif
#endif

#define LOOK 12
#define SYM_BITS 10
#define EOB 128
#define FORCE_INLINE static inline __attribute__((always_inline))

typedef struct {
    uint16_t offset[17], end[17];  // end is exclusive; no all-ones code
    uint8_t spec[16+256],kind;
    uint16_t single[1<<SYM_BITS]; // run, magnitude bits, total bits
    uint16_t *batch;              // run, total bits, ends with EOB
} Table;
// Separate canonical tables per worker. No image bytes or paths retained.
static _Thread_local Table tables[2][4];
static _Thread_local uint16_t skip_tables[4][1<<LOOK];

static int prepare(Table *t, const uint8_t *spec, unsigned n, unsigned ac) {
    if (t->kind==ac && !memcmp(t->spec,spec,n)) return 1;
    unsigned code=0, pos=0;
    memset(t->single,0,sizeof(t->single));
    if (ac==1) memset(t->batch,0,sizeof(skip_tables[0]));
    for (unsigned len=1; len<=16; ++len) {
        code <<= 1;
        unsigned limit = code+spec[len-1];
        if (limit >= (1u<<len)) goto invalid;
        t->end[len]=limit;
        t->offset[len]=pos-code;
        for (;code<limit;code++) {
            unsigned sym=spec[16+pos++], size=sym & 15, run=sym>>4;
            if (ac ? size>10 || (ac==1 && !size && run && run!=15) : sym>11) goto invalid;
            unsigned total=len+size;
            if (len<=SYM_BITS) {
                unsigned shift=SYM_BITS-len;
                for (unsigned i=code<<shift;i<((code+1)<<shift);i++)
                    t->single[i]=(sym<<5)|total;
            }
            if (ac==1 && len<=LOOK) {
                unsigned shift=LOOK-len;
                unsigned delta=sym ? run+1 : EOB;
                for (unsigned i=code<<shift; i<((code+1)<<shift); i++)
                    t->batch[i]=(delta<<5)|total;
            }
        }
    }
    // Combine consecutive symbols, including their amplitude bits. Codes may
    // extend past the lookahead if only the amplitude bits trail the window.
    if (ac==1) {
        for (unsigned i=0;i<1u<<LOOK;i++) {
            unsigned bits=t->batch[i]&31, run=t->batch[i]>>5;
            while (bits && bits<LOOK && run<64) {
                unsigned p=(i<<bits)&((1u<<LOOK)-1);
                unsigned s=t->single[p>>(LOOK-SYM_BITS)];
                unsigned extra=s&31, amp=(s>>5)&15;
                if (!extra || bits+extra-amp>LOOK) break;
                bits+=extra;
                run+=s>>5 ? 1+(s>>9) : EOB;
            }
            t->batch[i]=(run<<5)|bits;
        }
    }
    t->kind=ac;
    memcpy(t->spec,spec,n);
    return 1;
invalid:
    // The slot no longer contains the preceding table.
    memset(t->spec,0,16);
    return 0;
}

typedef struct {
    const uint8_t *at, *end;
    uint64_t bits;
    int count;
} Reader;

FORCE_INLINE uint64_t peek(Reader *r) {
    if (__builtin_expect(r->count<27,0)) {
        const uint8_t *p=r->at;
        if (__builtin_expect(r->end-p>=8,1)) {
            uint64_t v;
            memcpy(&v,p,8);
            uint64_t b=~v;
            if (__builtin_expect(!((b-UINT64_C(0x0101010101010101)) & v & UINT64_C(0x8080808080808080)),1)) {
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
                v=__builtin_bswap64(v);
#endif
                unsigned bytes=(64-r->count)/8;
                r->bits |= v>>r->count;
                r->count += 8*bytes;
                r->at=p+bytes;
                return r->bits;
            }
        }
        // Byte stuffing, restart markers and the end of the scan.
        while (r->count<=56 && p<r->end) {
            unsigned byte=*p;
            if (byte==255) {
                if (p+1==r->end || p[1]!=0) break;
                ++p;
            }
            ++p;
            r->bits|=(uint64_t)byte<<(56-r->count);
            r->count+=8;
        }
        r->at=p;
    }
    return r->bits;
}

static unsigned long_code(const Table *t, unsigned head) {
    for (unsigned len=SYM_BITS+1;len<=16;len++) {
        unsigned code=head>>(16-len);
        if (code<t->end[len]) {
            unsigned i=(t->offset[len]+code)&65535;
            if (i>=256) return 0;
            unsigned sym=t->spec[16+i];
            return (sym<<5)|(len+(sym&15));
        }
    }
    return 0;
}

FORCE_INLINE unsigned symbol(const Table *t,uint64_t word) {
    unsigned code=t->single[word>>(64-SYM_BITS)];
    return __builtin_expect(code!=0,1) ? code : long_code(t,word>>48);
}

FORCE_INLINE int signed_bits(uint64_t word,unsigned code) {
    int width=(code>>5)&15;
    int val=(word>>(64-(code&31)))&((1u<<width)-1);
    return val - ((val*2+1 < 1<<width) ? (1<<width)-1 : 0);
}

FORCE_INLINE int read_dc(Reader *r,const Table *t,int *predictor) {
    uint64_t word=peek(r);
    unsigned code=symbol(t,word), bits=code&31;
    if (!bits || (r->count-=(int)bits)<0) return 0;
    r->bits=word<<bits;
    *predictor+=signed_bits(word,code);
    return *predictor>=-2048 && *predictor<=2047;
}

FORCE_INLINE int skip_ac(Reader *r, const Table *t, unsigned k) {
    // A group lookup needs only LOOK bits. Defer a refill until we need
    // them. Fall back to one symbol for a long code, a clipped amplitude
    // or a group that could cross into the following block's DC data.
    const uint16_t *batch=t->batch;
    while (k<64) {
        uint64_t word=r->count<LOOK?peek(r):r->bits;
        unsigned skip=batch[word>>(64-LOOK)], delta=skip>>5, bits=skip&31;
        if (__builtin_expect(!bits || k+(delta&127)>=64 || bits>(unsigned)r->count,0)) {
            word=peek(r);
            unsigned code=symbol(t,word);
            bits=code&31;
            if (!bits) return 0;
            delta=code>>5 ? 1+(code>>9) : EOB;
        }
        if ((r->count-=(int)bits)<0) return 0;
        r->bits=word<<bits;
        k+=delta;
    }
    return k==64 || (k>EOB && k<EOB+64);
}

typedef struct {
    unsigned sx, sy, width, height, quant;
    const Table *dc, *ac;
    int16_t *blocks;
    // Quantizer and destination for a baseline AC coefficient. The last
    // retained zigzag index is 51 and a run can skip at most 15 entries.
    uint16_t places[52+15];
    unsigned terms;
    uint64_t spectral;
    int previous;
} Component;
typedef struct {
    unsigned sw,sh,w,h,cols,rows,n,progressive,interval,dc_bit;
    uint8_t q[4][64];
    unsigned defined[2];
    Component c[3];
    int16_t *storage;
} Frame;

static unsigned word(const uint8_t *p) {
    return p[0]*256+p[1];
}

static int header(Frame *f, const uint8_t *p,size_t n) {
    if (f->n || n<6 || p[0]!=8 || word(p+1)!=f->sh || word(p+3)!=f->sw ||
        (p[5]!=1 && p[5]!=3) || n!=6+3*p[5]) return 0;
    // At small reductions we need the progressive refinement bits. Leave
    // these scans to the regular decoder instead of softening fine detail.
    if (f->progressive && (5*f->w>f->sw || 5*f->h>f->sh)) return 0;
    f->n=p[5];
    p+=6;
    size_t cells=0;
    for (unsigned j=0;j<f->n;j++,p+=3) {
        Component *c=f->c+j;
        c->sx=p[1]>>4;
        c->sy=p[1]&15;
        if ((f->n==3 && p[0]!=j+1) || (f->n==1 && p[0]!=1) ||
            !c->sx || !c->sy || c->sx>2 || c->sy>2 ||
            ((j || f->n==1) && p[1]!=17) || p[2]>=4) return 0;
        c->quant=p[2];
        if (!j) {
            f->cols=(f->sw+8*c->sx-1)/(8*c->sx);
            f->rows=(f->sh+8*c->sy-1)/(8*c->sy);
        }
        c->width=f->cols*c->sx;
        c->height=f->rows*c->sy;
        // Select terms per axis by this component's actual reduction.
        // Subsampled color needs a wider band than luma on large tiles.
        unsigned u=f->sw/(f->w*(f->c[0].sx/c->sx));
        unsigned v=f->sh/(f->h*(f->c[0].sy/c->sy));
        unsigned level=u<v?u:v;
        c->terms=level>=19?1:level>=8?2:level>=2?4:6;
        cells+=c->width*c->height*c->terms*c->terms;
    }
    if (cells>4500000) return 0;
    f->storage=malloc(cells*sizeof(int16_t));
    if (!f->storage) return 0;
    int16_t *at=f->storage;
    for (unsigned j=0;j<f->n;j++) {
        Component *c=f->c+j;
        c->blocks=at;
        // For each component the DC scan writes every block once. Zero
        // unfilled AC slots together instead of a dynamic clear per block.
        const size_t count=c->width*c->height*c->terms*c->terms;
        if (c->terms>1) memset(at,0,count*sizeof(*at));
        at+=count;
    }
    return 1;
}

// A progressive JPEG carries all block means in the DC scans. AC refinement
// data can be skipped entirely at thumbnail resolution.
static const uint8_t *past_entropy(const uint8_t *p,const uint8_t *end) {
    while (p<end) {
        p=memchr(p,255,end-p);
        if (!p || end-p<2) return NULL;
        if (p[1] && (p[1]<208 || p[1]>215)) return p;
        p+=2;
    }
    return NULL;
}

// First entries of the JPEG zigzag, in transposed order so the horizontal
// pass can work on all vertical components at once.
static const int8_t zig6[52]={
    0,6,1,2,7,12,18,13,8,3,4,9,14,19,24,30,25,20,15,10,5,-1,11,16,21,26,
    31,-1,-1,-1,32,27,22,17,-1,-1,-1,-1,23,28,33,-1,-1,-1,-1,34,29,-1,-1,-1,-1,35
};
static const int8_t zig4[25]={
    0,4,1,2,5,8,12,9,6,3,-1,7,10,13,-1,-1,-1,14,11,-1,-1,-1,-1,-1,15
};
static const int8_t zig2[5]={0,2,1,-1,3};

static unsigned last_ac(unsigned terms) {
    return terms==2?4:terms==4?24:51;
}
static int ac_slot(unsigned terms,unsigned k) {
    return terms==2?zig2[k]:terms==4?zig4[k]:zig6[k];
}

FORCE_INLINE int read_low(Reader *r,Component *c,const uint8_t *q,int16_t *block,unsigned m) {
    if (m==1) return skip_ac(r,c->ac,1);
    int base=*block*q[0];
    if (base<INT16_MIN || base>INT16_MAX) return 0;
    unsigned k=1, last=last_ac(m);
    while (k<=last) {
        // Most codes fit in the table lookahead. Refill and retry when
        // either a longer prefix or its amplitude needs more bits.
        uint64_t word=r->count<SYM_BITS?peek(r):r->bits;
        unsigned code=symbol(c->ac,word);
        int n=(int)(code&31);
        if (__builtin_expect(!n || n>r->count,0)) {
            word=peek(r);
            code=symbol(c->ac,word);
            n=(int)(code&31);
        }
        if (!n || (r->count-=n)<0) return 0;
        r->bits=word<<n;
        if (!(code>>5)) {k=EOB;break;}
        k+=code>>9;
        // Unused entries are zero. They write zero into the DC slot,
        // which we fill just once after all retained AC values are known.
        unsigned place=c->places[k];
        int value=(int)(place>>8)*signed_bits(word,code);
        if (value<INT16_MIN || value>INT16_MAX) return 0;
        block[place&255]=(int16_t)value;
        k++;
    }
    *block=(int16_t)base;
    return k==EOB || skip_ac(r,c->ac,k);
}

// Non-interleaved progressive AC scans omit the padded MCU blocks. Keep
// only the first approximation of the low frequencies. Later AC refinements
// consume most of a large image's entropy stream for very little tile detail.
static int first_ac(Frame *f,Component *c,Reader *r,const Table *t,
                    unsigned ss,unsigned se,unsigned al) {
    unsigned sx=f->c[0].sx/c->sx,sy=f->c[0].sy/c->sy;
    unsigned nx=(f->sw+8*sx-1)/(8*sx),ny=(f->sh+8*sy-1)/(8*sy);
    unsigned until=f->interval, restart=0, remaining=0, m=c->terms;
    const uint8_t *q=f->q[c->quant];
    unsigned last=last_ac(m);
    for (unsigned y=0;y<ny;y++) for (unsigned x=0;x<nx;x++) {
        if (f->interval && !until) {
            if (remaining || r->count>7 || r->end-r->at<2 ||
                r->at[0]!=255 || r->at[1]!=208+restart) return 0;
            r->at+=2;
            r->bits=0;
            r->count=0;
            restart=(restart+1)&7;
            until=f->interval;
        }
        if (until) --until;
        if (remaining) { --remaining;continue; }
        int16_t *block=c->blocks+(y*c->width+x)*m*m;
        for (unsigned k=ss;k<=se;) {
            uint64_t word=peek(r);
            unsigned code=symbol(t,word), run=code>>9;
            int bits=(int)(code&31);
            if (!bits || (r->count-=(int)bits)<0) return 0;
            r->bits=word<<bits;
            if (!(code&480)) {
                if (run==15) {
                    k+=16;
                    if (k>se+1) return 0;
                    continue;
                }
                if (run) {
                    word=peek(r);
                    if ((r->count-=(int)run)<0) return 0;
                    remaining=(1u<<run)-1+(unsigned)(word>>(64-run));
                    r->bits=word<<run;
                }
                break;
            }
            k+=run;
            if (k>se) return 0;
            if (k<=last) {
                int slot=ac_slot(m,k);
                if (slot>=0) {
                    int value=signed_bits(word,code);
                    int mid=(1<<al)/2;
                    value=value*(1<<al)+(value<0?-mid:mid);
                    value*=q[k];
                    if (value<INT16_MIN || value>INT16_MAX) return 0;
                    block[slot]=(int16_t)value;
                }
            }
            ++k;
        }
    }
    return !remaining && r->count<=7;
}

// Most photos use a single baseline 4:2:0 scan. Its six consecutive
// blocks share one entropy stream. Give the compiler their actual order,
// removing sampling, restart and progressive checks from the inner loop.
FORCE_INLINE int baseline_block(Reader *r,Component *c,int16_t *v,const uint8_t *q,unsigned m) {
    if (!read_dc(r,c->dc,&c->previous)) return 0;
    *v=c->previous;
    return m==1 ? skip_ac(r,c->ac,1) : read_low(r,c,q,v,m);
}

FORCE_INLINE int resume_scan(Frame *f,Reader *r,unsigned *restart) {
    if (r->count>7 || r->end-r->at<2 || r->at[0]!=255 || r->at[1]!=208+*restart) return 0;
    r->at+=2;
    r->bits=0;
    r->count=0;
    *restart=(*restart+1)&7;
    for (unsigned j=0;j<f->n;j++) f->c[j].previous=0;
    return 1;
}

// Common interleaved 4:2:0 and 4:2:2 streams share the same four or six
// blocks per MCU. Avoid the nested component and sampling loops. Keep
// the no-restart version separate for the common phone and web layout.
FORCE_INLINE int scan_subsampled(Frame *f,Reader *input,unsigned lines,unsigned interval) {
    const unsigned m=f->c[0].terms,n=f->c[1].terms;
    Reader reader=*input,*r=&reader;
    Component *l=f->c,*u=l+1,*v=l+2;
    int16_t *a=l->blocks,*b=u->blocks,*c=v->blocks;
    const unsigned stride=l->width*m*m;
    const uint8_t *lq=f->q[l->quant],*uq=f->q[u->quant],*vq=f->q[v->quant];
    unsigned until=interval, restart=0;
    for(unsigned y=0;y<f->rows;++y) {
        for(unsigned x=0;x<f->cols;++x) {
            if (interval && !until) {
                if (!resume_scan(f,r,&restart)) return 0;
                until=interval;
            }
            if (until) --until;
            if (!baseline_block(r,l,a,lq,m) || !baseline_block(r,l,a+m*m,lq,m)
               || (lines==2 && (!baseline_block(r,l,a+stride,lq,m) || !baseline_block(r,l,a+stride+m*m,lq,m)))
               || !baseline_block(r,u,b,uq,n) || !baseline_block(r,v,c,vq,n)) return 0;
            a+=2*m*m;
            b+=n*n;
            c+=n*n;
        }
        if (lines==2) a+=stride;
    }
    *input=*r;
    return r->count<=7;
}

static __attribute__((noinline)) int scan_420(Frame *f,Reader *input) {
    return scan_subsampled(f,input,2,0);
}
static __attribute__((noinline)) int scan_camera(Frame *f,Reader *input) {
    return scan_subsampled(f,input,f->c[0].sy,f->interval);
}

// No chroma subsampling. All three components advance exactly one
// block per MCU and use the same coefficient width. Restart each
// interleaved chunk at its own boundary, including the common row interval.
static __attribute__((noinline)) int scan_444(Frame *f,Reader *input) {
    Reader reader=*input;
    const unsigned m=f->c[0].terms;
    Component *l=f->c,*u=l+1,*v=l+2;
    const uint8_t *lq=f->q[l->quant],*uq=f->q[u->quant],*vq=f->q[v->quant];
    unsigned stride=m*m,count=f->rows*f->cols*stride;
    unsigned restart=0,chunk=f->interval?f->interval*stride:count;
    for (unsigned start=0;start<count;start+=chunk) {
        if (start && !resume_scan(f,&reader,&restart)) return 0;
        unsigned limit=count-start>chunk?start+chunk:count;
        for (unsigned k=start;k<limit;k+=stride) {
            if (!baseline_block(&reader,l,l->blocks+k,lq,m) ||
                !baseline_block(&reader,u,u->blocks+k,uq,m) ||
                !baseline_block(&reader,v,v->blocks+k,vq,m)) return 0;
        }
    }
    *input=reader;
    return reader.count<=7;
}

static int scan(Frame *f,const uint8_t *p,unsigned n,Reader *r) {
    if (!f->n || n<6 || n!=4+2*p[0] || p[0]<1 || p[0]>f->n) return 0;
    unsigned ss=p[n-3], se=p[n-2], ah=p[n-1]>>4, al=p[n-1]&15;
    if (f->progressive && ss) {
        if (p[0]!=1 || !f->dc_bit || ss>se || se>63 || p[1]<1 || p[1]>f->n) return 0;
        Component *c=f->c+p[1]-1;
        unsigned id=p[2]&15;
        if (id>3 || !(f->defined[1]&(1u<<id)) || al>10) return 0;
        if (!ah) {
            uint64_t band=(UINT64_MAX<<ss)&(UINT64_MAX>>(63-se));
            if (c->spectral&band) return 0;
            c->spectral|=band;
            if (c->terms>1 && ss<=last_ac(c->terms))
                return first_ac(f,c,r,&tables[1][id],ss,se,al);
        }
        r->at=past_entropy(r->at,r->end);
        return r->at!=NULL;
    }
    if (p[0]!=f->n || ss || se!=(f->progressive?0u:63u) ||
        (ah ? (ah!=al+1 || f->dc_bit!=ah+1) : f->dc_bit) ||
        (!f->progressive && (ah || al)) || al>10) return 0;
    f->dc_bit=al+1;
    for (unsigned i=0;i<f->n;i++) {
        Component *c=f->c+i;
        unsigned sels=p[2*i+2],d=sels>>4,a=sels&15;
        if (p[2*i+1]!=i+1 || d>3 || a>3 || !f->q[c->quant][0] ||
            (!ah && !(f->defined[0]&(1u<<d))) ||
            (!f->progressive && !(f->defined[1]&(1u<<a)))) return 0;
        c->dc=&tables[0][d];
        c->ac=&tables[1][a];
        if (c->terms>1 && !f->progressive) {
            unsigned last=last_ac(c->terms);
            for(unsigned k=1;k<=last;k++) {
                int slot=ac_slot(c->terms,k);
                if (slot>=0) c->places[k]=(f->q[c->quant][k]<<8)|slot;
            }
        }
        c->previous=0;
    }
    if (!f->progressive && f->n==3 && f->c[0].sx==1 && f->c[0].sy==1)
        return scan_444(f,r);
    if (!f->progressive && f->n==3 && f->c[0].sx==2) {
        if (!f->interval && f->c[0].sy==2) return scan_420(f,r);
        return scan_camera(f,r);
    }
    unsigned until=f->interval, restart=0;
    for (unsigned y=0;y<f->rows;y++) {
        for (unsigned x=0;x<f->cols;x++) {
            if (f->interval && !until) {
                if (!resume_scan(f,r,&restart)) return 0;
                until=f->interval;
            }
            if (until) --until;
            for (unsigned j=0;j<f->n;j++) {
                Component *c=f->c+j;
                unsigned stride=c->terms*c->terms;
                int16_t *row=c->blocks+(y*c->sy*c->width+x*c->sx)*stride;
                for (unsigned dy=0;dy<c->sy;dy++) {
                    for (unsigned dx=0;dx<c->sx;dx++) {
                        int16_t *v=row+(dy*c->width+dx)*stride;
                        if (ah) {
                            uint64_t bits=peek(r);
                            if (!r->count) return 0;
                            r->count--;
                            r->bits=bits<<1;
                            *v+=(int)((bits>>63)<<al);
                        } else {
                            if (!read_dc(r,c->dc,&c->previous)) return 0;
                            int dc=c->previous*(1<<al);
                            if (dc< -2048 || dc>2047) return 0;
                            *v=dc;
                            if (!f->progressive && !read_low(r,c,f->q[c->quant],v,c->terms)) return 0;
                        }
                    }
                }
            }
        }
    }
    return r->count<=7;
}


static int parse(Frame *f,const uint8_t *at,const uint8_t *end) {
    if (word(at)!=0xffd8) return 0;
    at+=2;
    unsigned scans=0,tables_read=0;
    for (unsigned chunks=0;chunks<4096 && at<end;chunks++) {
        if (*at!=255) return 0;
        while (at<end && *at==255) ++at;
        if (at==end) return 0;
        unsigned marker=*at++;
        if (marker==0xd9) return f->dc_bit==1;
        if (end-at<2) return 0;
        size_t n=word(at);
        if (n<2 || n>(size_t)(end-at)) return 0;
        const uint8_t *p=at+2;
        at+=n;
        n-=2;
        switch (marker) {
        case 0xc0: case 0xc2:
            f->progressive=marker==0xc2;
            if (!header(f,p,n)) return 0;
            break;
        case 0xdb:
            if (f->dc_bit || n%65) return 0;
            for (;p<at;p+=65) {
                if (*p>=4 || memchr(p+1,0,64)) return 0;
                memcpy(f->q[*p],p+1,64);
            }
            break;
        case 0xc4:
            while (p<at) {
                if (at-p<17 || ++tables_read>128) return 0;
                unsigned id=*p&15, ac=*p++>>4, count=0;
                for (unsigned i=0;i<16;i++) count+=p[i];
                if (id>3 || ac>1 || !count || count>256 || 16+count>at-p) return 0;
                if (ac) tables[ac][id].batch=skip_tables[id];
                if (!prepare(&tables[ac][id],p,16+count,ac && f->progressive?2:ac)) return 0;
                f->defined[ac]|=1u<<id;
                p+=16+count;
            }
            break;
        case 0xdd:
            if (n!=2) return 0;
            f->interval=word(p);
            break;
        case 0xda: {
            Reader r={.at=at,.end=end};
            if (++scans>128 || !scan(f,p,(unsigned)n,&r)) return 0;
            at=r.at;
            break;
        }
        case 0xee:
            if (n>=12 && !memcmp(p,"Adobe",5) && p[11]!=1) return 0;
            break;
        default:
            if (marker!=0xfe && (marker<0xe0 || marker>0xef)) return 0;
        }
    }
    return 0;
}

typedef struct { unsigned first, n; float *weights; } Tap;
// sinc(x) sinc(x/3), with a degree-six approximation on each unit interval.
static float kernel(float x) {
    x=fabsf(x);
    if (x<1) return (((((.01744016f*x-.63886992f)*x+1.59605963f)*x-.17680261f)*x-1.79551736f)*x-.00239456f)*x+1.00004271f;
    if (x<2) {
        x-=1;return (((((-.05299868f*x+.57015066f)*x-1.29462713f)*x+.47388502f)*x+1.12879793f)*x-.82514566f)*x-.00003260f;
    }
    if(x>=3) return 0;
    x-=2;return (((((.07738771f*x-.42700670f)*x+.71476434f)*x-.25291759f)*x-.31802506f)*x+.20576738f)*x+.00001696f;
}
// Row n is 1, then sqrt(2)*cos(pi*(n+0.5)*k/8) for k = 1..5.
static const float basis[8][6]={
    {1,1.387039845f,1.306562965f,1.175875602f,1,.785694958f},
    {1,1.175875602f,.5411961f,-.275899379f,-1,-1.387039845f},
    {1,.785694958f,-.5411961f,-1.387039845f,-1,.275899379f},
    {1,.275899379f,-1.306562965f,-.785694958f,1,1.175875602f},
    {1,-.275899379f,-1.306562965f,.785694958f,1,-1.175875602f},
    {1,-.785694958f,-.5411961f,1.387039845f,-1,-.275899379f},
    {1,-1.175875602f,.5411961f,.275899379f,-1,1.387039845f},
    {1,-1.387039845f,1.306562965f,-1.175875602f,1,-.785694958f}
};
// Project the normalized reconstruction kernel onto the low-frequency
// DCT basis. Subsampled components contribute to both adjacent pixels.
static void filter(Tap *t,float *w,unsigned in,unsigned out,unsigned sub,unsigned m) {
    float step=(float)in/out, inv=1.f/step;
    for (unsigned i=0;i<out;i++) {
        float mid=(i+.5f)*step-.5f;
        int first=(int)(mid-3*step+1);
        int last=(int)(mid+3*step);
        if(first<0) first=0;
        if(last>=(int)in) last=in-1;
        unsigned b0=(unsigned)(first>0?first-1:0)/(8*sub);
        unsigned b1=(unsigned)(last+(last+1<(int)in))/(8*sub);
        unsigned n=(b1-b0+1)*m;
        t[i]=(Tap){b0,n,w};
        memset(w,0,n*sizeof(float));
        float total=0;
        for(int p=first;p<=last;p++) {
            float a=kernel((p-mid)*inv);
            total+=a;
            unsigned sample=(unsigned)p/sub;
            unsigned slot=(sample/8-b0)*m;
            if (sub==2) {
                unsigned other=(unsigned)(p+((p&1)?1:(p>0?-1:0)))/2;
                if(other*2>=in) other=sample;
                unsigned extra=(other/8-b0)*m;
                for(unsigned k=0;k<m;k++) w[extra+k]+=.25f*a*basis[other&7][k];
                a*=.75f;
            }
            for(unsigned k=0;k<m;k++) w[slot+k]+=a*basis[sample&7][k];
        }
        if (m==1 && n>=2) {
            // Correct the low-frequency rolloff from averaging each block.
            float last_delta=0.f;
            for(unsigned k=1;k<n;k++) {
                float d=(w[k-1]-w[k])*(1.f/12.f);
                w[k-1]+=d-last_delta;
                last_delta=d;
            }
            w[n-1]-=last_delta;
        }
        float norm=1/total;
        for(unsigned k=0;k<n;k++) w[k]*=norm;
        w+=n;
    }
}

// Adjacent output pixels touch many of the same input blocks. Convert
// just one row for all of them. Alignment only needs to match float.
typedef float V4 __attribute__((vector_size(16),aligned(4)));
typedef int16_t S4 __attribute__((vector_size(8)));
FORCE_INLINE void convert_row(const int16_t *row,unsigned n,V4 *temp) {
    for(unsigned j=0;j<n;j++) {
        S4 a;
        memcpy(&a,row+4*j,sizeof(a));
        temp[j]=__builtin_convertvector(a,V4);
    }
}

typedef float V8 __attribute__((vector_size(32),aligned(4)));
typedef int16_t S8 __attribute__((vector_size(16)));
// A one- or two-term block leaves most of a vector empty. Pack independent
// scanlines into the same vector, repeating a valid line at the lower edge.
// Reduce in the same four groups for both the portable and AVX2 builds.
FORCE_INLINE void horizontal_small(Component *c,Tap *tap,float *buf,unsigned w,unsigned ny,
                                   unsigned m,float scale,V8 *temp) {
    const unsigned lines=8/m,stride=c->width*m*m;
    for (unsigned y=0;y<ny;y+=lines) {
        const int16_t *src[8];
        for (unsigned i=0;i<lines;i++) src[i]=c->blocks+stride*(y+i<ny?y+i:y);
        for (unsigned k=0;k<c->width*m;k++) {
            S8 p;
            for (unsigned i=0;i<lines;i++) {
                for (unsigned j=0;j<m;j++) p[i*m+j]=src[i][k*m+j];
            }
            temp[k]=__builtin_convertvector(p,V8);
        }
        for (unsigned x=0;x<w;x++) {
            Tap t=tap[x];
            const V8 *p=temp+t.first*m;
            unsigned k=0;
            V8 a0={0},a1={0},a2={0},a3={0};
            for (;k+4<=t.n;k+=4) {
                a0+=t.weights[k]*p[k];
                a1+=t.weights[k+1]*p[k+1];
                a2+=t.weights[k+2]*p[k+2];
                a3+=t.weights[k+3]*p[k+3];
            }
            V8 a=a0+a1+a2+a3;
            for(;k<t.n;k++) a+=t.weights[k]*p[k];
            a*=scale;
            for (unsigned i=0;i<8;i++) {
                if (y+i/m<ny) buf[(y*m+i)*w+x]=a[i];
            }
        }
    }
}

// One vector per horizontal frequency. Keep the four sums separate
// until the end to preserve the reduction order.
FORCE_INLINE void horizontal4(Component *c,Tap *tap,float *buf,unsigned w,unsigned ny,float scale,V4 *temp) {
    for(unsigned y=0;y<ny;y++) {
        const int16_t *row=c->blocks+c->width*y*16;
        convert_row(row,c->width*4,temp);
        for(unsigned x=0;x<w;x++) {
            Tap t=tap[x];
            V4 a0={0},a1={0},a2={0},a3={0};
            const V4 *p=temp+4*t.first;
            for(unsigned k=0;k<t.n;k+=4) {
                a0+=p[k+0]*t.weights[k+0];
                a1+=p[k+1]*t.weights[k+1];
                a2+=p[k+2]*t.weights[k+2];
                a3+=p[k+3]*t.weights[k+3];
            }
            V4 val=(a0+a1+a2+a3)*scale;
            for(unsigned i=0;i<4;i++) buf[(y*4+i)*w+x]=val[i];
        }
    }
}

// A pair of six-term columns fits in three vectors. The middle vector
// holds the last two values from one column and the first two of the next.
FORCE_INLINE void horizontal6(Component *c,Tap *tap,float *buf,unsigned w,unsigned ny,float scale,V4 *temp) {
    for(unsigned y=0;y<ny;y++) {
        const int16_t *row=c->blocks+c->width*y*36;
        convert_row(row,c->width*9,temp);
        for(unsigned x=0;x<w;x++) {
            Tap t=tap[x];
            V4 a={0},b={0},d={0};
            const V4 *p=temp+9*t.first;
            for(unsigned k=0;k<t.n;k+=2,p+=3) {
                float u=t.weights[k], v=t.weights[k+1];
                a+=p[0]*u;
                b+=p[1]*(V4){u,u,v,v};
                d+=p[2]*v;
            }
            buf[(y*6+0)*w+x]=(a[0]+b[2])*scale;
            buf[(y*6+1)*w+x]=(a[1]+b[3])*scale;
            buf[(y*6+2)*w+x]=(a[2]+d[0])*scale;
            buf[(y*6+3)*w+x]=(a[3]+d[1])*scale;
            buf[(y*6+4)*w+x]=(b[0]+d[2])*scale;
            buf[(y*6+5)*w+x]=(b[1]+d[3])*scale;
        }
    }
}

// Filter weights depend only on image geometry. Common aspect ratios recur
// across hundreds of tiles. Bound memory, and never wait for another reader.
typedef struct {
    atomic_uint access;
    unsigned key;
    Tap taps[384];
    float weight[6144];
} Geometry;
static Geometry kernels[64];
typedef struct { Geometry *slot; Tap *taps; } Axis;
static Axis get_axis(unsigned in,unsigned out,unsigned sub,unsigned m,Tap *local,float *scratch) {
    unsigned key=in|((out-1)<<16)|((sub-1)<<25)|(m<<26);
    unsigned index=((in*0x85ebca6bu)^(out*0xc2b2ae35u)^(sub*0x9e3779b9u)^(m*0x27d4eb2du))>>26;
    // Each tap spans at most 6*step/(8*sub)+3 blocks including the halo.
    unsigned blocks=(in+8*sub-1)/(8*sub);
    if ((6*blocks+3*out)*m<=6144) {
        Geometry *g=kernels+index;
        unsigned active=atomic_load_explicit(&g->access,memory_order_relaxed);
        if (active<0x80000000u && atomic_compare_exchange_strong_explicit(
                &g->access,&active,active+1,memory_order_acquire,memory_order_relaxed)) {
            if (g->key==key) return (Axis){g,g->taps};
            unsigned one=1;
            if (!active && atomic_compare_exchange_strong_explicit(
                    &g->access,&one,0x80000000u,memory_order_acquire,memory_order_relaxed)) {
                filter(g->taps,g->weight,in,out,sub,m);
                g->key=key;
                atomic_store_explicit(&g->access,1,memory_order_release);
                return (Axis){g,g->taps};
            }
            atomic_fetch_sub_explicit(&g->access,1,memory_order_release);
        }
    }
    filter(local,scratch,in,out,sub,m);
    return (Axis){NULL,local};
}
static void release_axis(Axis a) {
    if (a.slot) atomic_fetch_sub_explicit(&a.slot->access,1,memory_order_release);
}

FORCE_INLINE int resample(Frame *f,unsigned j,unsigned w,unsigned h,float *plane) {
    Component *c=f->c+j;
    unsigned dx=f->c[0].sx/c->sx,dy=f->c[0].sy/c->sy, m=c->terms;
    unsigned nx=(f->sw+dx*8-1)/(dx*8),ny=(f->sh+dy*8-1)/(dy*8);
    // Temporary vertical frequencies, scratch for either axis, and
    // converted coefficients for one group of rows including padding.
    size_t scratch=(w*ny+7*(nx+ny+w+h))*m;
    size_t extra=m>=4?c->width*m*m:8*c->width*m;
    float *buf=malloc((scratch+extra)*sizeof(float));
    if(!buf) return 0;
    Tap taps[384];
    float q=.125f*(m==1?f->q[c->quant][0]:1);
    Axis xaxis=get_axis(f->sw,w,dx,m,taps,buf+w*ny*m);
    if (m==1) horizontal_small(c,xaxis.taps,buf,w,ny,1,q,(V8*)(buf+scratch));
    if (m==2) horizontal_small(c,xaxis.taps,buf,w,ny,2,q,(V8*)(buf+scratch));
    if (m==4) horizontal4(c,xaxis.taps,buf,w,ny,q,(V4*)(buf+scratch));
    if (m==6) horizontal6(c,xaxis.taps,buf,w,ny,q,(V4*)(buf+scratch));
    release_axis(xaxis);
    Axis yaxis=get_axis(f->sh,h,dy,m,taps,buf+w*ny*m);
    for(unsigned y=0;y<h;y++) {
        float *row=plane+w*y;
        memset(row,0,w*sizeof(float));
        Tap t=yaxis.taps[y];
        for(unsigned k=0;k<t.n;k++) {
            const float *v=buf+w*(t.first*m+k);
            for(unsigned x=0;x<w;x++) row[x]+=t.weights[k]*v[x];
        }
    }
    release_axis(yaxis);
    free(buf);
    return 1;
}
static uint8_t clamp(float x) {return (uint8_t)(x>255?255:x<0?0:x);}
FORCE_INLINE int render_pixels(Frame *f,unsigned w,unsigned h,uint8_t *rgba) {
    unsigned area=w*h;
    float *p=calloc(3*area,sizeof(float));
    if(!p) return 0;
    for(unsigned j=0;j<f->n;j++) {
        if(!resample(f,j,w,h,p+j*area)) {
            free(p);
            return 0;
        }
    }
    for(unsigned i=0;i<area;i++) {
        float y=p[i]+128.5f, cb=p[i+area], cr=p[i+area*2];
        rgba[i*4]=clamp(y+1.402f*cr);
        rgba[i*4+1]=clamp(y-.344136f*cb-.714136f*cr);
        rgba[i*4+2]=clamp(y+1.772f*cb);
        rgba[i*4+3]=255;
    }
    free(p);
    return 1;
}
// Only vectorize reconstruction more widely. Keep the entropy reader
// shared, and keep the same math and reduction order for both paths.
#ifdef HAREPATH_USE_AVX2
__attribute__((target("avx2"), noinline))
static int render_wide(Frame *f,unsigned w,unsigned h,uint8_t *rgba) {
    return render_pixels(f,w,h,rgba);
}
#endif
static int render(Frame *f,unsigned w,unsigned h,uint8_t *rgba) {
#ifdef HAREPATH_USE_AVX2
    if (HAREPATH_USE_AVX2()) return render_wide(f,w,h,rgba);
#endif
    return render_pixels(f,w,h,rgba);
}

uint32_t harepath_jpeg_tile(const uint8_t *data,size_t len,uint32_t sw,uint32_t sh,
                        uint32_t w,uint32_t h,uint8_t *out,size_t cap) {
    if (!data || len<8 || len>24u*1024*1024 || !out || !w || !h ||
        !sw || !sh || sw>32768 || sh>32768 || (uint64_t)sw*sh>32000000 ||
        w>384 || h>384 || 5*w>2*sw || 5*h>2*sh || cap<4u*w*h) return 0;
    if (abs((int)(w*sh)-(int)(h*sw))>(int)(sw>sh?sw:sh)) return 0;
    Frame f={.sw=sw,.sh=sh,.w=w,.h=h};
    int ok=parse(&f,data,data+len);
    if (ok && f.progressive) for (unsigned i=0;i<f.n;i++) {
        Component *c=f.c+i;
        if (c->terms>1) for (unsigned j=0;j<c->width*c->height;j++) {
            int16_t *p=c->blocks+j*c->terms*c->terms;
            int value=*p*f.q[c->quant][0];
            if (value<INT16_MIN || value>INT16_MAX) {ok=0;break;}
            *p=(int16_t)value;
        }
    }
    if (ok) ok=render(&f,w,h,out);
    free(f.storage);
    return ok;
}
