#include "core.h"
#include <string.h>
#include <windows.h>

typedef struct MemoryCall {
        u64 function;
        u64 ints[4];
        u64 floats[4];
        const u64 *stack;
        u64 stack_count;
        u64 xmm0;
} MemoryCall;

u64 memory_call_thunk(MemoryCall *call);

_Static_assert(offsetof(MemoryCall, ints) == 8 && offsetof(MemoryCall, floats) == 40 && offsetof(MemoryCall, stack) == 72 && offsetof(MemoryCall, stack_count) == 80 && offsetof(MemoryCall, xmm0) == 88, "the call thunk reads these offsets");

static bool memory_span(uintptr_t at, size_t size, bool writing)
{
        while (size) {
                MEMORY_BASIC_INFORMATION info;
                if (!VirtualQuery((const void *)at, &info, sizeof info) || info.State != MEM_COMMIT || (info.Protect & (PAGE_NOACCESS | PAGE_GUARD))) {
                        return false;
                }
                if (!writing && !(info.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY))) {
                        return false;
                }
                uintptr_t end = (uintptr_t)info.BaseAddress + info.RegionSize;
                size_t here = end - at < size ? end - at : size;
                at += here;
                size -= here;
        }
        return true;
}

u32 memory_read(u64 address, void *out, u32 size)
{
        if (!address || address + size < address || !memory_span((uintptr_t)address, size, false)) {
                return 0;
        }
        __try {
                memcpy(out, (const void *)(uintptr_t)address, size);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
                return 0;
        }
        return size;
}

u32 memory_write(u64 address, const void *data, u32 size)
{
        if (!address || address + size < address || !memory_span((uintptr_t)address, size, true)) {
                return 0;
        }
        uintptr_t at = (uintptr_t)address;
        const u8 *from = data;
        u32 written = 0;
        while (written < size) {
                MEMORY_BASIC_INFORMATION info;
                if (!VirtualQuery((const void *)at, &info, sizeof info)) {
                        return written;
                }
                uintptr_t region_end = (uintptr_t)info.BaseAddress + info.RegionSize;
                u32 here = region_end - at < size - written ? (u32)(region_end - at) : size - written;
                bool code = info.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY);
                bool writable = info.Protect & (PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY);
                DWORD old = 0;
                if (!writable && !VirtualProtect((void *)at, here, code ? PAGE_EXECUTE_READWRITE : PAGE_READWRITE, &old)) {
                        return written;
                }
                bool copied = true;
                __try {
                        memcpy((void *)at, from + written, here);
                } __except (EXCEPTION_EXECUTE_HANDLER) {
                        copied = false;
                }
                if (!writable) {
                        DWORD back = 0;
                        VirtualProtect((void *)at, here, old, &back);
                }
                if (code) {
                        FlushInstructionCache(GetCurrentProcess(), (const void *)at, here);
                }
                if (!copied) {
                        return written;
                }
                written += here;
                at += here;
        }
        return written;
}

static bool memory_pattern(const char *text, u32 length, u8 *bytes, u8 *mask, u32 *count)
{
        *count = 0;
        u32 i = 0;
        while (i < length) {
                if (text[i] == ' ') {
                        i++;
                        continue;
                }
                if (*count == 256) {
                        return false;
                }
                if (text[i] == '?') {
                        bytes[*count] = 0;
                        mask[(*count)++] = 0;
                        i += i + 1 < length && text[i + 1] == '?' ? 2 : 1;
                        continue;
                }
                if (i + 1 >= length) {
                        return false;
                }
                u8 value = 0;
                for (u32 k = 0; k < 2; k++) {
                        char c = text[i + k];
                        u8 digit = c >= '0' && c <= '9' ? (u8)(c - '0') : c >= 'a' && c <= 'f' ? (u8)(c - 'a' + 10) : c >= 'A' && c <= 'F' ? (u8)(c - 'A' + 10) : 0xFF;
                        if (digit == 0xFF) {
                                return false;
                        }
                        value = (u8)(value << 4 | digit);
                }
                bytes[*count] = value;
                mask[(*count)++] = 1;
                i += 2;
        }
        return *count > 0;
}

u64 memory_find(const char *text, u32 length, u32 index, u64 from, u64 size, const char **why)
{
        u8 bytes[256];
        u8 mask[256];
        u32 count = 0;
        if (!memory_pattern(text, length, bytes, mask, &count)) {
                *why = "the pattern takes hex bytes and ? or ?? for any byte, up to 256 of them";
                return 0;
        }
        if (!from && !size && !natives_game(&from, &size)) {
                *why = "the game image wasn't found";
                return 0;
        }
        u32 anchor = 0;
        while (anchor < count && !mask[anchor]) {
                anchor++;
        }
        u32 found = 0;
        uintptr_t at = (uintptr_t)from;
        uintptr_t end = (uintptr_t)(from + size);
        while (at < end) {
                MEMORY_BASIC_INFORMATION info;
                if (!VirtualQuery((const void *)at, &info, sizeof info)) {
                        break;
                }
                uintptr_t region_end = (uintptr_t)info.BaseAddress + info.RegionSize;
                uintptr_t stop = region_end < end ? region_end : end;
                bool readable = info.State == MEM_COMMIT && !(info.Protect & (PAGE_NOACCESS | PAGE_GUARD)) && (info.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY));
                if (readable && stop - at >= count) {
                        __try {
                                const u8 *scan = (const u8 *)at;
                                const u8 *last = (const u8 *)stop - count;
                                while (scan <= last) {
                                        if (anchor < count) {
                                                const u8 *hit = memchr(scan + anchor, bytes[anchor], (size_t)(last - scan) + 1);
                                                if (!hit) {
                                                        break;
                                                }
                                                scan = hit - anchor;
                                        }
                                        u32 k = 0;
                                        while (k < count && (!mask[k] || scan[k] == bytes[k])) {
                                                k++;
                                        }
                                        if (k == count && found++ == index) {
                                                return (u64)(uintptr_t)scan;
                                        }
                                        scan++;
                                }
                        } __except (EXCEPTION_EXECUTE_HANDLER) {
                        }
                }
                at = stop;
        }
        *why = found ? "the pattern matches fewer times than that index" : "the pattern matches nowhere";
        return 0;
}

s32 memory_call(u64 address, const u64 *args, u32 count, u32 xmm_mask, u64 *rax, u64 *xmm0)
{
        if (count > 16 || !memory_span((uintptr_t)address, 1, false)) {
                return 0;
        }
        MemoryCall call = { .function = address };
        for (u32 i = 0; i < count && i < 4; i++) {
                if (xmm_mask >> i & 1) {
                        call.floats[i] = args[i];
                } else {
                        call.ints[i] = args[i];
                }
        }
        call.stack = count > 4 ? args + 4 : args;
        call.stack_count = count > 4 ? count - 4 : 0;
        __try {
                *rax = memory_call_thunk(&call);
                *xmm0 = call.xmm0;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
                return -3;
        }
        return 1;
}
