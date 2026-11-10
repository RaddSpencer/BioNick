// The small part of the Asura host's kernel.h that its ported modules (kstring.cpp) need, on top of this host.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "ppc_config.h"
#include "ppc_context.h"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

extern uint8_t* g_base;                  // guest address 0 in host memory (main.cpp)
extern bool g_logging;
#define LOG(...) do { if (g_logging) fprintf(stderr, __VA_ARGS__); } while (0)

inline uint8_t*  gp(uint32_t a) { return g_base + a; }
inline uint32_t  rd32(uint32_t a) { return _byteswap_ulong(*(uint32_t*)(g_base + a)); }
inline uint16_t  rd16(uint32_t a) { return _byteswap_ushort(*(uint16_t*)(g_base + a)); }
inline uint64_t  rd64(uint32_t a) { return _byteswap_uint64(*(uint64_t*)(g_base + a)); }
inline void      wr32(uint32_t a, uint32_t v) { *(uint32_t*)(g_base + a) = _byteswap_ulong(v); }
inline void      wr16(uint32_t a, uint16_t v) { *(uint16_t*)(g_base + a) = _byteswap_ushort(v); }
inline void      wr64(uint32_t a, uint64_t v) { *(uint64_t*)(g_base + a) = _byteswap_uint64(v); }
inline std::string guest_cstr(uint32_t a, size_t max = 1024) { std::string s; for (size_t i = 0; i < max && g_base[a + i]; i++) s += (char)g_base[a + i]; return s; }

using ImportFn = void (*)(PPCContext&, uint8_t*);
void register_import(const char* name, ImportFn fn);   // imports.cpp
uint32_t pool_alloc_public(uint32_t size);              // imports.cpp: kernel pool (ExAllocatePool)
inline uint32_t vm_alloc(uint32_t size) { return pool_alloc_public(size); }

constexpr uint32_t STATUS_SUCCESS = 0, STATUS_BUFFER_OVERFLOW = 0x80000005, STATUS_NO_MORE_FILES = 0x80000006;
constexpr uint32_t STATUS_NO_SUCH_FILE = 0xC000000F, STATUS_OBJECT_NAME_NOT_FOUND = 0xC0000034, STATUS_OBJECT_PATH_NOT_FOUND = 0xC000003A;
constexpr uint32_t STATUS_INVALID_HANDLE = 0xC0000008, STATUS_END_OF_FILE = 0xC0000011, STATUS_ACCESS_DENIED = 0xC0000022;
constexpr uint32_t STATUS_OBJECT_NAME_COLLISION = 0xC0000035, STATUS_NO_MEMORY = 0xC0000017, STATUS_INVALID_PARAMETER = 0xC000000D;
constexpr uint32_t STATUS_BUFFER_TOO_SMALL = 0xC0000023, STATUS_NOT_IMPLEMENTED = 0xC0000002, STATUS_TIMEOUT = 0x102;
