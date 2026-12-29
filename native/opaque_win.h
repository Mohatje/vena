// Solid opaque fills with pixel-aligned edges cover exactly the same samples
// as an RTV rectangle clear. Leave shadow, antialiasing and blending to the
// original shader. Draws and clears stay in the original stacking order.
// Input channels and bitmap sizes are finite, non-negative binary16 values.
static float harepath_linear(uint16_t h) {
    if (h<1024) return h*(1.0f/16777216.0f);
    uint32_t v=((uint32_t)h<<13)+(112u<<23);
    float f;
    memcpy(&f,&v,4);
    return f;
}
static bool harepath_opaque_rect(UiGpu *g,const QuadInst *q,uint32_t nc,D3D12_RECT *r,float fill[4]) {
    // Small fills also pay for themselves on the software adapter.
    if(q->kind!=0 || q->rect[2]*q->rect[3]<(g->shared->is_warp ? 80.0f : 4096.0f)) return false;
    uint16_t color[4];uint64_t radii,shadow,border;
    memcpy(color,&q->fill,8);memcpy(&radii,&q->radii,8);memcpy(&shadow,&q->shadow,8);memcpy(&border,&q->border,8);
    if (radii || shadow || color[3]!=15360 || color[0]>15360 || color[1]>15360 || color[2]>15360) return false;
    if (border) {
        uint16_t edge[4];
        memcpy(edge,&q->second_ink,8);
        if (border!=15360 || edge[3]!=15360 || edge[0]>15360 || edge[1]>15360 || edge[2]>15360 ||
            g->scale<1.0f || g->scale>4.0f || g->scale!=floorf(g->scale)) return false;
    }
    blood_f32x4 clip=q->clip;
    if(q->flags&32u) {
        uint32_t i=q->flags>>16;
        if(i>=nc) return false;
        const ClipRect *c=&g->clips[i];
        if(c->radii[0] || c->radii[1] || c->radii[2] || c->radii[3])return false;
        clip=c->rect;
    }
    for (unsigned i=0;i<4;i++)
        if (!isfinite(q->rect[i]) || !isfinite(clip[i])) return false;
    float l=q->rect[0],t=q->rect[1],x=l+q->rect[2],y=t+q->rect[3];
    if(clip[0] || clip[1] || clip[2] || clip[3]){
        if (clip[2]<=0 || clip[3]<=0 || clip[2]>=1.e9f || clip[3]>=1.e9f)return false;
        l=fmaxf(l,clip[0]); t=fmaxf(t,clip[1]);
        x=fminf(x,clip[0]+clip[2]); y=fminf(y,clip[1]+clip[3]);
    }
    float scale=g->scale;
    if (!isfinite(scale) || scale<=0) return false;
    l=fmaxf(l*scale,0); t=fmaxf(t*scale,0); x=fminf(x*scale,(float)g->px_w); y=fminf(y*scale,(float)g->px_h);
    if(l>=x || t>=y || l!=(float)(int)l || t!=(float)(int)t || x!=(float)(int)x || y!=(float)(int)y)return false;
    if (border && (l!=q->rect[0]*scale || t!=q->rect[1]*scale ||
        x!=(q->rect[0]+q->rect[2])*scale || y!=(q->rect[1]+q->rect[3])*scale ||
        x-l<=2*scale || y-t<=2*scale))return false;
    *r=(D3D12_RECT){(LONG)l,(LONG)t,(LONG)x,(LONG)y};
    for(int k=0;k<4;k++)fill[k]=harepath_linear(color[k]);
    return true;
}
static bool harepath_border(const QuadInst *q) {
    uint16_t width;
    memcpy(&width,&q->border,2);
    return width!=0;
}
static bool harepath_screen(UiGpu *g,D3D12_RECT r) {
    return r.left==0 && r.top==0 && r.right==(LONG)g->px_w && r.bottom==(LONG)g->px_h;
}
static bool harepath_full_clear(UiGpu *g,unsigned count,unsigned clips) {
    D3D12_RECT r;
    float fill[4];
    return count && ui_draw_band(g->quads[0].flags)==0 && !harepath_border(&g->quads[0]) &&
        harepath_opaque_rect(g,&g->quads[0],clips,&r,fill) && harepath_screen(g,r);
}
static void harepath_clear_rect(UiGpu *g,ID3D12GraphicsCommandList *cmd,const QuadInst *q,D3D12_RECT r,float fill[4]) {
    if (harepath_border(q)) {
        uint16_t edge[4];
        float ink[4];
        memcpy(edge,&q->second_ink,8);
        for(int k=0;k<4;k++) ink[k]=harepath_linear(edge[k]);
        LONG s=(LONG)g->scale;
        D3D12_RECT inner={r.left+s,r.top+s,r.right-s,r.bottom-s};
        D3D12_RECT bars[4]={
            {r.left,r.top,r.right,inner.top},{r.left,inner.bottom,r.right,r.bottom},
            {r.left,inner.top,inner.left,inner.bottom},{inner.right,inner.top,r.right,inner.bottom}
        };
        ID3D12GraphicsCommandList_ClearRenderTargetView(cmd,g->harepath_target,ink,4,bars);
        r=inner;
    }
    if (harepath_screen(g,r)) ID3D12GraphicsCommandList_ClearRenderTargetView(cmd,g->harepath_target,fill,0,NULL);
    else ID3D12GraphicsCommandList_ClearRenderTargetView(cmd,g->harepath_target,fill,1,&r);
}

// WARP shades glyph by glyph. When every sample is inside an unrounded
// clip, the shader would multiply by one. Keep the two polarity bits,
// and leave all feathered, fractional-edge or partly clipped runs alone.
static void harepath_glyph_clips(UiGpu *g, uint32_t count, uint32_t clips) {
    if (clips>0xffffu || !clips) return;
    const float scale=g->scale;
    for (uint32_t i=0;i<count;i++) {
        GlyphInst *ink=&g->glyphs[i];
        uint32_t index=ink->clip_ix & 0xffffu;
        if (index>=clips || (ink->clip_ix & 0x3fff0000u)) continue;
        const ClipRect *c=&g->clips[index];
        if (c->radii[0] || c->radii[1] || c->radii[2] || c->radii[3] ||
            !(c->rect[2]>0 && c->rect[2]<1.e9f && c->rect[3]>0 && c->rect[3]<1.e9f)) continue;
        // Match glyph_vs. The extra sample on a fractional origin is
        // inside the ceil, and the glyph bitmap sizes are binary16.
        uint16_t span[2];
        memcpy(span,&ink->size,4);
        float x=ink->pos[0], y=ink->pos[1];
        if (floorf(x)>=c->rect[0]*scale && floorf(y)>=c->rect[1]*scale &&
            ceilf(x)+harepath_linear(span[0])<=(c->rect[0]+c->rect[2])*scale &&
            ceilf(y)+harepath_linear(span[1])<=(c->rect[1]+c->rect[3])*scale)
            ink->clip_ix|=0xffffu;
    }
}
