#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>

// ABI mirrored by src/platform.blood. Strings crossing the boundary are counted UTF-8.
typedef struct {
    uint64_t bytes, stamp;
    uint32_t flags, error;
} HarepathFileInfo;
_Static_assert(sizeof(HarepathFileInfo)==24, "HarepathFileInfo layout");
typedef struct { uint64_t total, available; } HarepathSpace;
enum { VF_DIR=1, VF_HIDDEN=2, VF_LINK=4, VF_OFFLINE=8,
       VF_READONLY=16, VF_SYSTEM=32, VF_ARCHIVE=64, VF_COMPRESSED=128 };
enum { VP_HOME=0, VP_DESKTOP, VP_DOWNLOADS, VP_DOCUMENTS, VP_PICTURES, VP_MUSIC,
       VP_VIDEOS, VP_CONFIG, VP_CWD, VP_ABSOLUTE, VP_ERROR, VP_ENV };

typedef struct {
    uint64_t volume, serial, created, modified, bytes;
    uint32_t flags, error;
} FileStatus;
_Static_assert(sizeof(FileStatus)==48, "FileStatus layout");
void transfer_bytes(uint64_t current,uint64_t size);
uint32_t harepath_stopped(void);
