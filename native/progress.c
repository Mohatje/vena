#include "bridge.h"
#include <stdatomic.h>

// One writer handles file changes. These counters are sampled by the UI and
// by the OS file-copy callback without borrowing the application state.
static _Atomic uint64_t completed, bytes, total;
static _Atomic uint32_t cancel;

void vena_start(void) { cancel=0; bytes=0; total=0; completed=0; }
void vena_cancel(void) { cancel=1; }
uint32_t vena_stopped(void) { return cancel; }
void vena_checkpoint(uint64_t items) { completed=items; bytes=0; total=0; }
void transfer_bytes(uint64_t current,uint64_t size) { total=size; bytes=current; }
uint64_t vena_progress(uint32_t key) { return key==0 ? completed : key==1 ? bytes : total; }
