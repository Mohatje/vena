// Time the same DXGI enumeration policy and D3D12 device creation independently
// of the Blood renderer. Pass "warp" for software. Output columns are vendor ID,
// enumeration time, device creation time and their total in milliseconds.
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <initguid.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>

static LARGE_INTEGER freq;
static double now(void) {
    LARGE_INTEGER tick;
    QueryPerformanceCounter(&tick);
    return 1000.0*tick.QuadPart/freq.QuadPart;
}
int main(int argc, char **argv){
    (void)argv; QueryPerformanceFrequency(&freq);
    IDXGIFactory6 *factory=NULL;
    IDXGIAdapter1 *a=NULL;
    ID3D12Device *dev=NULL;
    double begin=now();
    HRESULT hr=CreateDXGIFactory2(0,&IID_IDXGIFactory6,(void**)&factory);
    assert(SUCCEEDED(hr)&&factory);
    if(argc>1) hr=IDXGIFactory6_EnumWarpAdapter(factory,&IID_IDXGIAdapter1,(void**)&a);
    else hr=IDXGIFactory6_EnumAdapterByGpuPreference(factory,0,DXGI_GPU_PREFERENCE_MINIMUM_POWER,&IID_IDXGIAdapter1,(void**)&a);
    assert(SUCCEEDED(hr)&&a);
    DXGI_ADAPTER_DESC1 desc={0};
    hr=IDXGIAdapter1_GetDesc1(a,&desc);
    assert(SUCCEEDED(hr));
    double init=now();
    hr=D3D12CreateDevice((IUnknown*)a,D3D_FEATURE_LEVEL_11_0,&IID_ID3D12Device,(void**)&dev);
    assert(SUCCEEDED(hr)&&dev);
    double end=now();
    printf("%u,%.3f,%.3f,%.3f\n",desc.VendorId,init-begin,end-init,end-begin);
    ID3D12Device_Release(dev);
    IDXGIAdapter1_Release(a);
    IDXGIFactory6_Release(factory);
    return 0;
}
