#pragma once
#include <cstdio>
#include <cstring>
#include <string>
#include <cstdint>
#ifdef _WIN32
#include <io.h>
#define strncasecmp _strnicmp
#define unlink _unlink
#endif
#define MF_Log(...) std::fprintf(stderr, __VA_ARGS__)
#define MF_GetModname() "."
