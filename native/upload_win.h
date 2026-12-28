// Same-size replacements keep the resource and its existing SRV. Queue the
// copy after the previous draw and before the next, reusing a bounded set
// of upload resources. No descriptor visible to an earlier draw changes.
typedef struct {
    ID3D12CommandAllocator *allocator;
    ID3D12GraphicsCommandList *commands;
    ID3D12Resource *stage;
    uint8_t *mapped;
    uint64_t after, capacity;
} HarepathUpload;

struct HarepathTransfers {
    HarepathUpload ring[RING_COUNT];
    uint32_t next;
};

static void harepath_drop_upload(HarepathUpload *slot) {
    if (slot->stage && slot->mapped) ID3D12Resource_Unmap(slot->stage,0,NULL);
    COM_RELEASE(slot->stage);
    COM_RELEASE(slot->commands);
    COM_RELEASE(slot->allocator);
    *slot=(HarepathUpload){0};
}

static void harepath_drop_transfers(UiGpu *g) {
    if (!g->transfers) return;
    for (unsigned i=0; i<RING_COUNT; i++) harepath_drop_upload(&g->transfers->ring[i]);
    free(g->transfers);
    g->transfers=NULL;
}

static bool harepath_update_image(UiGpu *g,ID3D12Resource *tex,const uint8_t *rgba,uint32_t w,uint32_t h) {
    const uint32_t row=w*4;
    const uint32_t pitch=(uint32_t)align_up(row,D3D12_TEXTURE_DATA_PITCH_ALIGNMENT);
    const uint64_t bytes=(uint64_t)pitch*h;
    if (bytes>8*1024*1024 || !g->shared || g->device_lost || !g->fence ||
        g->dev_gen!=g->shared->generation) return false;
    ID3D12Device *dev=g->shared->device;
    if (!g->transfers) {
        g->transfers=calloc(1,sizeof *g->transfers);
        if (!g->transfers) return false;
    }
    HarepathUpload *slot=&g->transfers->ring[(g->transfers->next++)%RING_COUNT];
    wait_fence_value(g,slot->after);
    uint64_t done=ID3D12Fence_GetCompletedValue(g->fence);
    if (done==UINT64_MAX || done<slot->after) return false;
    if (slot->capacity<bytes) {
        harepath_drop_upload(slot);
        slot->capacity=align_up(bytes,65536);
        slot->stage=create_buffer(dev,D3D12_HEAP_TYPE_UPLOAD,slot->capacity,
                                  D3D12_RESOURCE_STATE_GENERIC_READ);
        D3D12_RANGE empty={0,0};
        if (!slot->stage || FAILED(ID3D12Resource_Map(slot->stage,0,&empty,(void**)&slot->mapped)) ||
            !slot->mapped || FAILED(ID3D12Device_CreateCommandAllocator(dev,D3D12_COMMAND_LIST_TYPE_DIRECT,
                &IID_ID3D12CommandAllocator,(void**)&slot->allocator)) ||
            FAILED(ID3D12Device_CreateCommandList(dev,0,D3D12_COMMAND_LIST_TYPE_DIRECT,slot->allocator,
                NULL,&IID_ID3D12GraphicsCommandList,(void**)&slot->commands))) {
            harepath_drop_upload(slot);
            return false;
        }
    } else if (FAILED(ID3D12CommandAllocator_Reset(slot->allocator)) ||
               FAILED(ID3D12GraphicsCommandList_Reset(slot->commands,slot->allocator,NULL))) {
        harepath_drop_upload(slot);
        return false;
    }
    if (pitch==row) memcpy(slot->mapped,rgba,(size_t)bytes);
    else for (uint32_t i=0;i<h;i++) memcpy(slot->mapped+(size_t)pitch*i,rgba+(size_t)row*i,row);
    const D3D12_TEXTURE_COPY_LOCATION dst={
        .pResource=tex,.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX,.SubresourceIndex=0
    };
    const D3D12_TEXTURE_COPY_LOCATION src={
        .pResource=slot->stage,.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT,
        .PlacedFootprint={.Offset=0,.Footprint={
            .Format=DXGI_FORMAT_R8G8B8A8_UNORM_SRGB,.Width=w,.Height=h,.Depth=1,.RowPitch=pitch
        }}
    };
    ID3D12GraphicsCommandList *cmd=slot->commands;
    barrier_transition(cmd,tex,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST);
    ID3D12GraphicsCommandList_CopyTextureRegion(cmd,&dst,0,0,0,&src,NULL);
    barrier_transition(cmd,tex,D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    if (FAILED(ID3D12GraphicsCommandList_Close(cmd))) {
        harepath_drop_upload(slot);
        return false;
    }
    ID3D12CommandList *batch[]={(ID3D12CommandList*)cmd};
    ID3D12CommandQueue_ExecuteCommandLists(g->shared->queue,1,batch);
    slot->after=++g->fence_next;
    if (FAILED(ID3D12CommandQueue_Signal(g->shared->queue,g->fence,slot->after)))
        g->device_lost=true;
    return true;
}
