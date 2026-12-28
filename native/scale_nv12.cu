// Same four luma samples and two chroma samples as planar(), so returning
// a finished thumbnail from the GPU doesn't change any pixel rounding.
using byte = unsigned char;
#include "video_color.h"
extern "C" __attribute__((global)) void harepath_sample(const byte *y, const byte *uv, unsigned *out,
    unsigned sy, unsigned suv, unsigned width, unsigned height, unsigned w, unsigned h, unsigned hd, unsigned full) {
    unsigned x=__nvvm_read_ptx_sreg_ctaid_x()*32+__nvvm_read_ptx_sreg_tid_x();
    unsigned row=__nvvm_read_ptx_sreg_ctaid_y()*4+__nvvm_read_ptx_sreg_tid_y();
    if (x>=w || row>=h) return;
    unsigned a=(4*x+1)*width/(4*w),b=(4*x+3)*width/(4*w);
    unsigned ay=(4*row+1)*height/(4*h),by=(4*row+3)*height/(4*h);
    unsigned i=ay*sy,j=by*sy;
    int l=(y[i+a]+y[i+b]+y[j+a]+y[j+b]+2)/4;
    unsigned p=(ay/2)*suv+(a&~1u),q=(by/2)*suv+(b&~1u);
    int u=(uv[p]+uv[q]+1)/2-128,v=(uv[p+1]+uv[q+1]+1)/2-128;
    out[row*w+x]=v_rgba(l,u,v,hd,full);
}
