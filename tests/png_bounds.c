// Exercise decoder bounds with exactly allocated streams under ASan and
// UBSan. The generated inputs include rows split across window boundaries.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern uint32_t harepath_png_tile(const uint8_t *,size_t,uint32_t,uint32_t,uint32_t,
                              uint32_t,uint32_t,uint8_t *,size_t);

int main(int argc,char **argv) {
    if (argc!=2) return 1;
    FILE *f=NULL;
#ifdef _WIN32
    if (fopen_s(&f,argv[1],"rb")!=0) return 1;
#else
    f=fopen(argv[1],"rb");
    if (!f) return 1;
#endif
    unsigned tested=0;
    uint32_t dims[6];
    while (fread(dims,1,sizeof dims,f)==sizeof dims) {
        size_t n=dims[0];
        if (!n || n>4*1024*1024 || !dims[4] || !dims[5] || dims[4]>384 || dims[5]>384) return 2;
        size_t cap=dims[4]*dims[5]*4;
        uint8_t *bytes=malloc(n),*pixels=malloc(cap);
        if (!bytes || !pixels || fread(bytes,1,n,f)!=n) return 3;
        if (!harepath_png_tile(bytes,n,dims[1],dims[2],dims[3],dims[4],dims[5],pixels,cap)) return 4;
        size_t cut[]={1,7,8,15,n/3,n/2,n-2,n-1};
        for (size_t j=0;j<sizeof cut/sizeof *cut;j++) {
            size_t k=cut[j];
            if (k>=n) continue;
            uint8_t *shorter=malloc(k);
            if (!shorter) return 5;
            memcpy(shorter,bytes,k);
            if (harepath_png_tile(shorter,k,dims[1],dims[2],dims[3],dims[4],dims[5],pixels,cap)) return 6;
            free(shorter);
        }
        // Some valid streams have unused bits. The decoder may accept
        // changes to padding, but every read and write must stay in bounds.
        for (size_t j=2;j<n-4;j+=1+n/80) {
            uint8_t mask=(uint8_t)(1u<<(j%8));
            bytes[j]^=mask;
            harepath_png_tile(bytes,n,dims[1],dims[2],dims[3],dims[4],dims[5],pixels,cap);
            bytes[j]^=mask;
        }
        free(pixels);
        free(bytes);
        tested++;
    }
    fclose(f);
    printf("Sanitizers checked truncation and mutations of %u PNG streams.\n",tested);
    return tested?0:7;
}
