#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <knownfolders.h>
#include <stdint.h>
#include <stdio.h>
#include "bridge.h"

wchar_t *wide(const uint8_t *s, size_t n);
size_t utf8(const wchar_t *w, uint8_t *dst, size_t cap);
wchar_t *absolute_path(const uint8_t *s, size_t n);
wchar_t *extended(const uint8_t *s, size_t n, size_t spare);
DWORD win_hresult(HRESULT hr);
int video_frame(const wchar_t *path,UINT32 edge,uint8_t *out,HarepathFileInfo *meta);
void video_close(void);
void harepath_close_media(void);
void clear_files(void);
void harepath_identify(const uint8_t *s,size_t n,FileStatus *status);
int accept_drop(HGLOBAL mem,int move);
