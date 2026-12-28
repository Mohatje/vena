// Color conversion for both the Windows FFmpeg adapter and its optional
// GPU sampler. RGBA in little-endian order, with the same integer rounding.
#ifdef __CUDA__
#define HAREPATH_INLINE static inline __attribute__((device))
#else
#define HAREPATH_INLINE static inline
#endif
HAREPATH_INLINE unsigned v_byte(int a) {
    return a<0?0:a>255?255:(unsigned)a;
}
HAREPATH_INLINE unsigned v_rgba(int l,int u,int v,int hd,int full) {
    int t=full ? l*256:(l-16)*298;
    if (full) {u=u*224/255;v=v*224/255;}
    unsigned r=v_byte((t+(hd?459:409)*v+128)>>8);
    unsigned g=v_byte((t-(hd?55:100)*u-(hd?136:208)*v+128)>>8);
    unsigned b=v_byte((t+(hd?541:516)*u+128)>>8);
    return 0xff000000u|(b<<16)|(g<<8)|r;
}
#undef HAREPATH_INLINE
