#pragma once
#include "bridge.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>
#include <limits.h>
#include <time.h>

char *posix_path(const uint8_t *,size_t);
size_t emit_string(const char *,uint8_t *,size_t);
uint32_t rename_exclusive(const char *,const char *);
