#include "bridge.h"
#include <stdatomic.h>

#ifndef __linux__
void vena_space(const uint8_t *path,size_t n,uint64_t id,VenaSpace *out) {
    (void)path;(void)n;(void)id;
    *out=(VenaSpace){0};
}
#endif

// One writer handles file changes. These counters are sampled by the UI and
// by the OS file-copy callback without borrowing the application state.
static _Atomic uint64_t completed, bytes, total;
static _Atomic uint32_t cancel, files_only;

void vena_start(void) { cancel=0; files_only=0; bytes=0; total=0; completed=0; }
// Parallel copies report completed files. A pair of byte counters from
// different simultaneous callbacks would not describe any one file.
void vena_file_progress(uint32_t value) { files_only=value; if (value) { total=0; bytes=0; } }
void vena_cancel(void) { cancel=1; }
uint32_t vena_stopped(void) { return cancel; }
void vena_checkpoint(uint64_t items) { completed=items; bytes=0; total=0; }
void transfer_bytes(uint64_t current,uint64_t size) { if (!files_only) { total=size; bytes=current; } }
uint64_t vena_progress(uint32_t key) { return key==0 ? completed : files_only ? 0 : key==1 ? bytes : total; }
