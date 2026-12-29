#include "core.h"
#include <intrin.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <tlhelp32.h>

typedef struct NativeContext {
        u64 *args;
        u64 *results;
        s32 count;
        u32 kind;
} NativeContext;

typedef struct NativeThreadRow {
        u32 id;
        u32 word;
        u8 *thread;
} NativeThreadRow;

typedef struct NativeHolder {
        void *field_0x0;
        u8 *thread;
} NativeHolder;

typedef void (*NativeHandler)(NativeContext *context);
typedef bool (*NativeThreadActive)(const u8 *thread);
typedef void (*NativeUnlock)(uintptr_t lock);

typedef struct NativeTaskKind {
        u32 local;
        u64 hash;
        bool boxed;
} NativeTaskKind;

typedef struct NativeAsync {
        u64 hash;
        u8 cells;
        u8 kind;
} NativeAsync;

typedef struct NativeTask {
        Resource *owner;
        u8 *heap;
        u32 handle;
        u32 source;
        u32 generation;
        s32 status;
        u32 size;
        bool used;
        u8 kind;
        u8 result[256];
} NativeTask;

typedef struct NativeCheck {
        u32 rva;
        u32 size;
        const u8 *bytes;
} NativeCheck;

typedef struct NativeDepth {
        u32 *native;
        u32 *managed;
        u32 native_was;
        u32 managed_was;
} NativeDepth;

_Static_assert(sizeof(NativeContext) == 0x18 && sizeof(NativeThreadRow) == 0x10 && offsetof(NativeHolder, thread) == 0x8, "the native call context, thread rows and thread holder match the game layouts");

static u64 natives_hashes[0x4000];
static uintptr_t natives_handlers[0x4000];
static bool natives_off[0x4000];
static size_t natives_count;
static uintptr_t natives_base;
static bool natives_globals_known;
static bool natives_frame_known;
static bool natives_own_known;
static u8 *natives_own;
static u8 *natives_own_spare;
static u32 natives_own_tried;
static bool natives_own_warned;
static u32 natives_tls_index = UINT32_MAX;
static bool natives_tasks_known;
static _Thread_local u32 natives_inside;
static bool natives_depth_known;
static bool natives_scripts_known;
static u32 natives_image_size;
static NativeTask natives_tasks[1024];
static bool natives_kinds_warned[15];
static u8 *natives_program;
static u32 natives_program_hooks_at;
static DWORD natives_tick_thread;
static volatile bool natives_tick_running;
static SRWLOCK natives_script_hook_lock = SRWLOCK_INIT;
static volatile DWORD natives_script_hook_holder;
typedef struct NativeScriptHook {
        Resource *owner;
        u8 *program;
        u32 hash;
        u32 offset;
        u32 argc;
        u32 gives;
        u8 record[0x28];
        u64 last[32];
        const u8 *entry;
        bool on;
        bool before;
        bool warned;
} NativeScriptHook;
static NativeScriptHook natives_script_hooks[128];
static u32 natives_program_number;
static bool natives_program_failed;

static const NativeTaskKind natives_task_kinds[15] = {
        { 0, 0, false },
        { 1262, 0x4EA3FF3F5A0CAF96, false },
        { 2244, 0x8DD851918FCDCCA4, false },
        { 2382, 0x95DDB4E119F8EBDA, false },
        { 3497, 0xDCC858896274F316, false },
        { 250, 0x0EFD369D4DAFE808, false },
        { 2783, 0xAF22FD63D109E336, false },
        { 3968, 0xFB5F29C7C0D2C90F, false },
        { 1303, 0x50C400F33D4A0D55, false },
        { 1443, 0x5A67CA801EB43EC7, false },
        { 2810, 0xB160382E3F59FF92, false },
        { 1078, 0x425FEA071C340970, false },
        { 1527, 0x6007D40C464E0F4D, true },
        { 2332, 0x933BFF3079EBBDE0, true },
        { 3951, 0xFA79A6BDE113B2DC, true },
};

static const NativeAsync natives_async[] = {
        { 0x0565F19B487129C6, 12, 8 },
        { 0x0D705C30D6E46F42, 5, 7 },
        { 0x0DD97259FFBCB442, 3, 0 },
        { 0x2871A7B6560A108E, 12, 8 },
        { 0x28C06A9D385C0DAE, 7, 6 },
        { 0x369B62E9F091CA37, 20, 11 },
        { 0x38DF8677F06E106C, 8, 9 },
        { 0x3917CCB414B4228D, 6, 7 },
        { 0x42687BA33EC86A16, 3, 1 },
        { 0x5E25DF8A99A4AFA9, 16, 9 },
        { 0x60C8B2411C930723, 5, 1 },
        { 0x61AFCD525911DC6C, 4, 0 },
        { 0x62D7F2A8EC299D67, 10, 9 },
        { 0x6321D48241F15CF0, 4, 1 },
        { 0x6616897E9C93C20C, 3, 1 },
        { 0x6938061DC7C7076C, 4, 8 },
        { 0x7C6958A17E7DE0FA, 3, 0 },
        { 0x7CB2C44217AD78A0, 3, 6 },
        { 0x8028290CFD9E5C58, 8, 8 },
        { 0x84FAC91ED5FE7B56, 14, 8 },
        { 0x8D383C0A47FA2ECC, 5, 0 },
        { 0x8D3BF9249A7145EE, 3, 4 },
        { 0x9E4F889A82485E21, 3, 7 },
        { 0x9F27CDC3B3F9CCBF, 2, 1 },
        { 0xA0A1CFBB9A79C349, 6, 5 },
        { 0xA490361132B4E30A, 6, 6 },
        { 0xAAB1DA038E5C18C0, 6, 7 },
        { 0xAACEC5D9D51B3526, 3, 0 },
        { 0xAC4EF8F92E5C040C, 5, 7 },
        { 0xB5D931480F975EE7, 11, 9 },
        { 0xB776F68AB1521E6B, 4, 1 },
        { 0xBAE974AEF471004C, 8, 10 },
        { 0xBD5AB7AE2F0DABE6, 3, 3 },
        { 0xC1D326E309B1F532, 3, 1 },
        { 0xC362C39E29C959CE, 8, 14 },
        { 0xC3A8018F37C83A00, 13, 8 },
        { 0xC66E5C39D8F38065, 9, 8 },
        { 0xCAC8B3FE410DB19E, 6, 2 },
        { 0xCB938A84ADA7AA53, 5, 6 },
        { 0xCF902F3C2A90438D, 12, 8 },
        { 0xD4FDD90280068F62, 7, 12 },
        { 0xD726B338CE1546BF, 8, 10 },
        { 0xDA34BB10F77B476C, 3, 13 },
        { 0xDD0A6164C4CC9BD9, 5, 1 },
        { 0xDE519674CF96B70D, 8, 8 },
        { 0xE964952958DEF7B3, 14, 10 },
        { 0xEEE1A7927BDBDDFD, 6, 2 },
        { 0xF5232E6708E87849, 4, 7 },
        { 0xF6B90B9A3B4F8493, 10, 2 },
        { 0xF6BF758C39719D5A, 8, 8 },
};

static bool natives_matches(uintptr_t at, const short *pattern, size_t count)
{
        for (size_t i = 0; i < count; i++) {
                if (pattern[i] != -1 && pattern[i] != ((const u8 *)at)[i]) {
                        return false;
                }
        }
        return true;
}

static bool natives_code_is(uintptr_t at, const u8 *bytes, size_t size)
{
        const u8 *live = (const u8 *)at;
        size_t i = 0;
        while (i < size) {
                const u8 *want = bytes + i;
                bool load = i + 9 <= size && want[0] == 0x65 && (want[1] == 0x48 || want[1] == 0x4C) && want[2] == 0x8B && (want[3] & 0xC7) == 0x04 && want[4] == 0x25 && want[5] == 0x58 && want[6] == 0 && want[7] == 0 && want[8] == 0;
                if (!load || memcmp(live + i, want, 9) == 0) {
                        if (live[i] != want[0]) {
                                return false;
                        }
                        i += load ? 9 : 1;
                        continue;
                }
                if (live[i] != 0xE8 || memcmp(live + i + 5, "\x0F\x1F\x40\x00", 4) != 0) {
                        return false;
                }
                const u8 *thunk = live + i + 5 + *(const s32 *)(live + i + 1);
                u8 reg = (u8)(((want[3] >> 3) & 7) | (want[1] & 4 ? 8 : 0));
                u8 low = reg & 7;
                u8 wide = (u8)(0x48 | (reg >> 3) << 2 | reg >> 3);
                size_t lea = 12 + (low == 4);
                u32 displacement = natives_tls_index * 8;
                bool same = memcmp(thunk, want, 9) == 0 && thunk[9] == wide && thunk[10] == 0x8D && thunk[11] == (u8)(0x80 | low << 3 | low) && (low != 4 || thunk[12] == 0x24);
                if (!same || memcmp(thunk + lea, &displacement, 4) != 0 || thunk[lea + 4] != 0xC3) {
                        return false;
                }
                i += 9;
        }
        return true;
}

static bool natives_move(const u8 *code, size_t left, u8 opcode, size_t *length, u8 *reg, u8 *base)
{
        if (left < 3 || (code[0] & 0xFA) != 0x48 || code[1] != opcode) {
                return false;
        }
        u8 modrm = code[2];
        u8 rm = modrm & 7;
        size_t at = 3;
        if (rm == 4) {
                if (left <= at || code[at] != 0x24) {
                        return false;
                }
                at++;
        }
        if ((modrm >> 6) == 1) {
                if (left <= at || code[at] != 0) {
                        return false;
                }
                at++;
        } else if ((modrm >> 6) != 0 || rm == 5) {
                return false;
        }
        *length = at;
        *reg = (u8)(((modrm >> 3) & 7) | ((code[0] & 4) << 1));
        *base = (u8)(rm | ((code[0] & 1) << 3));
        return true;
}

static bool natives_movabs(const u8 *code, size_t left, u8 *reg, u64 *value)
{
        if (left < 10 || (code[0] != 0x48 && code[0] != 0x49) || (code[1] & 0xF8) != 0xB8) {
                return false;
        }
        *reg = (u8)((code[1] & 7) | ((code[0] & 1) << 3));
        memcpy(value, code + 2, 8);
        return true;
}

static u64 natives_handler_hash(const u8 *code, size_t left, size_t window)
{
        window = window < left ? window : left;
        window = window < 160 ? window : 160;
        for (size_t at = 0; at < window; at++) {
                bool extended = code[at] == 0x41;
                const u8 *test = code + at + extended;
                size_t room = left - at - extended;
                size_t tested = 0;
                if (room >= 4 && test[0] == 0x83 && (test[1] & 0xF8) == 0x78 && (test[1] & 7) != 4 && test[2] == 0x10 && test[3] == 0x00) {
                        tested = extended + 4;
                } else if (extended && room >= 5 && test[0] == 0x83 && test[1] == 0x7C && test[2] == 0x24 && test[3] == 0x10 && test[4] == 0x00) {
                        tested = 6;
                } else {
                        continue;
                }
                size_t after = at + tested;
                for (size_t jump = after; jump < after + 24 && jump < left; jump++) {
                        s64 target = -1;
                        if (code[jump] == 0x78 && jump + 2 <= left) {
                                target = (s64)jump + 2 + (s8)code[jump + 1];
                        } else if (code[jump] == 0x0F && jump + 6 <= left && code[jump + 1] == 0x88) {
                                s32 relative;
                                memcpy(&relative, code + jump + 2, 4);
                                target = (s64)jump + 6 + relative;
                        }
                        if (target < 0 || (size_t)target >= left) {
                                continue;
                        }
                        const u8 *report = code + target;
                        size_t report_left = left - (size_t)target;
                        size_t load_length = 0;
                        size_t store_length = 0;
                        u8 load_reg = 0;
                        u8 load_base = 0;
                        u8 store_reg = 0;
                        u8 store_base = 0;
                        u8 hash_reg = 0;
                        u64 hash = 0;
                        if (natives_move(report, report_left, 0x8B, &load_length, &load_reg, &load_base) && natives_movabs(report + load_length, report_left - load_length, &hash_reg, &hash) && natives_move(report + load_length + 10, report_left - load_length - 10, 0x89, &store_length, &store_reg, &store_base) && store_base == load_reg && store_reg == hash_reg) {
                                return hash;
                        }
                        if (natives_movabs(report, report_left, &hash_reg, &hash) && natives_move(report + 10, report_left - 10, 0x8B, &load_length, &load_reg, &load_base) && natives_move(report + 10 + load_length, report_left - 10 - load_length, 0x89, &store_length, &store_reg, &store_base) && store_base == load_reg && store_reg == hash_reg && load_reg != hash_reg) {
                                return hash;
                        }
                }
        }
        return 0;
}

static size_t natives_slot(u64 hash)
{
        size_t slot = (size_t)((hash * 0x9E3779B97F4A7C15ull) >> 50);
        while (natives_hashes[slot] != 0 && natives_hashes[slot] != hash) {
                slot = (slot + 1) & (sizeof natives_hashes / sizeof *natives_hashes - 1);
        }
        return slot;
}

bool natives_install(uintptr_t base)
{
        memset(natives_hashes, 0, sizeof natives_hashes);
        memset(natives_handlers, 0, sizeof natives_handlers);
        natives_count = 0;
        static const short tls_holder[] = { -1, -1, -1, -1, -1, -1, -1, -1, -1, 0x48, 0x8B, 0x00, 0x48, 0x8B, 0x90, -1, -1, -1, -1, 0x31, 0xC0, 0x48, 0x85, 0xD2, 0x75, 0x03, 0x89, 0x01, 0xC3 };
        static const short thread_count[] = { 0x44, 0x8B, 0x05, -1, -1, -1, -1, 0x45, 0x85, 0xC0, 0x0F, 0x84, -1, -1, -1, -1, 0x89, 0xF0, 0x41, 0xFF, 0xC8, 0xC1, 0xE8, 0x10, 0x31, 0xF0, 0x69, 0xC0, 0x6B, 0xCA, 0xEB, 0x85 };
        static const short thread_table[] = { 0x48, 0x8B, 0x15, -1, -1, -1, -1, 0x44, 0x21, 0xC0, 0x49, 0x89, 0xC1, 0x49, 0xC1, 0xE1, 0x04 };
        bool known = natives_matches(base + 0x4F61F00, tls_holder, sizeof tls_holder / sizeof *tls_holder);
        known = known && natives_matches(base + 0x4F61F4F, thread_count, sizeof thread_count / sizeof *thread_count);
        known = known && natives_matches(base + 0x4F61F83, thread_table, sizeof thread_table / sizeof *thread_table);
        if (!known) {
                client_log(LOG_ERROR, "The game script thread code isn't where build 930.048.020 has it, so no natives can be called");
                return false;
        }
        natives_tls_index = *(const u32 *)(base + 0x6E08B2C);
        uintptr_t header = base + *(const u32 *)(base + 0x3C);
        uintptr_t optional = header + 24;
        u32 image_size = *(const u32 *)(optional + 56);
        const u32 *unwound = (const u32 *)(base + *(const u32 *)(optional + 112 + 3 * 8));
        size_t functions = *(const u32 *)(optional + 112 + 3 * 8 + 4) / 12;
        u64 twice = 0;
        for (size_t i = 0; i < functions && !twice; i++) {
                u32 begin = unwound[i * 3];
                u32 end = unwound[i * 3 + 1];
                u64 hash = begin < image_size ? natives_handler_hash((const u8 *)(base + begin), image_size - begin, end > begin ? end - begin : 0) : 0;
                size_t slot = hash ? natives_slot(hash) : 0;
                if (hash && natives_hashes[slot] == hash) {
                        twice = hash;
                } else if (hash && natives_count < sizeof natives_hashes / sizeof *natives_hashes / 2) {
                        natives_hashes[slot] = hash;
                        natives_handlers[slot] = base + begin;
                        natives_count++;
                }
        }
        const u8 *section = (const u8 *)(optional + *(const u16 *)(header + 20));
        for (u16 k = 0; k < *(const u16 *)(header + 6) && !twice; k++, section += 40) {
                u32 start = *(const u32 *)(section + 12);
                u32 size = *(const u32 *)(section + 8);
                if (!(*(const u32 *)(section + 36) & 0x20000000) || start >= image_size) {
                        continue;
                }
                for (u32 rva = start; rva < start + size && rva < image_size && !twice; rva += 16) {
                        u64 hash = natives_handler_hash((const u8 *)(base + rva), image_size - rva, 1);
                        size_t low = 0;
                        size_t high = functions;
                        while (hash && low < high) {
                                size_t mid = low + (high - low) / 2;
                                if (unwound[mid * 3] <= rva) {
                                        low = mid + 1;
                                } else {
                                        high = mid;
                                }
                        }
                        bool inside = hash && low > 0 && rva < unwound[(low - 1) * 3 + 1];
                        size_t slot = hash && !inside ? natives_slot(hash) : 0;
                        if (hash && !inside && natives_hashes[slot] == hash) {
                                twice = hash;
                        } else if (hash && !inside && natives_count < sizeof natives_hashes / sizeof *natives_hashes / 2) {
                                natives_hashes[slot] = hash;
                                natives_handlers[slot] = base + rva;
                                natives_count++;
                        }
                }
        }
        if (twice) {
                client_log(LOG_ERROR, "Two game native handlers report the hash 0x%016llX, so the scan isn't trusted and no natives can be called", twice);
                return false;
        }
        natives_base = base;
        static const u8 global_init[] = { 0x8B, 0x96, 0x28, 0x01, 0x00, 0x00, 0x48, 0x85, 0xD2, 0x74, 0x23, 0x8B, 0x8E, 0x2C, 0x01, 0x00, 0x00, 0xE8, 0xA1, 0x2B, 0xF9, 0x00, 0x48, 0x89, 0x86, 0x58, 0x01, 0x00, 0x00 };
        static const u8 global_address[] = { 0x48, 0x8B, 0x44, 0x24, 0x50, 0x0F, 0xB6, 0x4C, 0x24, 0x30, 0x48, 0x8B, 0x80, 0x48, 0x01, 0x00, 0x00, 0x48, 0x8D, 0x0C, 0x49, 0x48, 0x8B, 0x04, 0xC8, 0x8B, 0x4C, 0x24, 0x31, 0x48, 0x03, 0x88, 0x58, 0x01, 0x00, 0x00 };
        static const u8 program_lookup[] = { 0x89, 0xCA, 0x48, 0x8B, 0x0D, 0x27, 0x26, 0x93, 0x01, 0x4C, 0x8D, 0x05, 0x20, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x01, 0x48, 0x8B, 0x40, 0x18, 0x4C, 0x39, 0xC0, 0x75, 0x05, 0xE9, 0x0F, 0x00, 0x00, 0x00, 0x48, 0xFF, 0xE0 };
        static const u8 frame_count[] = { 0x8B, 0x05, 0x4E, 0xD0, 0xD0, 0x06, 0xC3 };
        static const u8 thread_id[] = { 0x48, 0x8B, 0x42, 0x08, 0x8B, 0x80, 0x48, 0x03, 0x00, 0x00 };
        natives_frame_known = memcmp((const void *)(base + 0x3EB1EF0), frame_count, sizeof frame_count) == 0 && memcmp((const void *)(base + 0x4F61F1D), thread_id, sizeof thread_id) == 0;
        if (!natives_frame_known) {
                client_log(LOG_WARN, "The game frame counter and script thread id aren't where build 930.048.020 has them, so resources never tick");
        }
        natives_globals_known = memcmp((const void *)(base + 0x3E09589), global_init, sizeof global_init) == 0 && memcmp((const void *)(base + 0x3DE8694), global_address, sizeof global_address) == 0 && memcmp((const void *)(base + 0x52FFC50), program_lookup, sizeof program_lookup) == 0;
        if (!natives_globals_known) {
                client_log(LOG_WARN, "The game script program code isn't where build 930.048.020 has it, so script globals can't be read or written");
        }
        static const u8 object_new[] = { 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8D, 0x5C, 0x24, 0x28, 0x48, 0x89, 0xCE, 0x48, 0x89, 0xD7, 0x48, 0x89, 0xD1, 0x4C, 0x8D, 0x44, 0x24, 0x20 };
        static const u8 handle_take[] = { 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x53, 0x49, 0x89, 0xCA };
        static const u8 handle_give[] = { 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x85, 0xD2, 0x0F, 0x89, 0xF0, 0x01, 0x00, 0x00 };
        static const u8 lock_take[] = { 0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x28, 0x8B, 0x69, 0x1C, 0x48, 0x8B, 0x19 };
        static const u8 lock_give[] = { 0x48, 0x8B, 0x01, 0xFF, 0x49, 0x10, 0x75, 0x2A, 0x49, 0xB8, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF };
        static const u8 task_release[] = { 0x4C, 0x8D, 0x3D, 0xA1, 0xC5, 0xE2, 0x09, 0xBF, 0x88, 0x00, 0x00, 0x00, 0x49, 0x8B, 0x04, 0x24, 0x4C, 0x8D, 0xB0, 0x58, 0x14, 0x00, 0x00, 0x49, 0x63, 0x06, 0x49, 0x03, 0xBC, 0xC7, 0xB8, 0x00, 0x00, 0x00, 0x48, 0x89, 0xF9, 0xE8, 0x3E, 0xD5, 0x26, 0xFF, 0x8B, 0x05, 0x24, 0x15, 0x07, 0x06, 0x49, 0x8B, 0x04, 0xC4, 0x80, 0xB8, 0x08, 0x00, 0x00, 0x00, 0x00, 0x0F, 0x84, 0x83, 0x00, 0x00, 0x00 };
        static const u8 task_release_rest[] = { 0x48, 0x8B, 0x00, 0x48, 0x8B, 0x88, 0x70, 0x14, 0x00, 0x00, 0x49, 0x63, 0x06, 0x48, 0x81, 0xC1, 0x88, 0x15, 0x00, 0x00, 0x89, 0xF2, 0x49, 0x8B, 0x84, 0xC7, 0xB8, 0x00, 0x00, 0x00, 0x44, 0x8A, 0x80, 0x81, 0x00, 0x00, 0x00, 0x41, 0x80, 0xE0, 0x01, 0xE8, 0x30, 0x16, 0xE8, 0xFF, 0x48, 0x89, 0xF9, 0xE8, 0x58, 0x64, 0x00, 0x04 };
        static const u8 holding_handle[] = { 0x48, 0x8B, 0xB8, 0x70, 0x14, 0x00, 0x00, 0x48, 0x8D, 0x8F, 0x08, 0x16, 0x00, 0x00, 0xE8, 0x00, 0xA6, 0x54, 0x00, 0x3B, 0x87, 0x18, 0x16, 0x00, 0x00, 0x75, 0x01, 0xCC, 0x8B, 0x8F, 0xD0, 0x17, 0x00, 0x00, 0xC1, 0xE0, 0x04, 0xC1, 0xE1, 0x1C, 0x09, 0xC8, 0x0D, 0x02, 0x00, 0x00, 0x80 };
        static const u8 source_type[] = { 0xC7, 0x44, 0x24, 0x60, 0x3C, 0x00, 0x00, 0x80, 0xC7, 0x44, 0x24, 0x58, 0x81, 0x20, 0x0C, 0x00, 0xC7, 0x44, 0x24, 0x28, 0x09, 0x00, 0x00, 0x00, 0x48, 0x89, 0x4C, 0x24, 0x68, 0x48, 0x89, 0x54, 0x24, 0x48, 0x48, 0xBA, 0x04, 0x9E, 0x68, 0x27, 0x7B, 0xE2, 0xD5, 0x26, 0x48, 0x89, 0x74, 0x24, 0x40, 0x48, 0x89, 0x01, 0x48, 0x8D, 0x0D, 0xD3, 0xAA, 0xAD, 0x05, 0x66, 0x44, 0x89, 0x44, 0x24, 0x50, 0x48, 0x89, 0x4C, 0x24, 0x20, 0x48, 0x8D, 0x0D, 0x01, 0x68, 0xDD, 0x06, 0x41, 0xB8, 0x5D, 0x25, 0x14, 0x9A };
        static const u8 source_make[] = { 0x48, 0x8D, 0x05, 0x58, 0x23, 0x52, 0xFB, 0x45, 0x31, 0xFF, 0xBD, 0x01, 0x00, 0x00, 0x00, 0x48, 0x8D, 0x0D, 0xE9, 0xDC, 0xB0, 0x03, 0xBA, 0xE0, 0x2C, 0x7C, 0x9B };
        static const u8 source_dispose[] = { 0x48, 0x8D, 0x05, 0x6B, 0x5D, 0x12, 0xFB, 0x48, 0x8D, 0x0D, 0xC4, 0xDC, 0xB0, 0x03, 0xBA, 0x7B, 0x9E, 0x9B, 0x1A };
        static const u8 source_cancel[] = { 0x48, 0x8D, 0x05, 0xAF, 0xA2, 0xA4, 0xFB, 0x48, 0x8D, 0x0D, 0xE8, 0xDC, 0xB0, 0x03, 0xBA, 0x0E, 0x31, 0x96, 0x6E };
        static const u8 task_status[] = { 0x48, 0x8B, 0x01, 0x48, 0x8B, 0x49, 0x08, 0x48, 0x8B, 0x00, 0x0F, 0xB6, 0x40, 0x12, 0x48, 0x89, 0x01, 0xC3 };
        static const u8 task_result[] = { 0x48, 0x8B, 0x01, 0x41, 0xBA, 0x01, 0x00, 0x00, 0x00, 0x4C, 0x8D, 0x59, 0x18, 0x44, 0x8A, 0x48, 0x72, 0xC4, 0x42, 0xB1, 0xF7, 0xD2, 0x41, 0x80, 0xF9, 0x03, 0x45, 0x0F, 0xB6, 0xCA, 0x41, 0xBA, 0x10, 0x00, 0x00, 0x00, 0x4D, 0x0F, 0x45, 0xD1, 0x44, 0x8B, 0x48, 0x70, 0x0F, 0xB6, 0x40, 0x73, 0x4A, 0x8D, 0x4C, 0x11, 0x18, 0x41, 0x29, 0xCB, 0x41, 0x29, 0xC1, 0x41, 0x0F, 0xB7, 0xC1 };
        static const u8 task_type[] = { 0x48, 0x8B, 0x00, 0x48, 0x8B, 0x88, 0x78, 0x14, 0x00, 0x00, 0x48, 0x8B, 0x01, 0xFF, 0x50, 0x20, 0x85, 0xDB, 0x0F, 0x88, 0xE4, 0x02, 0x00, 0x00, 0x48, 0x8B, 0x88, 0x48, 0x01, 0x00, 0x00, 0x8B, 0x90, 0x44, 0x01, 0x00, 0x00 };
        static const u8 task_own_type[] = { 0x0F, 0xBA, 0xE3, 0x1E, 0x72, 0x64, 0x81, 0xE3, 0xFF, 0xFF, 0xFF, 0x3F, 0x48, 0x8D, 0x0D, 0x9F, 0x65, 0x29, 0x09, 0x48, 0x89, 0xD8, 0x48, 0xC1, 0xE0, 0x07, 0x48, 0x8D, 0x04, 0xD8 };
        static const NativeCheck task_checks[] = {
                { 0x7CD470, sizeof object_new, object_new },
                { 0x18681E0, sizeof handle_take, handle_take },
                { 0xC18C80, sizeof handle_give, handle_give },
                { 0x4B40, sizeof lock_take, lock_take },
                { 0x4D9DAB0, sizeof lock_give, lock_give },
                { 0xD975D8, sizeof task_release, task_release },
                { 0xD97622, sizeof task_release_rest, task_release_rest },
                { 0x131DBCD, sizeof holding_handle, holding_handle },
                { 0x3DEF442, sizeof source_type, source_type },
                { 0x5DBC251, sizeof source_make, source_make },
                { 0x5DBC29E, sizeof source_dispose, source_dispose },
                { 0x5DBC2DA, sizeof source_cancel, source_cancel },
                { 0x3DF4E30, sizeof task_status, task_status },
                { 0xBCCB60, sizeof task_result, task_result },
                { 0x192D402, sizeof task_type, task_type },
                { 0x192D6FE, sizeof task_own_type, task_own_type },
        };
        u32 differs = 0;
        for (size_t i = 0; i < sizeof task_checks / sizeof *task_checks && !differs; i++) {
                differs = memcmp((const void *)(base + task_checks[i].rva), task_checks[i].bytes, task_checks[i].size) == 0 ? 0 : task_checks[i].rva;
        }
        natives_tasks_known = natives_globals_known && !differs;
        natives_image_size = image_size;
        if (differs) {
                client_log(LOG_WARN, "The game task code at game+0x%X isn't what build 930.048.020 has there, so async natives can't be called", differs);
        }
        static const u8 managed_enter[] = { 0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x28, 0x8B, 0x05, 0x29, 0x3C, 0x7C, 0x06, 0x65, 0x48, 0x8B, 0x0C, 0x25, 0x58, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x04, 0xC1, 0x80, 0xB8, 0x08, 0x00, 0x00, 0x00, 0x00 };
        static const u8 managed_depths[] = { 0x4C, 0x8B, 0xB0, 0x70, 0x14, 0x00, 0x00, 0x0F, 0x84, 0x42, 0x01, 0x00, 0x00, 0x65, 0x48, 0x8B, 0x0C, 0x25, 0x58, 0x00, 0x00, 0x00, 0x41, 0x8B, 0x86, 0x88, 0x39, 0x00, 0x00, 0x48, 0x8B, 0x09, 0xFF, 0x84, 0x81, 0x70, 0x12, 0x00, 0x00, 0x65, 0x48, 0x8B, 0x0C, 0x25, 0x58, 0x00, 0x00, 0x00, 0x41, 0x8B, 0x86, 0x88, 0x39, 0x00, 0x00, 0x48, 0x8B, 0x09, 0x83, 0xBC, 0x81, 0x60, 0x14, 0x00, 0x00, 0x00 };
        static const u8 managed_leave[] = { 0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x28, 0x8B, 0x05, 0xEA, 0x39, 0x7C, 0x06, 0x65, 0x48, 0x8B, 0x0C, 0x25, 0x58, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x04, 0xC1, 0x80, 0xB8, 0x08, 0x00, 0x00, 0x00, 0x00 };
        natives_depth_known = natives_code_is(base + 0x644EF0, managed_enter, sizeof managed_enter) && natives_code_is(base + 0x644F50, managed_depths, sizeof managed_depths) && natives_code_is(base + 0x645130, managed_leave, sizeof managed_leave);
        if (!natives_depth_known) {
                client_log(LOG_WARN, "The game code that marks a thread as using the script heap isn't what build 930.048.020 has, so natives run without that mark");
        }
        static const u8 script_call[] = { 0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0x41, 0x08, 0x48, 0x89, 0xCE, 0x65, 0x48, 0x8B, 0x0C, 0x25, 0x58, 0x00, 0x00, 0x00, 0x4C, 0x89, 0xCB, 0x44, 0x89, 0xC5, 0x49, 0x89, 0xD6, 0x44, 0x8B, 0xB8, 0x48, 0x03 };
        static const u8 store_find[] = { 0x48, 0x83, 0xEC, 0x28, 0x85, 0xD2, 0x74, 0x71, 0x41, 0x89, 0xD0, 0x89, 0xD0, 0x31, 0xD2, 0x4C, 0x8B, 0x49, 0xE0, 0xF7, 0x71, 0xE8, 0x45, 0x8B, 0x14, 0x91, 0x31, 0xC0, 0x41, 0x83, 0xFA, 0xFF, 0x74, 0x52, 0x48, 0x8B, 0x51, 0xD0, 0x4C, 0x8D, 0x89, 0x50, 0xFF, 0xFF, 0xFF, 0x31, 0xC0, 0x45, 0x89, 0xD2, 0x4F, 0x8D, 0x14, 0x52, 0x4E, 0x8D, 0x14, 0x92, 0x45, 0x39, 0x02, 0x74, 0x0C, 0x45, 0x8B, 0x52, 0x08, 0x41, 0x83, 0xFA, 0xFF, 0x75, 0xE6, 0xEB, 0x29, 0x41, 0x8B, 0x42, 0x04, 0x25, 0xFF, 0xFF, 0x3F, 0x00, 0x3D, 0xFF, 0xFF, 0x3F, 0x00, 0x74, 0x1E, 0x8B, 0x91, 0x5C, 0xFF, 0xFF, 0xFF, 0x4C, 0x89, 0xC9, 0x83, 0xE2, 0x3F, 0xC1, 0xE2, 0x16, 0x09, 0xC2, 0xE8, 0xAF, 0x27, 0xAA, 0xFF, 0x48, 0x8B, 0x00 };
        static const u8 vm_entry[] = { 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81, 0xEC, 0xD8, 0x04, 0x00, 0x00, 0xC5, 0xF9, 0x7F, 0xB4, 0x24, 0xC0, 0x04, 0x00, 0x00, 0x80, 0x79, 0x10, 0x01, 0x0F, 0x85, 0xF8, 0x57, 0x00, 0x00 };
        static const u8 frame_push[] = { 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x89, 0xCB, 0x48, 0x8B, 0x49, 0x48, 0x44, 0x89, 0xC6, 0x48, 0x89, 0xD7, 0x48, 0x83, 0xC1, 0x38, 0x48, 0x89, 0x4B, 0x48, 0xE8, 0x6F, 0x47, 0x7E, 0x01, 0x89, 0xF0, 0x48 };
        static const u8 store_slot[] = { 0x89, 0xD0, 0x25, 0xFF, 0xFF, 0x3F, 0x00, 0x3D, 0xFF, 0xFF, 0x3F, 0x00, 0x74, 0x26, 0x48, 0x8B, 0x51, 0x60, 0x41, 0x89, 0xC0, 0x41, 0xC1, 0xE8, 0x03, 0x42, 0x0F, 0xB6, 0x14, 0x02, 0x41, 0x89, 0xC0, 0x41, 0x83, 0xE0, 0x07, 0x44, 0x0F, 0xA3, 0xC2, 0x73, 0x10, 0x0F, 0xAF, 0x41, 0x40, 0x48, 0x03, 0x41, 0x38, 0xC3, 0xB8, 0xFF, 0xFF, 0xFF, 0xFF, 0xEB, 0xD3, 0x31, 0xC0, 0xC3 };
        natives_scripts_known = natives_code_is(base + 0x3DE1F10, script_call, sizeof script_call) && memcmp((const void *)(base + 0x3DE2550), vm_entry, sizeof vm_entry) == 0 && memcmp((const void *)(base + 0x3DE2390), frame_push, sizeof frame_push) == 0 && memcmp((const void *)(base + 0x52FFC80), store_find, sizeof store_find) == 0 && memcmp((const void *)(base + 0x4DA24A0), store_slot, sizeof store_slot) == 0;
        if (!natives_scripts_known) {
                client_log(LOG_WARN, "The game script call and program store code isn't what build 930.048.020 has, so script functions can't be called or listed");
        }
        return natives_count > 0;
}

static bool natives_guarded(uintptr_t handler, NativeContext *context)
{
        bool done = true;
        natives_inside++;
        __try {
                ((NativeHandler)handler)(context);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
                done = false;
        }
        natives_inside--;
        return done;
}

void natives_redirect(u64 hash, uintptr_t handler)
{
        size_t slot = natives_slot(hash);
        if (natives_hashes[slot] == hash) {
                natives_handlers[slot] = handler;
        }
}

size_t natives_found(void)
{
        return natives_count;
}

u8 *natives_global(u32 hash, u32 offset, u32 width)
{
        if (!natives_globals_known || width == 0 || width > 16) {
                return NULL;
        }
        u8 *program = NULL;
        __try {
                program = ((u8 *(*)(u32))(natives_base + 0x52FFC50))(hash);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
                program = NULL;
        }
        u8 *data = program ? *(u8 **)(program + 0x158) : NULL;
        u32 size = program ? *(const u32 *)(program + 0x128) : 0;
        return data && (u64)offset + width <= size ? data + offset : NULL;
}

static bool natives_thread_gone(const u8 *thread)
{
        return thread[0x344] >= 4 && thread[0x344] <= 7;
}

static bool natives_thread_hosts(const u8 *thread)
{
        const uintptr_t *table = *(const uintptr_t *const *)thread;
        return !natives_thread_gone(thread) && *(void *const *)(thread + 0x378) && ((NativeThreadActive)table[11])(thread);
}

static uintptr_t natives_block(void)
{
        uintptr_t array = __readgsqword(0x58);
        return array ? *(const uintptr_t *)(array + (uintptr_t)natives_tls_index * 8) : 0;
}

bool natives_frame(s64 *frame, s64 *thread)
{
        uintptr_t block = natives_frame_known ? natives_block() : 0;
        NativeHolder *holder = block ? *(NativeHolder *const *)(block + 0x1478) : NULL;
        if (!holder || !holder->thread) {
                return false;
        }
        *frame = (s64)*(const u32 *)(natives_base + 0xABBEF44);
        *thread = (s64)*(const u32 *)(holder->thread + 0x348);
        return true;
}
static void natives_enter(NativeDepth *depth)
{
        uintptr_t block = natives_depth_known ? natives_block() : 0;
        const u8 *heap = block ? *(const u8 *const *)(block + 0x1470) : NULL;
        depth->managed = NULL;
        if (!heap) {
                return;
        }
        u32 vm = *(const u32 *)(heap + 0x3988);
        depth->native = (u32 *)(block + 0x1270 + (uintptr_t)vm * 4);
        depth->managed = (u32 *)(block + 0x1460 + (uintptr_t)vm * 4);
        depth->native_was = *depth->native;
        depth->managed_was = *depth->managed;
        ((void (*)(void))(natives_base + 0x644EF0))();
}

static void natives_leave(const NativeDepth *depth)
{
        if (!depth->managed) {
                return;
        }
        u32 left = 0;
        while (*depth->managed > depth->managed_was && left < 8) {
                ((void (*)(void))(natives_base + 0x645130))();
                left++;
        }
        *depth->native = depth->native_was;
        if (left > 1) {
                client_log(LOG_WARN, "The script heap was still marked as in use after a fault and was let go, so the game can still collect it");
        }
}

static u32 natives_lock_depth(uintptr_t block, uintptr_t lock)
{
        u32 me = *(const u32 *)(block + 0x1454);
        u64 word = *(const u64 *)lock;
        return me != UINT32_MAX && (u32)(word >> 32) == me ? *(const u32 *)(lock + 0x10) : 0;
}

static u8 *natives_own_free(u8 *thread, u32 flags)
{
        (void)flags;
        return thread;
}

static void natives_own_update(u8 *thread, u32 budget)
{
        if (!thread[0x39D] && !((u8)budget & thread[0x39E])) {
                ((void (*)(u8 *))(natives_base + 0x33458F0))(thread + 0x428);
        }
        AcquireSRWLockExclusive(&natives_script_hook_lock);
        natives_script_hook_holder = GetCurrentThreadId();
        natives_tick_running = true;
        client_tick(NULL);
        natives_tick_running = false;
        natives_script_hook_holder = 0;
        ReleaseSRWLockExclusive(&natives_script_hook_lock);
}


static u8 **natives_own_entry(void)
{
        u8 **pool = *(u8 ***)(natives_base + 0x9DF7858);
        u16 count = *(const u16 *)(natives_base + 0x9DF7860);
        for (u32 i = 0; pool && natives_own && i < count; i++) {
                if (pool[i] == natives_own) {
                        return &pool[i];
                }
        }
        return NULL;
}

static u64 natives_own_kill(u8 *thread)
{
        u64 result = ((u64 (*)(u8 *))(natives_base + 0x159D6F0))(thread);
        u8 **entry = natives_own_entry();
        if (*(const u32 *)(thread + 0x348) == 0 && thread[0x344] == 7 && natives_own_spare && entry) {
                *entry = natives_own_spare;
                natives_own_spare = NULL;
                client_log(LOG_INFO, "The game ended the scripthook script thread, so it is made again");
        }
        return result;
}

bool natives_thread_alive(void)
{
        static bool checked;
        if (!checked) {
                checked = true;
                static const u32 thread_slots[] = { 0x29D1620, 0x1C18340, 0x29D1650, 0x29D1780, 0x29D1840, 0x0114CC0, 0x1994020, 0x29D1880, 0x29D1890, 0x29D18A0, 0x159D6F0, 0x0004870, 0x50E4F60 };
                static const u8 thread_start[] = { 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x31, 0xC0, 0x85, 0xC9, 0x0F, 0x84, 0xB0, 0x00, 0x00, 0x00, 0x66, 0x83, 0x3D, 0x17, 0xB8, 0x00, 0x06, 0x00, 0x0F, 0x84, 0xA2, 0x00, 0x00, 0x00, 0x48, 0x89, 0xD6, 0x89, 0xCF, 0x31, 0xDB, 0x48, 0x8B, 0x05, 0xFB, 0xB7, 0x00, 0x06 };
                static const u8 thread_id_next[] = { 0x8B, 0x05, 0xCE, 0xE0, 0xE7, 0x02, 0x89, 0xFA, 0x49, 0x89, 0xF0, 0x8D, 0x48, 0x01, 0x89, 0x0D, 0xC0, 0xE0, 0xE7, 0x02, 0x89, 0x83, 0x48, 0x03, 0x00, 0x00 };
                static const u8 thread_make[] = { 0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x89, 0xCE, 0xE8, 0xA2, 0x02, 0x00, 0x00 };
                static const u8 thread_update[] = { 0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x80, 0xB9, 0x9D, 0x03, 0x00, 0x00, 0x00, 0x0F, 0x85, 0x9B, 0x00, 0x00, 0x00, 0x89, 0xD7, 0x40, 0x22, 0xB9, 0x9E, 0x03, 0x00, 0x00 };
                static const u8 thread_waits[] = { 0x40, 0x84, 0xFF, 0x75, 0x0C, 0x48, 0x8D, 0x8E, 0x28, 0x04, 0x00, 0x00, 0xE8, 0x06, 0x41, 0x97, 0x00 };
                natives_own_known = memcmp((const void *)(natives_base + 0x3DEC030), thread_start, sizeof thread_start) == 0 && memcmp((const void *)(natives_base + 0x3DEC0C8), thread_id_next, sizeof thread_id_next) == 0 && memcmp((const void *)(natives_base + 0x17CAD10), thread_make, sizeof thread_make) == 0 && memcmp((const void *)(natives_base + 0x29D1780), thread_update, sizeof thread_update) == 0 && memcmp((const void *)(natives_base + 0x29D17D9), thread_waits, sizeof thread_waits) == 0;
                for (size_t i = 0; i < sizeof thread_slots / sizeof *thread_slots && natives_own_known; i++) {
                        natives_own_known = ((const uintptr_t *)(natives_base + 0x6308290))[i] == natives_base + thread_slots[i];
                }
                if (!natives_own_known) {
                        client_log(LOG_WARN, "The game script thread code isn't where build 930.048.020 has it, so resources run inside a game script instead of their own");
                }
        }
        if (!natives_own_known) {
                return false;
        }
        if (natives_own_spare && natives_own_entry()) {
                return true;
        }
        if (natives_own_spare) {
                natives_own_spare = NULL;
                client_log(LOG_INFO, "The game rebuilt its script thread pool, so the scripthook script thread is made again");
        }
        return false;
}

static u32 natives_hash(const char *text)
{
        u32 hash = 0;
        for (; *text; text++) {
                hash += (u8)(*text >= 'A' && *text <= 'Z' ? *text + 32 : *text);
                hash += hash << 10;
                hash ^= hash >> 6;
        }
        hash += hash << 3;
        hash ^= hash >> 11;
        hash += hash << 15;
        return hash;
}

static void natives_encode(u8 *code, u32 *size, u16 opcode, const u8 *operands, u32 count)
{
        static const u8 mask[16] = { 0x85, 0x94, 0xA7, 0xB6, 0xC1, 0xD0, 0xE3, 0xF2, 0x0D, 0x1C, 0x2F, 0x3E, 0x49, 0x58, 0x6B, 0x7A };
        u16 undo_opcode = 0x3315;
        u8 undo_operand = 0x6D;
        for (int round = 0; round < 4; round++) {
                undo_opcode = (u16)(undo_opcode * (u16)(2 - (u16)(0x3315 * undo_opcode)));
                undo_operand = (u8)(undo_operand * (u8)(2 - (u8)(0x6D * undo_operand)));
        }
        u16 stored = (u16)(opcode * undo_opcode);
        memcpy(code + *size, &stored, 2);
        *size += 2;
        for (u32 i = 0; i < count; i++) {
                code[(*size)++] = (u8)((u8)(operands[i] * undo_operand) ^ mask[i]);
        }
}

static void natives_call_op(u8 *code, u32 *size, u32 handler, u8 takes, u8 gives)
{
        u8 operands[6];
        memcpy(operands, &handler, 4);
        operands[4] = takes;
        operands[5] = gives;
        natives_encode(code, size, 0x08B, operands, sizeof operands);
}

static u32 natives_program_code(u8 *code, u32 paused, u32 each_frame, u32 tick)
{
        static const u8 make[2] = { 0, 2 };
        u32 size = 0;
        for (int pass = 0; pass < 2; pass++) {
                u32 entry = size;
                u8 load[5] = { 0 };
                memcpy(load + 1, &entry, 4);
                size = 0;
                natives_encode(code, &size, 0x021, NULL, 0);
                natives_call_op(code, &size, paused, 1, 0);
                natives_encode(code, &size, 0x021, NULL, 0);
                natives_encode(code, &size, 0x07E, load, sizeof load);
                natives_encode(code, &size, 0x16F, make, sizeof make);
                natives_call_op(code, &size, each_frame, 1, 0);
                natives_encode(code, &size, 0x090, NULL, 0);
        }
        natives_call_op(code, &size, tick, 0, 0);
        natives_encode(code, &size, 0x090, NULL, 0);
        return size;
}

static void natives_program_tick(NativeContext *context)
{
        (void)context;
        AcquireSRWLockExclusive(&natives_script_hook_lock);
        natives_script_hook_holder = GetCurrentThreadId();
        natives_tick_running = true;
        client_tick(NULL);
        natives_tick_running = false;
        natives_script_hook_holder = 0;
        ReleaseSRWLockExclusive(&natives_script_hook_lock);
}

static u32 natives_program_load(const u8 *around)
{
        if (natives_program) {
                return natives_program_number;
        }
        if (natives_program_failed || !around) {
                return 0;
        }
        u32 number = natives_hash("gtaviscripthook");
        const u8 *(*by_number)(u32) = (const u8 *(*)(u32))(natives_base + 0x52FFC50);
        const u8 *library = by_number(0x48391B87);
        u32 rows = *(const u32 *)(around + 0x144);
        const u8 *row = *(const u8 *const *)(around + 0x148);
        const u8 *taken = NULL;
        for (u32 i = 0; library && row && i < rows && i < 256 && !taken; i++) {
                taken = *(const u8 *const *)(row + (size_t)i * 24) == library ? row + (size_t)i * 24 : NULL;
        }
        const char *why = NULL;
        u32 globals = library ? *(const u32 *)(library + 0x11C) : 0;
        if (!taken || !(*(const u32 *)(around + 0x110) & 2) || *(const u32 *)(around + 0x130) == UINT32_MAX || globals > 1u << 24) {
                why = "the game script it starts from doesn't take its types from the task library";
        }
        const u8 *store = (const u8 *)(natives_base + 0x9DD7BC8);
        if (!why && (*(const uintptr_t *)store != natives_base + 0x6309050 || *(const u32 *)(store + 0x40) < 0x38 || *(const u32 *)(store + 0x58) == 0xFFFFFFFE || *(const u32 *)(store + 0x9C) == UINT32_MAX)) {
                why = "the game's store of script programs isn't the one build 930.048.020 has, or is full";
        }
        size_t paused = natives_slot(0x860915E7CDEAC891);
        size_t each_frame = natives_slot(0x0DBE8AFEE93E1FA1);
        if (!why && (natives_hashes[paused] != 0x860915E7CDEAC891 || natives_hashes[each_frame] != 0x0DBE8AFEE93E1FA1)) {
                why = "the natives it calls weren't found";
        }
        u8 *jump = NULL;
        for (uintptr_t at = (natives_base + natives_image_size + 0xFFFF) & ~(uintptr_t)0xFFFF; !why && !jump && at + 0x1000 - natives_base <= 0xFFFFFFFF; at += 0x10000) {
                jump = VirtualAlloc((void *)at, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        }
        u32 cells = globals / 8;
        u32 bitmap = globals ? 8 : 0;
        u32 pool_size = globals ? bitmap + (cells + 63) / 64 * 8 : 3;
        u8 code[128];
        u32 tick_size = !why && jump ? natives_program_code(code, (u32)(natives_handlers[paused] - natives_base), (u32)(natives_handlers[each_frame] - natives_base), (u32)((uintptr_t)jump - natives_base)) : 0;
        u32 hooks_at = (tick_size + 15) & ~15u;
        u32 code_size = tick_size ? hooks_at + (u32)(sizeof natives_script_hooks / sizeof *natives_script_hooks) * 32 : 0;
        u32 pool_at = 0x180;
        u32 code_at = (pool_at + pool_size + 15) & ~15u;
        u32 rows_at = (code_at + code_size + 15) & ~15u;
        u32 blocks_at = rows_at + 48;
        u32 exports_at = blocks_at + 32;
        u32 file_size = exports_at + 16;
        u8 *file = !why && jump ? VirtualAlloc(NULL, file_size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE) : NULL;
        if (!why && !file) {
                why = "there was no memory for it";
        }
        if (why) {
                natives_program_failed = true;
                client_log(LOG_WARN, "The scripthook script program wasn't put into the game (%s), so its thread carries the program of a game script", why);
                return 0;
        }
        u64 target = (u64)(uintptr_t)natives_program_tick;
        static const u8 jump_code[12] = { 0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0 };
        memcpy(jump, jump_code, sizeof jump_code);
        memcpy(jump + 2, &target, 8);
        DWORD old = 0;
        VirtualProtect(jump, 0x1000, PAGE_EXECUTE_READ, &old);
        FlushInstructionCache(GetCurrentProcess(), jump, sizeof jump_code);
        memcpy(file + code_at, code, tick_size);
        const u8 *around_bits = *(const u8 *const *)(around + 0xF0) + *(const u32 *)(around + 0x124);
        u32 first = *(const u32 *)(taken + 0xC) / 8;
        for (u32 cell = 0; cell < cells; cell++) {
                u32 from = first + cell;
                u64 bits = *(const u64 *)(around_bits + (size_t)(from / 64) * 8);
                file[pool_at + bitmap + cell / 8] |= (u8)((bits >> (from % 64) & 1) << (cell % 8));
        }
        u64 layout = *(const u32 *)(library + 0x114);
        memcpy(file + rows_at + 24, &layout, 8);
        u32 row_words[4] = { 0x48391B87, 0, 0, *(const u32 *)(library + 0x2C) };
        memcpy(file + rows_at + 32, row_words, sizeof row_words);
        file[blocks_at + 8] = 1;
        uintptr_t at = (uintptr_t)file;
        u32 align = *(const u32 *)(library + 0x120) > 8 ? *(const u32 *)(library + 0x120) : 8;
        u32 key = number ^ 0x01D109B0;
        key = key << 12 | key >> 20;
        const struct {
                u32 offset;
                u32 value;
        } words_at[] = {
                { 0x10, number }, { 0x14, 1 }, { 0x18, 0x6F }, { 0x1C, 0xEADBCE67 }, { 0x20, 0x5936CAB2 }, { 0x24, key },
                { 0xBC, UINT32_MAX }, { 0xC0, UINT32_MAX }, { 0xC4, 1 }, { 0xC8, 1 }, { 0xF8, code_size }, { 0xFC, pool_size },
                { 0x110, globals ? 0x192u : 0x190u }, { 0x118, globals }, { 0x120, align }, { 0x124, bitmap }, { 0x12C, 8 }, { 0x130, 1 },
                { 0x140, 2 }, { 0x144, 2 }, { 0x160, 1 },
        };
        for (size_t i = 0; i < sizeof words_at / sizeof *words_at; i++) {
                memcpy(file + words_at[i].offset, &words_at[i].value, 4);
        }
        const struct {
                u32 offset;
                u32 to;
        } pointers[] = { { 0xE8, code_at }, { 0xF0, pool_at }, { 0x100, exports_at }, { 0x148, rows_at } };
        for (size_t i = 0; i < sizeof pointers / sizeof *pointers; i++) {
                *(uintptr_t *)(file + pointers[i].offset) = at + pointers[i].to;
        }
        *(uintptr_t *)file = natives_base + 0x654FD08;
        natives_program_failed = true;
        u32 handle = 0;
        u64 *slot = NULL;
        __try {
                ((void (*)(u8 *))(natives_base + 0x3E09470))(file);
                ((u32 *(*)(const u8 *, u32 *, u32))(natives_base + 0x2994200))(store, &handle, number);
                slot = ((u64 *(*)(const u8 *, u32))(natives_base + 0x4DA24A0))(store, handle);
                if (slot) {
                        *slot = at;
                        ((void (*)(u8 *))(natives_base + 0x1CC36E0))(file);
                }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
                slot = NULL;
        }
        if (!slot || by_number(number) != file) {
                client_log(LOG_ERROR, "The game didn't take the scripthook script program, so its thread carries the program of a game script");
                return 0;
        }
        natives_program = file;
        natives_program_number = number;
        natives_program_hooks_at = hooks_at;
        client_log(LOG_INFO, "The scripthook script program 0x%08X is in the game, with %u types and %u bytes of globals of the task library", number, row_words[3], globals);
        return number;
}

void natives_thread_start(void)
{
        u32 frame = *(const u32 *)(natives_base + 0xABBEF44);
        if (natives_own_tried && frame - natives_own_tried < 60) {
                return;
        }
        natives_own_tried = frame | 1;
        const char *why = NULL;
        uintptr_t block = natives_block();
        NativeHolder *holder = block ? *(NativeHolder *const *)(block + 0x1478) : NULL;
        u8 *carrier = holder ? holder->thread : NULL;
        u8 *program = carrier ? *(u8 *const *)(carrier + 0x270) : NULL;
        u32 parts = program ? *(const u32 *)(program + 0x144) : 0;
        __try {
                u8 **pool = *(u8 ***)(natives_base + 0x9DF7858);
                u16 count = *(const u16 *)(natives_base + 0x9DF7860);
                u32 slot = count;
                for (u32 i = 0; pool && i < count && slot == count; i++) {
                        slot = pool[i] && pool[i] != natives_own && *(const u32 *)(pool[i] + 0x348) == 0 ? i : count;
                }
                const uintptr_t *manager = *(const uintptr_t *const *)(natives_base + 0xAAD5EB0);
                if (!program || (parts > 1 && !((void *(*)(u8 *))(*(const uintptr_t *const *)program)[1])(program))) {
                        why = "the game script it runs inside has no program to carry";
                } else if (!manager || manager[15] != natives_base + 0x1876350) {
                        why = "the game script handler manager isn't set up yet";
                } else if (slot == count) {
                        why = "the game script thread pool has no free thread";
                } else if (!natives_own && !(natives_own = VirtualAlloc(NULL, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE))) {
                        why = "there was no memory for it";
                } else {
                        if (!*(const uintptr_t *)natives_own) {
                                ((void (*)(u8 *, u64))(natives_base + 0x17CAD10))(natives_own, 0);
                                uintptr_t *table = (uintptr_t *)(natives_own + 0x600);
                                memcpy(table, (const uintptr_t *)(natives_base + 0x6308290) - 1, 14 * sizeof *table);
                                table[1] = (uintptr_t)natives_own_free;
                                table[4] = (uintptr_t)natives_own_update;
                                table[11] = (uintptr_t)natives_own_kill;
                                *(uintptr_t *)natives_own = (uintptr_t)(table + 1);
                        }
                        u32 *next = (u32 *)(natives_base + 0x6C6A19C);
                        *(u32 *)(natives_own + 0x348) = (*next)++;
                        u64 entry[8] = { 1 };
                        u32 own = natives_program_load(program);
                        ((void (*)(u8 *, u32, u64 *))(natives_base + 0x1C18340))(natives_own, own ? own : *(const u32 *)(carrier + 0x2B8), entry);
                        if (*(const u32 *)(natives_own + 0x348) == 0) {
                                why = own ? "the game didn't take the scripthook script program" : "the game didn't take the program of the game script it runs inside";
                        } else {
                                natives_own[0x344] = 2;
                                natives_own_spare = pool[slot];
                                pool[slot] = natives_own;
                                ((void (*)(u8 *))(natives_base + 0x17CAE00))(natives_own);
                                ((void (*)(uintptr_t, u8 *))manager[15])(natives_base + 0xAAD5EB0, natives_own);
                                why = *(void *const *)(natives_own + 0x378) ? NULL : "the game script handler manager didn't take the thread";
                        }
                }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
                why = "making it faulted";
        }
        if (!why) {
                natives_own_warned = false;
                client_log(LOG_INFO, "Resources run on their own game script thread %u, carrying the program 0x%08X", *(const u32 *)(natives_own + 0x348), *(const u32 *)(natives_own + 0x2B8));
        } else if (!natives_own_warned) {
                natives_own_warned = true;
                client_log(LOG_WARN, "The scripthook script thread couldn't be made (%s), so resources run inside a game script until it can", why);
        }
}

static const NativeAsync *natives_async_of(u64 hash)
{
        size_t low = 0;
        size_t high = sizeof natives_async / sizeof *natives_async;
        while (low < high) {
                size_t mid = low + (high - low) / 2;
                if (natives_async[mid].hash < hash) {
                        low = mid + 1;
                } else {
                        high = mid;
                }
        }
        return low < sizeof natives_async / sizeof *natives_async && natives_async[low].hash == hash ? &natives_async[low] : NULL;
}

bool natives_is_async(u64 hash)
{
        return natives_async_of(hash) != NULL;
}

static uintptr_t natives_object(const u8 *heap, u32 handle)
{
        const u8 *block = heap + 0x1588 + (size_t)(handle & 0xF) * 0x40;
        const u8 *slots = *(const u8 *const *)(block + 0x8);
        u64 slot = *(const u64 *)(slots + (size_t)(handle >> 4 & 0xFFFF) * *(const u32 *)(block + 0x14));
        return (uintptr_t)(slot & 0x00FFFFFFFFFFFFFF);
}

static u32 natives_hold(u8 *heap, uintptr_t object)
{
        u8 *block = heap + 0x1608;
        uintptr_t at = object;
        u32 index = ((u32 (*)(u8 *, uintptr_t *, u32))(natives_base + 0x18681E0))(block, &at, 0);
        if (index >= *(const u32 *)(block + 0x10)) {
                return 0;
        }
        return 0x80000000u | *(const u32 *)(heap + 0x17D0) << 28 | index << 4 | 2;
}

static void natives_let_go(u8 *heap, u32 handle)
{
        uintptr_t block = natives_block();
        u8 *state = *(u8 **)(natives_base + 0xABC3C38 + (size_t)*(const s32 *)(block + 0x1458) * 8);
        ((void (*)(u8 *))(natives_base + 0x4B40))(state + 0x88);
        ((void (*)(u8 *, u32, u32))(natives_base + 0xC18C80))(heap + 0x1588, handle, state[0x81] & 1);
        ((NativeUnlock)(natives_base + 0x4D9DAB0))((uintptr_t)(state + 0x88));
}

static bool natives_method(u32 rva, uintptr_t object)
{
        u64 cell = object;
        u64 none[4] = { 0, 0, 0, 0 };
        NativeContext context = { .args = &cell, .results = none, .count = 1, .kind = 0 };
        return natives_guarded(natives_base + rva, &context);
}

static s32 natives_kind_find(u8 *program, u8 kind)
{
        u8 *library = ((u8 *(*)(u32))(natives_base + 0x52FFC50))(0x48391B87);
        u32 rows = *(const u32 *)(program + 0x144);
        const u8 *row = *(const u8 *const *)(program + 0x148);
        for (u32 i = 0; library && row && i < rows && i < 256; i++, row += 24) {
                if (*(u8 *const *)row != library) {
                        continue;
                }
                u32 first = *(const u32 *)(row + 0x10);
                u32 end = *(const u32 *)(row + 0x14);
                u32 local = natives_task_kinds[kind].local;
                const u8 *type = end > first && local < end - first ? *(const u8 *const *)(library + 0x30) + (size_t)local * 136 : NULL;
                if (!type || *(const s32 *)(type + 0x6C) < 0 || *(const u64 *)(type + 0x10) != natives_task_kinds[kind].hash) {
                        return -1;
                }
                return (s32)(first + local);
        }
        return -1;
}

static s32 natives_kind_index(NativeHolder *holder, u8 kind)
{
        if (kind == 0) {
                return (s32)0x8000002E;
        }
        u8 *program = ((u8 *(*)(NativeHolder *))(*(const uintptr_t *const *)holder)[4])(holder);
        s32 index = program ? natives_kind_find(program, kind) : -1;
        if (index < 0 && !natives_kinds_warned[kind]) {
                natives_kinds_warned[kind] = true;
                client_log(LOG_WARN, "The game script program the scripthook runs in can't name task type %u, so the async natives that make it are refused", kind);
        }
        return index;
}

static void natives_task_drop(NativeTask *task)
{
        NativeDepth held;
        natives_enter(&held);
        __try {
                uintptr_t source = task->source ? natives_object(task->heap, task->source) : 0;
                if (source && task->status < 5) {
                        natives_method(0x1806590, source);
                }
                if (source) {
                        natives_method(0xEE2010, source);
                }
                if (task->source) {
                        natives_let_go(task->heap, task->source);
                }
                if (task->handle) {
                        natives_let_go(task->heap, task->handle);
                }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
                client_log(LOG_ERROR, "Letting go of a game task faulted");
        }
        natives_leave(&held);
        u32 generation = task->generation;
        memset(task, 0, sizeof *task);
        task->generation = generation;
}

static bool natives_task_prepare(NativeHolder *holder, const NativeAsync *async, u64 *args, NativeTask *task)
{
        s32 index = holder ? natives_kind_index(holder, async->kind) : -1;
        if (index == -1) {
                return false;
        }
        uintptr_t block = natives_block();
        task->heap = *(u8 **)(block + 0x1470);
        uintptr_t object = 0;
        ((void (*)(uintptr_t *, uintptr_t))(natives_base + 0x7CD470))(&object, natives_base + 0xABC3CB0 + 60 * 136);
        task->source = object ? natives_hold(task->heap, object) : 0;
        if (!task->source || !natives_method(0x12DE5B0, natives_object(task->heap, task->source))) {
                return false;
        }
        args[async->cells - 2] = natives_object(task->heap, task->source);
        args[async->cells - 1] = (u64)(u32)index;
        return true;
}

static s32 natives_task_read(const NativeTask *task, uintptr_t at, u8 *out, u32 room, u32 *size)
{
        const u8 *type = *(const u8 *const *)at;
        u8 align = type[0x72];
        u32 place = align != 3 ? (u8)(1ull << (align & 63)) : 0x10;
        u32 held = (u16)(*(const u32 *)(type + 0x70) - type[0x73]);
        const u8 *from = (const u8 *)at + 0x18 + place;
        u32 length = held > place ? held - place : 0;
        if (natives_task_kinds[task->kind].boxed) {
                uintptr_t object = *(const uintptr_t *)from;
                length = object ? *(const u16 *)(*(const u8 *const *)object + 0x70) : 0;
                from = object ? (const u8 *)object + 8 : NULL;
        }
        length = length < room ? length : room;
        if (from && length) {
                memcpy(out, from, length);
        }
        *size = length;
        return *(const u8 *)(at + 0x12);
}

static void natives_task_adopt(NativeTask *task, uintptr_t at)
{
        if (!at) {
                task->status = -1;
                return;
        }
        if (at >= natives_base && at < natives_base + natives_image_size) {
                task->status = natives_task_read(task, at, task->result, sizeof task->result, &task->size);
                return;
        }
        task->handle = natives_hold(task->heap, at);
        task->status = 0;
}

static bool natives_run(u64 hash, u64 *args, u32 count, u64 results[4], const NativeAsync *async, NativeTask *task)
{
        size_t slot = natives_slot(hash);
        if (natives_hashes[slot] != hash || natives_off[slot]) {
                return false;
        }
        uintptr_t block = natives_block();
        NativeHolder *holder = block ? *(NativeHolder *const *)(block + 0x1478) : NULL;
        u8 *before = NULL;
        if (holder && !(holder->thread && natives_thread_hosts(holder->thread))) {
                u32 threads = *(const u32 *)(natives_base + 0x98C1840);
                const NativeThreadRow *rows = *(const NativeThreadRow *const *)(natives_base + 0x98C1848);
                u8 *found = NULL;
                for (u32 i = 0; rows && threads <= 4096 && i < threads; i++) {
                        if (rows[i].id == 0 || !rows[i].thread || natives_thread_gone(rows[i].thread)) {
                                continue;
                        }
                        if (natives_thread_hosts(rows[i].thread)) {
                                found = rows[i].thread;
                                break;
                        }
                        if (!found) {
                                found = rows[i].thread;
                        }
                }
                if (found) {
                        before = holder->thread;
                        holder->thread = found;
                }
        }
        uintptr_t lock = natives_base + 0x0AAD44E0;
        u32 depth = block ? natives_lock_depth(block, lock) : 0;
        _Alignas(16) u64 returned[4] = { 0, 0, 0, 0 };
        NativeContext context = { .args = args, .results = returned, .count = (s32)count, .kind = 3 };
        NativeDepth held;
        natives_enter(&held);
        bool prepared = !async;
        if (async) {
                __try {
                        prepared = natives_task_prepare(holder, async, args, task);
                } __except (EXCEPTION_EXECUTE_HANDLER) {
                        prepared = false;
                        client_log(LOG_ERROR, "Making the cancellation source for async native 0x%016llx faulted", hash);
                }
        }
        bool done = prepared && natives_guarded(natives_handlers[slot], &context);
        if (holder && before) {
                holder->thread = before;
        }
        if (!prepared) {
                natives_leave(&held);
                return false;
        }
        if (!done) {
                natives_off[slot] = true;
                client_log(LOG_ERROR, "Native 0x%016llx faulted with %u arguments, so it is switched off until the game restarts", hash, count);
                static const u8 unlock_entry[] = { 0x48, 0x8B, 0x01, 0xFF, 0x49, 0x10, 0x75 };
                uintptr_t unlock = natives_base + 0x04D9DAB0;
                u32 released = 0;
                while (block && memcmp((const void *)unlock, unlock_entry, sizeof unlock_entry) == 0 && natives_lock_depth(block, lock) > depth && released < 8) {
                        ((NativeUnlock)unlock)(lock);
                        released++;
                }
                if (released) {
                        client_log(LOG_WARN, "The game native lock was still held after that fault and was released, so other scripts keep running");
                }
                natives_leave(&held);
                return false;
        }
        memcpy(results, returned, sizeof returned);
        if (async) {
                __try {
                        natives_task_adopt(task, (uintptr_t)returned[0]);
                } __except (EXCEPTION_EXECUTE_HANDLER) {
                        task->status = -1;
                }
        }
        natives_leave(&held);
        return true;
}

bool natives_call(u64 hash, u64 *args, u32 count, u64 results[4])
{
        return natives_run(hash, args, count, results, NULL, NULL);
}

static NativeTask *natives_task_of(Resource *owner, s32 id)
{
        NativeTask *task = id > 0 ? &natives_tasks[(u32)id & 1023] : NULL;
        return task && task->used && task->owner == owner && task->generation == (u32)id >> 10 ? task : NULL;
}

bool natives_task_start(Resource *owner, u64 hash, u64 *args, u32 count, u64 results[4])
{
        const NativeAsync *async = natives_async_of(hash);
        memset(results, 0, 4 * sizeof *results);
        if (!natives_tasks_known || !async || count != async->cells) {
                return false;
        }
        u32 owned = 0;
        NativeTask *task = NULL;
        for (u32 i = 0; i < sizeof natives_tasks / sizeof *natives_tasks; i++) {
                owned += natives_tasks[i].used && natives_tasks[i].owner == owner;
                task = !task && !natives_tasks[i].used ? &natives_tasks[i] : task;
        }
        if (!task || owned >= 256) {
                client_log(LOG_WARN, "%s has %u async natives that it hasn't let go of, so no more are started", owner->folder, owned);
                return false;
        }
        task->used = true;
        task->owner = owner;
        task->kind = async->kind;
        task->generation = (task->generation + 1) & 0x1FFFFF;
        task->generation += task->generation == 0;
        u64 returned[4] = { 0, 0, 0, 0 };
        if (!natives_run(hash, args, count, returned, async, task) || task->status < 0 || (!task->handle && task->status < 5)) {
                natives_task_drop(task);
                return false;
        }
        results[0] = (u64)task->generation << 10 | (u64)(task - natives_tasks);
        return true;
}

s32 natives_task_status(Resource *owner, s32 id)
{
        NativeTask *task = natives_task_of(owner, id);
        if (!task) {
                return -1;
        }
        if (task->handle && task->status < 5) {
                NativeDepth held;
                natives_enter(&held);
                __try {
                        uintptr_t at = natives_object(task->heap, task->handle);
                        task->status = at ? *(const u8 *)(at + 0x12) : -1;
                } __except (EXCEPTION_EXECUTE_HANDLER) {
                        task->status = -1;
                }
                natives_leave(&held);
        }
        return task->status;
}

s32 natives_task_result(Resource *owner, s32 id, u8 *out, u32 room)
{
        NativeTask *task = natives_task_of(owner, id);
        if (!task || natives_task_status(owner, id) != 5) {
                return -1;
        }
        if (task->handle) {
                NativeDepth held;
                natives_enter(&held);
                __try {
                        uintptr_t at = natives_object(task->heap, task->handle);
                        task->status = at ? natives_task_read(task, at, task->result, sizeof task->result, &task->size) : -1;
                        natives_let_go(task->heap, task->handle);
                } __except (EXCEPTION_EXECUTE_HANDLER) {
                        task->status = -1;
                }
                natives_leave(&held);
                task->handle = 0;
        }
        if (task->status != 5) {
                return -1;
        }
        u32 size = task->size < room ? task->size : room;
        memcpy(out, task->result, size);
        return (s32)task->size;
}

bool natives_task_cancel(Resource *owner, s32 id)
{
        NativeTask *task = natives_task_of(owner, id);
        if (!task || !task->source || natives_task_status(owner, id) >= 5) {
                return false;
        }
        bool done = false;
        NativeDepth held;
        natives_enter(&held);
        __try {
                uintptr_t source = natives_object(task->heap, task->source);
                done = source && natives_method(0x1806590, source);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
                done = false;
        }
        natives_leave(&held);
        return done;
}

void natives_task_free(Resource *owner, s32 id)
{
        NativeTask *task = natives_task_of(owner, id);
        if (task) {
                natives_task_drop(task);
        }
}

void natives_tasks_drop(Resource *owner)
{
        for (u32 i = 0; i < sizeof natives_tasks / sizeof *natives_tasks; i++) {
                if (natives_tasks[i].used && natives_tasks[i].owner == owner) {
                        natives_task_drop(&natives_tasks[i]);
                }
        }
}

typedef struct NativeNamed {
        u64 hash;
        const char *space;
        const char *name;
        const char *params;
        const char *result;
} NativeNamed;

#include "ext/natives/natives_names.h"

typedef struct NativeTraced {
        uintptr_t handler;
        u64 hash;
} NativeTraced;

static NativeTraced natives_traced_by[0x2000];
static volatile LONG64 natives_trace_counts[0x2000];
static volatile LONG64 natives_trace_off_tick;
static volatile LONG64 natives_trace_during_tick;
static volatile LONG natives_trace_threads[8];
static volatile LONG64 natives_trace_thread_calls[8];
static size_t natives_traced_count;
static volatile LONG natives_trace_mode;
static u64 natives_trace_hash;
static u64 natives_trace_until;
static u64 natives_trace_calls;
static u64 natives_trace_seen[4096];
static u32 natives_trace_seen_count;
static u32 natives_trace_shown;
static SRWLOCK natives_trace_lock = SRWLOCK_INIT;
static SRWLOCK natives_console_lock = SRWLOCK_INIT;
static char natives_console_lines[8][512];
static size_t natives_console_count;

static const NativeNamed *natives_named_of(u64 hash)
{
        size_t low = 0;
        size_t high = sizeof natives_named / sizeof *natives_named;
        while (low < high) {
                size_t mid = low + (high - low) / 2;
                if (natives_named[mid].hash < hash) {
                        low = mid + 1;
                } else {
                        high = mid;
                }
        }
        return low < sizeof natives_named / sizeof *natives_named && natives_named[low].hash == hash ? &natives_named[low] : NULL;
}

static const NativeNamed *natives_named_find(const char *text, size_t length)
{
        const char *colons = NULL;
        for (size_t i = 0; i + 1 < length && !colons; i++) {
                colons = text[i] == ':' && text[i + 1] == ':' ? text + i : NULL;
        }
        const char *name = colons ? colons + 2 : text;
        size_t name_length = colons ? length - (size_t)(name - text) : length;
        size_t space_length = colons ? (size_t)(colons - text) : 0;
        for (size_t i = 0; i < sizeof natives_named / sizeof *natives_named; i++) {
                const NativeNamed *named = &natives_named[i];
                bool same = strlen(named->name) == name_length && _strnicmp(named->name, name, name_length) == 0;
                if (same && (!colons || (strlen(named->space) == space_length && _strnicmp(named->space, text, space_length) == 0))) {
                        return named;
                }
        }
        return NULL;
}

static u32 natives_joaat(const char *text, size_t length)
{
        u32 hash = 0;
        for (size_t i = 0; i < length; i++) {
                hash += (u8)(text[i] >= 'A' && text[i] <= 'Z' ? text[i] + 32 : text[i]);
                hash += hash << 10;
                hash ^= hash >> 6;
        }
        hash += hash << 3;
        hash ^= hash >> 11;
        hash += hash << 15;
        return hash;
}

static const char *natives_param_next(const char *at, char *type, size_t type_room, char *name, size_t name_room, u32 *bytes, u32 *direction, u32 *objects)
{
        const char *end = strchr(at, ',');
        size_t length = end ? (size_t)(end - at) : strlen(at);
        char field[5][64] = { "", "", "0", "0", "0" };
        size_t which = 0;
        size_t used = 0;
        for (size_t i = 0; i < length; i++) {
                if (at[i] == '|') {
                        which += which < 4;
                        used = 0;
                } else if (used + 1 < sizeof field[which]) {
                        field[which][used++] = at[i];
                        field[which][used] = 0;
                }
        }
        snprintf(type, type_room, "%s", field[0]);
        snprintf(name, name_room, "%s", field[1]);
        *bytes = (u32)strtoul(field[2], NULL, 10);
        *direction = (u32)strtoul(field[3], NULL, 10);
        *objects = (u32)strtoul(field[4], NULL, 10);
        return end ? end + 1 : at + length;
}

static u32 natives_type_cells(const char *type)
{
        return strcmp(type, "Entity") == 0 || strcmp(type, "Vector3") == 0 ? 2 : strcmp(type, "void") == 0 || strcmp(type, "?") == 0 ? 0 : 1;
}

static size_t natives_value(char *out, size_t room, const char *type, const u64 *cells)
{
        float floats[3];
        memcpy(floats, cells, strcmp(type, "Vector3") == 0 ? sizeof floats : sizeof *floats);
        if (strcmp(type, "Entity") == 0) {
                return (size_t)snprintf(out, room, "%016llx%016llx", cells[1], cells[0]);
        }
        if (strcmp(type, "Vector3") == 0) {
                return (size_t)snprintf(out, room, "%.3f %.3f %.3f", floats[0], floats[1], floats[2]);
        }
        if (strcmp(type, "float") == 0) {
                return (size_t)snprintf(out, room, "%g", floats[0]);
        }
        if (strcmp(type, "BOOL") == 0) {
                return (size_t)snprintf(out, room, "%s", (u32)cells[0] ? "true" : "false");
        }
        if (strcmp(type, "int") == 0) {
                return (size_t)snprintf(out, room, "%d", (s32)cells[0]);
        }
        if (strcmp(type, "const char*") == 0) {
                const char *text = (const char *)(uintptr_t)cells[0];
                size_t length = 0;
                while (text && length < 64 && client_readable((uintptr_t)text + length, 1) && text[length]) {
                        length++;
                }
                return text ? (size_t)snprintf(out, room, "\"%.*s\"", (int)length, text) : (size_t)snprintf(out, room, "null");
        }
        return (size_t)snprintf(out, room, "0x%llx", cells[0]);
}

static void natives_describe(char *out, size_t room, const NativeNamed *named, const u64 *args, u32 count)
{
        size_t used = (size_t)snprintf(out, room, "%s(", named ? named->name : "?");
        const char *at = named && strcmp(named->params, "?") != 0 ? named->params : "";
        u32 cell = 0;
        bool first = true;
        while (*at && used < room) {
                char type[32];
                char name[64];
                u32 bytes = 0;
                u32 direction = 0;
                u32 objects = 0;
                at = natives_param_next(at, type, sizeof type, name, sizeof name, &bytes, &direction, &objects);
                u32 cells = natives_type_cells(type);
                if (cell + cells > count) {
                        break;
                }
                used += (size_t)snprintf(out + used, room - used, "%s", first ? "" : ", ");
                if (used < room) {
                        used += natives_value(out + used, room - used, type, args + cell);
                }
                first = false;
                cell += cells;
        }
        for (; cell < count && used < room; cell++) {
                used += (size_t)snprintf(out + used, room - used, "%s0x%llx", first ? "" : ", ", args[cell]);
                first = false;
        }
        if (used < room) {
                snprintf(out + used, room - used, ")");
        }
}

typedef struct NativeHook {
        u8 *at;
        u8 *page;
        u8 original[16];
        u32 length;
        bool on;
} NativeHook;

static NativeHook natives_lock_hook;
static NativeHook natives_handler_hook;

static s64 natives_traced_from(uintptr_t at)
{
        size_t low = 0;
        size_t high = natives_traced_count;
        while (low < high) {
                size_t mid = low + (high - low) / 2;
                if (natives_traced_by[mid].handler <= at) {
                        low = mid + 1;
                } else {
                        high = mid;
                }
        }
        return low > 0 && at - natives_traced_by[low - 1].handler < 0x100 ? (s64)(low - 1) : -1;
}

static void natives_lock_seen(uintptr_t lock, uintptr_t back)
{
        if (lock != natives_base + 0x0AAD44E0 || natives_inside || natives_trace_mode != 2) {
                return;
        }
        s64 at = natives_traced_from(back);
        if (at >= 0) {
                InterlockedIncrement64(&natives_trace_counts[at]);
        }
        DWORD thread = GetCurrentThreadId();
        if (thread != natives_tick_thread) {
                InterlockedIncrement64(&natives_trace_off_tick);
                if (natives_tick_running) {
                        InterlockedIncrement64(&natives_trace_during_tick);
                }
        }
        for (u32 i = 0; i < 8; i++) {
                LONG seen = natives_trace_threads[i];
                if (seen == 0) {
                        seen = InterlockedCompareExchange(&natives_trace_threads[i], (LONG)thread, 0);
                        seen = seen == 0 ? (LONG)thread : seen;
                }
                if (seen == (LONG)thread) {
                        InterlockedIncrement64(&natives_trace_thread_calls[i]);
                        break;
                }
        }
}

static void natives_trace_record(const u64 *args, u32 count, const u64 *results, u32 result_cells)
{
        u64 signature = 0xCBF29CE484222325ull;
        for (u32 i = 0; i < count + result_cells; i++) {
                signature = (signature ^ (i < count ? args[i] : results[i - count])) * 0x100000001B3ull;
        }
        AcquireSRWLockExclusive(&natives_trace_lock);
        natives_trace_calls++;
        bool seen = false;
        for (u32 i = 0; i < natives_trace_seen_count && !seen; i++) {
                seen = natives_trace_seen[i] == signature;
        }
        bool show = !seen && natives_trace_shown < 200;
        if (!seen && natives_trace_seen_count < sizeof natives_trace_seen / sizeof *natives_trace_seen) {
                natives_trace_seen[natives_trace_seen_count++] = signature;
        }
        natives_trace_shown += show;
        u32 shown = natives_trace_shown;
        ReleaseSRWLockExclusive(&natives_trace_lock);
        if (!show) {
                return;
        }
        const NativeNamed *named = natives_named_of(natives_trace_hash);
        char line[1024];
        natives_describe(line, sizeof line, named, args, count);
        size_t used = strlen(line);
        if (named && result_cells && used < sizeof line) {
                used += (size_t)snprintf(line + used, sizeof line - used, " -> ");
                if (used < sizeof line) {
                        natives_value(line + used, sizeof line - used, named->result, results);
                }
        }
        s64 frame = 0;
        s64 thread = 0;
        if (natives_frame(&frame, &thread)) {
                client_log(LOG_INFO, "Trace: %s, script thread %lld", line, thread);
        } else {
                client_log(LOG_INFO, "Trace: %s", line);
        }
        if (shown == 200) {
                client_log(LOG_INFO, "Trace: 200 different calls are shown, the rest are counted; trace stop ends the trace");
        }
}

static void natives_traced(NativeContext *context, uintptr_t trampoline)
{
        if (natives_trace_mode != 1 || natives_inside || context->count < 0) {
                ((NativeHandler)trampoline)(context);
                return;
        }
        u64 args[32];
        u32 count = context->count < 32 ? (u32)context->count : 32;
        memcpy(args, context->args, (size_t)count * 8);
        ((NativeHandler)trampoline)(context);
        const NativeNamed *named = natives_named_of(natives_trace_hash);
        u32 result_cells = named ? natives_type_cells(named->result) : 0;
        u64 results[2] = { 0, 0 };
        memcpy(results, context->results, (size_t)result_cells * 8);
        natives_trace_record(args, count, results, result_cells);
}

static int natives_traced_order(const void *left, const void *right)
{
        uintptr_t a = ((const NativeTraced *)left)->handler;
        uintptr_t b = ((const NativeTraced *)right)->handler;
        return a < b ? -1 : a > b;
}

void natives_trace_prepare(void)
{
        natives_traced_count = 0;
        for (size_t slot = 0; slot < sizeof natives_hashes / sizeof *natives_hashes && natives_traced_count < sizeof natives_traced_by / sizeof *natives_traced_by; slot++) {
                if (natives_hashes[slot]) {
                        natives_traced_by[natives_traced_count++] = (NativeTraced){ natives_handlers[slot], natives_hashes[slot] };
                }
        }
        qsort(natives_traced_by, natives_traced_count, sizeof *natives_traced_by, natives_traced_order);
}

static u32 natives_prologue(const u8 *code)
{
        u32 at = 0;
        while (at < 5) {
                const u8 *c = code + at;
                if (c[0] >= 0x50 && c[0] <= 0x57) {
                        at += 1;
                } else if (c[0] == 0x41 && c[1] >= 0x50 && c[1] <= 0x57) {
                        at += 2;
                } else if (c[0] == 0x48 && c[1] == 0x83 && c[2] == 0xEC) {
                        at += 4;
                } else if (c[0] == 0x48 && c[1] == 0x81 && c[2] == 0xEC) {
                        at += 7;
                } else if (c[0] == 0x83 && c[1] == 0x79 && c[2] == 0x10 && c[3] == 0x00) {
                        at += 4;
                } else {
                        return 0;
                }
        }
        return at;
}

static bool natives_patch(u8 *at, const u8 *bytes, u32 length)
{
        DWORD me = GetCurrentThreadId();
        DWORD process = GetCurrentProcessId();
        for (u32 attempt = 0; attempt < 20; attempt++) {
                static HANDLE threads[4096];
                u32 count = 0;
                HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
                THREADENTRY32 entry = { .dwSize = sizeof entry };
                for (BOOL more = snapshot != INVALID_HANDLE_VALUE && Thread32First(snapshot, &entry); more && count < 4096; more = Thread32Next(snapshot, &entry)) {
                        if (entry.th32OwnerProcessID != process || entry.th32ThreadID == me) {
                                continue;
                        }
                        HANDLE thread = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT, FALSE, entry.th32ThreadID);
                        if (thread && SuspendThread(thread) != (DWORD)-1) {
                                threads[count++] = thread;
                        } else if (thread) {
                                CloseHandle(thread);
                        }
                }
                if (snapshot != INVALID_HANDLE_VALUE) {
                        CloseHandle(snapshot);
                }
                bool clear = true;
                for (u32 i = 0; i < count && clear; i++) {
                        _Alignas(16) CONTEXT context = { .ContextFlags = CONTEXT_CONTROL };
                        clear = GetThreadContext(threads[i], &context) && (context.Rip <= (DWORD64)(uintptr_t)at || context.Rip >= (DWORD64)(uintptr_t)(at + length));
                }
                DWORD old = 0;
                bool written = clear && VirtualProtect(at, length, PAGE_EXECUTE_READWRITE, &old);
                if (written) {
                        memcpy(at, bytes, length);
                        VirtualProtect(at, length, old, &old);
                        FlushInstructionCache(GetCurrentProcess(), at, length);
                }
                for (u32 i = 0; i < count; i++) {
                        ResumeThread(threads[i]);
                        CloseHandle(threads[i]);
                }
                if (written || clear) {
                        return written;
                }
                Sleep(1);
        }
        return false;
}

static const char *natives_hook_on(NativeHook *hook, u8 *at, const u8 *stub, size_t stub_size, uintptr_t function, bool unwind)
{
        u32 length = natives_prologue(at);
        if (!length) {
                return "its first instructions aren't ones the hook can move";
        }
        u8 *page = hook->at == at ? hook->page : client_page_near(at);
        s64 jump = page ? (s64)(intptr_t)page - (s64)(intptr_t)(at + 5) : 0;
        if (!page || jump != (s32)jump) {
                return "no memory near the game code was free";
        }
        if (page != hook->page) {
                memcpy(page, stub, stub_size);
                memcpy(page + 0x80, at, length);
                static const u8 back[] = { 0xFF, 0x25, 0x00, 0x00, 0x00, 0x00 };
                u64 resume = (u64)(uintptr_t)(at + length);
                u64 trampoline = (u64)(uintptr_t)(page + 0x80);
                u64 target = (u64)function;
                memcpy(page + 0x80 + length, back, sizeof back);
                memcpy(page + 0x80 + length + sizeof back, &resume, sizeof resume);
                memcpy(page + 0x100, &trampoline, sizeof trampoline);
                memcpy(page + 0x108, &target, sizeof target);
                if (unwind) {
                        static const u8 info[] = { 0x01, 0x0A, 0x05, 0x00, 0x0A, 0x42, 0x06, 0x90, 0x04, 0x80, 0x02, 0x20, 0x01, 0x10, 0x00, 0x00 };
                        memcpy(page + 0x120, info, sizeof info);
                        RUNTIME_FUNCTION *functions = (RUNTIME_FUNCTION *)(page + 0x140);
                        functions[0] = (RUNTIME_FUNCTION){ .BeginAddress = 0, .EndAddress = (DWORD)stub_size, .UnwindData = 0x120 };
                        RtlAddFunctionTable(functions, 1, (DWORD64)(uintptr_t)page);
                }
                DWORD old = 0;
                VirtualProtect(page, 0x1000, PAGE_EXECUTE_READ, &old);
                FlushInstructionCache(GetCurrentProcess(), page, 0x1000);
                hook->page = page;
        }
        hook->at = at;
        hook->length = length;
        memcpy(hook->original, at, length);
        u8 patched[16];
        s32 relative = (s32)jump;
        patched[0] = 0xE9;
        memcpy(patched + 1, &relative, sizeof relative);
        memset(patched + 5, 0xCC, length - 5);
        if (!natives_patch(at, patched, length)) {
                return "the game code couldn't be changed while the game threads were paused";
        }
        hook->on = true;
        return NULL;
}

static void natives_hook_off(NativeHook *hook)
{
        if (hook->on && natives_patch(hook->at, hook->original, hook->length)) {
                hook->on = false;
        } else if (hook->on) {
                client_log(LOG_WARN, "Trace: the game code at 0x%llx couldn't be put back yet, so it stays watched and the watch does nothing", (unsigned long long)(uintptr_t)hook->at);
        }
}

static int natives_count_order(const void *left, const void *right)
{
        u64 a = (u64)natives_trace_counts[*(const u32 *)left];
        u64 b = (u64)natives_trace_counts[*(const u32 *)right];
        return a > b ? -1 : a < b;
}

static void natives_trace_report(void)
{
        static u32 order[sizeof natives_traced_by / sizeof *natives_traced_by];
        u64 total = 0;
        u32 called = 0;
        for (u32 i = 0; i < natives_traced_count; i++) {
                order[i] = i;
                total += (u64)natives_trace_counts[i];
                called += natives_trace_counts[i] != 0;
        }
        qsort(order, natives_traced_count, sizeof *order, natives_count_order);
        client_log(LOG_INFO, "Trace: game scripts made %llu native calls to %u natives", total, called);
        client_log(LOG_INFO, "Trace: %lld of the calls came from OS threads other than the scripthook tick thread %lu, %lld of them while the scripthook ticked", (long long)natives_trace_off_tick, natives_tick_thread, (long long)natives_trace_during_tick);
        for (u32 i = 0; i < 8 && natives_trace_threads[i]; i++) {
                client_log(LOG_INFO, "Trace: OS thread %ld made %lld calls", (long)natives_trace_threads[i], (long long)natives_trace_thread_calls[i]);
        }
        for (u32 i = 0; i < natives_traced_count && i < 40 && natives_trace_counts[order[i]]; i++) {
                const NativeNamed *named = natives_named_of(natives_traced_by[order[i]].hash);
                client_log(LOG_INFO, "Trace: %10lld %s::%s", (long long)natives_trace_counts[order[i]], named ? named->space : "?", named ? named->name : "?");
        }
}

static void natives_trace_stop(void)
{
        LONG mode = InterlockedExchange(&natives_trace_mode, 0);
        if (mode == 1) {
                natives_hook_off(&natives_handler_hook);
                const NativeNamed *named = natives_named_of(natives_trace_hash);
                AcquireSRWLockExclusive(&natives_trace_lock);
                u64 calls = natives_trace_calls;
                u32 ways = natives_trace_seen_count;
                ReleaseSRWLockExclusive(&natives_trace_lock);
                client_log(LOG_INFO, "Trace: %s was called %llu times by game scripts, %u different ways", named ? named->name : "?", calls, ways);
        } else if (mode == 2) {
                natives_hook_off(&natives_lock_hook);
                natives_trace_report();
        }
}

static const char *natives_trace_command(const char *text)
{
        while (*text == ' ') {
                text++;
        }
        size_t length = strlen(text);
        while (length && text[length - 1] == ' ') {
                length--;
        }
        if (!natives_traced_count) {
                return "trace isn't ready: no native handlers were found";
        }
        if (length == 4 && _strnicmp(text, "stop", 4) == 0) {
                if (!natives_trace_mode) {
                        return "trace: nothing is being traced";
                }
                natives_trace_stop();
                return NULL;
        }
        if (length >= 5 && _strnicmp(text, "count", 5) == 0 && (length == 5 || text[5] == ' ')) {
                u32 seconds = length > 5 ? (u32)strtoul(text + 6, NULL, 10) : 10;
                if (seconds < 1 || seconds > 60) {
                        return "trace count takes the seconds to count, from 1 to 60, e.g. trace count 10";
                }
                natives_trace_stop();
                for (u32 i = 0; i < natives_traced_count; i++) {
                        natives_trace_counts[i] = 0;
                }
                natives_trace_off_tick = 0;
                natives_trace_during_tick = 0;
                for (u32 i = 0; i < 8; i++) {
                        natives_trace_threads[i] = 0;
                        natives_trace_thread_calls[i] = 0;
                }
                static const u8 stub[] = { 0x51, 0x52, 0x41, 0x50, 0x41, 0x51, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x8B, 0x54, 0x24, 0x48, 0xFF, 0x15, 0xF3, 0x00, 0x00, 0x00, 0x48, 0x83, 0xC4, 0x28, 0x41, 0x59, 0x41, 0x58, 0x5A, 0x59, 0xFF, 0x25, 0xDB, 0x00, 0x00, 0x00 };
                natives_trace_until = GetTickCount64() + (u64)seconds * 1000;
                InterlockedExchange(&natives_trace_mode, 2);
                const char *why = natives_hook_on(&natives_lock_hook, (u8 *)(natives_base + 0x4B40), stub, sizeof stub, (uintptr_t)natives_lock_seen, true);
                if (why) {
                        InterlockedExchange(&natives_trace_mode, 0);
                        client_log(LOG_WARN, "Trace: the native lock can't be watched: %s", why);
                        return NULL;
                }
                client_log(LOG_INFO, "Trace: counting the natives game scripts call for %u s", seconds);
                return NULL;
        }
        const NativeNamed *named = length ? natives_named_find(text, length) : NULL;
        if (!named) {
                return "trace takes a native name, count [seconds] or stop, e.g. trace GET_ENTITY_COORDS";
        }
        uintptr_t handler = 0;
        for (u32 i = 0; i < natives_traced_count && !handler; i++) {
                handler = natives_traced_by[i].hash == named->hash ? natives_traced_by[i].handler : 0;
        }
        if (!handler) {
                return "trace: that native has no handler in this game";
        }
        natives_trace_stop();
        AcquireSRWLockExclusive(&natives_trace_lock);
        natives_trace_hash = named->hash;
        natives_trace_calls = 0;
        natives_trace_seen_count = 0;
        natives_trace_shown = 0;
        ReleaseSRWLockExclusive(&natives_trace_lock);
        static const u8 stub[] = { 0x48, 0x8B, 0x15, 0xF9, 0x00, 0x00, 0x00, 0xFF, 0x25, 0xFB, 0x00, 0x00, 0x00 };
        InterlockedExchange(&natives_trace_mode, 1);
        const char *why = natives_hook_on(&natives_handler_hook, (u8 *)handler, stub, sizeof stub, (uintptr_t)natives_traced, false);
        if (why) {
                InterlockedExchange(&natives_trace_mode, 0);
                client_log(LOG_WARN, "Trace: %s can't be watched: %s", named->name, why);
                return NULL;
        }
        client_log(LOG_INFO, "Trace: logging the different calls game scripts make to %s::%s", named->space, named->name);
        return NULL;
}

static void natives_search(const char *filter)
{
        while (*filter == ' ') {
                filter++;
        }
        size_t length = strlen(filter);
        u32 found = 0;
        for (size_t i = 0; i < sizeof natives_named / sizeof *natives_named; i++) {
                const NativeNamed *named = &natives_named[i];
                char full[160];
                snprintf(full, sizeof full, "%s::%s", named->space, named->name);
                bool match = length == 0;
                for (size_t k = 0; full[k] && !match; k++) {
                        match = _strnicmp(full + k, filter, length) == 0;
                }
                if (!match) {
                        continue;
                }
                found++;
                if (found > 40) {
                        continue;
                }
                char line[1024];
                size_t used = (size_t)snprintf(line, sizeof line, "%s(", full);
                const char *at = strcmp(named->params, "?") != 0 ? named->params : "";
                bool first = true;
                while (*at && used < sizeof line) {
                        char type[32];
                        char name[64];
                        u32 bytes = 0;
                        u32 direction = 0;
                        u32 objects = 0;
                        at = natives_param_next(at, type, sizeof type, name, sizeof name, &bytes, &direction, &objects);
                        used += (size_t)snprintf(line + used, sizeof line - used, "%s%s %s", first ? "" : ", ", type, name);
                        first = false;
                }
                if (used < sizeof line) {
                        snprintf(line + used, sizeof line - used, "%s) -> %s", strcmp(named->params, "?") == 0 ? "?" : "", named->result);
                }
                client_log(LOG_INFO, "Natives: %s", line);
        }
        if (found > 40) {
                client_log(LOG_INFO, "Natives: %u more match, so the filter can be narrowed", found - 40);
        } else if (!found) {
                client_log(LOG_INFO, "Natives: no native matches \"%s\"", filter);
        }
}

bool natives_console_request(const char *line)
{
        AcquireSRWLockExclusive(&natives_console_lock);
        bool queued = natives_console_count < sizeof natives_console_lines / sizeof *natives_console_lines;
        if (queued) {
                snprintf(natives_console_lines[natives_console_count++], sizeof *natives_console_lines, "%s", line);
        }
        ReleaseSRWLockExclusive(&natives_console_lock);
        return queued;
}

static size_t natives_tokens(const char *line, char tokens[40][256])
{
        size_t count = 0;
        const char *at = line;
        while (*at && count < 40) {
                while (*at == ' ') {
                        at++;
                }
                if (!*at) {
                        break;
                }
                bool quoted = *at == '"';
                at += quoted;
                size_t used = 0;
                while (*at && (quoted ? *at != '"' : *at != ' ')) {
                        if (used + 1 < 256) {
                                tokens[count][used++] = *at;
                        }
                        at++;
                }
                at += quoted && *at == '"';
                tokens[count++][used] = 0;
        }
        return count;
}

static bool natives_parse(const char *type, char tokens[40][256], size_t count, size_t *next, u64 *cells)
{
        size_t at = *next;
        char *end = NULL;
        if (strcmp(type, "Vector3") == 0) {
                if (at + 3 > count) {
                        return false;
                }
                float xyz[3];
                for (int k = 0; k < 3; k++) {
                        xyz[k] = strtof(tokens[at + k], &end);
                        if (end == tokens[at + k] || *end) {
                                return false;
                        }
                }
                cells[0] = 0;
                cells[1] = 0;
                memcpy(cells, xyz, sizeof xyz);
                *next = at + 3;
                return true;
        }
        if (at >= count) {
                return false;
        }
        const char *token = tokens[at];
        *next = at + 1;
        if (strcmp(type, "Entity") == 0) {
                if (_stricmp(token, "me") == 0) {
                        u64 results[4] = { 0, 0, 0, 0 };
                        bool done = natives_call(0x6471F11FF69D8A77ull, NULL, 0, results);
                        cells[0] = results[0];
                        cells[1] = results[1];
                        return done;
                }
                if (strcmp(token, "0") == 0) {
                        cells[0] = 0;
                        cells[1] = 0;
                        return true;
                }
                if (strlen(token) != 32) {
                        return false;
                }
                char high[17];
                memcpy(high, token, 16);
                high[16] = 0;
                cells[1] = strtoull(high, &end, 16);
                if (*end) {
                        return false;
                }
                cells[0] = strtoull(token + 16, &end, 16);
                return !*end;
        }
        if (strcmp(type, "float") == 0) {
                float value = strtof(token, &end);
                cells[0] = 0;
                memcpy(cells, &value, sizeof value);
                return end != token && !*end;
        }
        if (strcmp(type, "BOOL") == 0) {
                bool yes = _stricmp(token, "true") == 0 || strcmp(token, "1") == 0;
                cells[0] = yes;
                return yes || _stricmp(token, "false") == 0 || strcmp(token, "0") == 0;
        }
        if (token[0] == '#') {
                cells[0] = natives_joaat(token + 1, strlen(token + 1));
                return true;
        }
        if (_stricmp(token, "true") == 0 || _stricmp(token, "false") == 0) {
                cells[0] = _stricmp(token, "true") == 0;
                return true;
        }
        u64 value = token[0] == '-' ? (u64)strtoll(token, &end, 0) : strtoull(token, &end, 0);
        cells[0] = strcmp(type, "int") == 0 ? (u64)(u32)value : value;
        return end != token && !*end;
}

static void natives_console_run(const char *line)
{
        static char tokens[40][256];
        size_t count = natives_tokens(line, tokens);
        const NativeNamed *named = count ? natives_named_find(tokens[0], strlen(tokens[0])) : NULL;
        if (!named) {
                client_log(LOG_INFO, "Native: no native is named %s, natives <filter> searches them", count ? tokens[0] : "");
                return;
        }
        if (strcmp(named->params, "?") == 0) {
                client_log(LOG_INFO, "Native: the arguments of %s aren't known, so the console can't call it", named->name);
                return;
        }
        if (natives_is_async(named->hash)) {
                client_log(LOG_INFO, "Native: %s is an async native, and the console calls the others only", named->name);
                return;
        }
        _Alignas(16) u64 cells[32] = { 0 };
        static _Alignas(16) u8 held[8][256];
        static char texts[8][256];
        char pointee[8][32];
        u32 held_cell[8];
        u32 held_bytes[8];
        u32 helds = 0;
        u32 text_count = 0;
        u32 cell = 0;
        size_t next = 1;
        const char *at = named->params;
        const char *problem = NULL;
        while (*at && !problem) {
                char type[32];
                char name[64];
                u32 bytes = 0;
                u32 direction = 0;
                u32 objects = 0;
                at = natives_param_next(at, type, sizeof type, name, sizeof name, &bytes, &direction, &objects);
                size_t type_length = strlen(type);
                bool pointer = type_length && (type[type_length - 1] == '*' || type[type_length - 1] == '&') && strcmp(type, "const char*") != 0;
                if (cell + natives_type_cells(type) > 32) {
                        problem = "takes more argument cells than a native call carries";
                } else if (strcmp(type, "const char*") == 0) {
                        if (next >= count || text_count == 8) {
                                problem = "needs a text for one of its arguments";
                        } else {
                                snprintf(texts[text_count], sizeof texts[text_count], "%s", tokens[next++]);
                                cells[cell++] = (u64)(uintptr_t)texts[text_count++];
                        }
                } else if (pointer) {
                        if (!bytes || objects || helds == 8) {
                                problem = "has a pointer whose size the game uses isn't verified, so the console doesn't call it";
                                break;
                        }
                        snprintf(pointee[helds], sizeof pointee[helds], "%.*s", (int)(type_length - 1), type);
                        if (strcmp(pointee[helds], "Any") == 0) {
                                snprintf(pointee[helds], sizeof pointee[helds], "bytes");
                        }
                        memset(held[helds], 0, sizeof held[helds]);
                        if (strcmp(pointee[helds], "bytes") == 0 && bytes == 16) {
                                snprintf(pointee[helds], sizeof pointee[helds], "Entity");
                        }
                        if (direction & 1) {
                                u64 start[2] = { 0, 0 };
                                if (!natives_parse(strcmp(pointee[helds], "bytes") == 0 ? "Any" : pointee[helds], tokens, count, &next, start)) {
                                        problem = "needs the start value of a pointer it reads";
                                        break;
                                }
                                memcpy(held[helds], start, bytes < sizeof start ? bytes : sizeof start);
                        }
                        held_cell[helds] = cell;
                        held_bytes[helds] = bytes;
                        cells[cell++] = (u64)(uintptr_t)held[helds++];
                } else if (!natives_parse(type, tokens, count, &next, cells + cell)) {
                        problem = "was given an argument it can't read";
                } else {
                        cell += natives_type_cells(type);
                }
        }
        if (!problem && next < count) {
                problem = "was given more arguments than it takes";
        }
        if (problem) {
                client_log(LOG_INFO, "Native: %s %s; natives %s shows what it takes", named->name, problem, named->name);
                return;
        }
        u64 results[4] = { 0, 0, 0, 0 };
        char text[1024];
        natives_describe(text, sizeof text, named, cells, cell);
        if (!natives_call(named->hash, cells, cell, results)) {
                client_log(LOG_INFO, "Native: %s didn't run (it faulted, or isn't found in this game)", text);
                return;
        }
        size_t used = strlen(text);
        if (natives_type_cells(named->result) && used < sizeof text) {
                used += (size_t)snprintf(text + used, sizeof text - used, " -> ");
                if (used < sizeof text) {
                        used += natives_value(text + used, sizeof text - used, named->result, results);
                }
        }
        for (u32 k = 0; k < helds && used < sizeof text; k++) {
                used += (size_t)snprintf(text + used, sizeof text - used, "; cell %u = ", held_cell[k]);
                if (strcmp(pointee[k], "bytes") == 0) {
                        for (u32 b = 0; b < held_bytes[k] && b < 32 && used < sizeof text; b++) {
                                used += (size_t)snprintf(text + used, sizeof text - used, "%02x", held[k][b]);
                        }
                } else if (used < sizeof text) {
                        used += natives_value(text + used, sizeof text - used, pointee[k], (const u64 *)held[k]);
                }
        }
        client_log(LOG_INFO, "Native: %s", text);
}

typedef bool (*NativeProgramSeen)(u32 hash, u8 *program, void *user);

static u8 *natives_program_at(const u8 *store, u32 index)
{
        const u8 *pool = store - 0xB0;
        const u8 *used = *(const u8 *const *)(pool + 0x60);
        if (index == 0x3FFFFF || !used || !((used[index >> 3] >> (index & 7)) & 1)) {
                return NULL;
        }
        const u8 *slot = *(const u8 *const *)(pool + 0x38) + (u32)(index * *(const u32 *)(pool + 0x40));
        u8 *program = *(u8 *const *)slot;
        return program && *(const u16 *)(program + 0x18) == 111 ? program : NULL;
}

static u32 natives_programs(NativeProgramSeen seen, void *user)
{
        const u8 *store = natives_scripts_known ? *(const u8 *const *)(natives_base + 0x6C32280) : NULL;
        if (!store || (*(const uintptr_t *const *)store)[3] != natives_base + 0x52FFC80) {
                return 0;
        }
        const u32 *buckets = *(const u32 *const *)(store - 0x20);
        u32 bucket_count = *(const u32 *)(store - 0x18);
        const u8 *entries = *(const u8 *const *)(store - 0x30);
        u32 found = 0;
        for (u32 b = 0; buckets && entries && b < bucket_count && b < 0x100000; b++) {
                u32 at = buckets[b];
                for (u32 steps = 0; at != 0xFFFFFFFF && steps < 0x10000; steps++) {
                        const u8 *entry = entries + (size_t)at * 12;
                        u8 *program = natives_program_at(store, *(const u32 *)(entry + 4) & 0x3FFFFF);
                        if (program) {
                                found++;
                                if (seen && !seen(*(const u32 *)entry, program, user)) {
                                        return found;
                                }
                        }
                        at = *(const u32 *)(entry + 8);
                }
        }
        return found;
}

static bool natives_program_match(u32 hash, u8 *program, void *user)
{
        u8 **found = user;
        if (hash == *(const u32 *)found[1]) {
                found[0] = program;
                return false;
        }
        return true;
}

static u8 *natives_program_find(u32 hash)
{
        u8 *found[2] = { NULL, (u8 *)&hash };
        __try {
                natives_programs(natives_program_match, found);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
                found[0] = NULL;
        }
        return found[0];
}

static bool natives_program_show(u32 hash, u8 *program, void *user)
{
        u32 *wanted = user;
        if (!wanted[0] || wanted[0] == hash) {
                wanted[1]++;
                client_log(LOG_INFO, "Scripts: 0x%08X at 0x%llx, %u types, %u imports, %u bytes of globals", hash, (unsigned long long)(uintptr_t)program, *(const u32 *)(program + 0x2C), *(const u32 *)(program + 0x144), *(const u32 *)(program + 0x128));
        }
        return true;
}

static void natives_scripts_list(const char *filter)
{
        while (*filter == ' ') {
                filter++;
        }
        size_t length = strlen(filter);
        while (length && filter[length - 1] == ' ') {
                length--;
        }
        u32 wanted[2] = { 0, 0 };
        if (length > 2 && filter[0] == '0' && (filter[1] == 'x' || filter[1] == 'X')) {
                wanted[0] = (u32)strtoul(filter, NULL, 16);
        } else if (length) {
                wanted[0] = natives_joaat(filter, length);
        }
        if (!natives_scripts_known) {
                client_log(LOG_INFO, "Scripts: the game program store isn't where build 930.048.020 has it");
                return;
        }
        u32 found = 0;
        bool faulted = false;
        __try {
                found = natives_programs(natives_program_show, wanted);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
                faulted = true;
        }
        if (faulted) {
                client_log(LOG_INFO, "Scripts: the program store changed while it was read, so the list is cut short");
        }
        client_log(LOG_INFO, "Scripts: %u of %u loaded programs shown", wanted[1], found);
}

s32 natives_script_call(u32 hash, u32 offset, const u64 *args, u32 argc, u64 *results, u32 retc)
{
        uintptr_t block = natives_scripts_known ? natives_block() : 0;
        u8 *thread = block ? *(u8 **)(block + 0x1478) : NULL;
        if (!thread || !natives_own || *(u8 **)(thread + 0x8) != natives_own || argc > 32 || retc > 32 || (s32)offset < 0) {
                return -2;
        }
        uintptr_t frames = *(uintptr_t *)(thread + 0x40);
        uintptr_t frame = *(uintptr_t *)(thread + 0x48);
        uintptr_t frames_end = *(uintptr_t *)(thread + 0x58);
        uintptr_t locals = *(uintptr_t *)(thread + 0x68);
        uintptr_t locals_top = *(uintptr_t *)(thread + 0x70);
        uintptr_t locals_end = *(uintptr_t *)(thread + 0x78);
        uintptr_t stack = *(uintptr_t *)(thread + 0x80);
        uintptr_t stack_end = *(uintptr_t *)(thread + 0x88);
        uintptr_t stack_top = *(uintptr_t *)(thread + 0x90);
        bool laid_out = frames && locals && stack && frame + 0x38 >= frames && locals <= locals_top && locals_top <= locals_end && stack <= stack_top && stack_top <= stack_end;
        if (!laid_out || frame + 56 >= frames_end || locals_top + 32 > locals_end || stack_top + (uintptr_t)argc * 8 > stack_end) {
                return -2;
        }
        u8 *program = natives_program_find(hash);
        if (!program) {
                return 0;
        }
        u8 state = thread[0x10];
        uintptr_t bottom = *(uintptr_t *)(thread + 0x50);
        u32 depth = *(u32 *)(thread + 0x60);
        u32 calls = *(u32 *)(block + 0xF30);
        u32 over = *(u32 *)(block + 0xF34);
        _Alignas(16) u64 cells[32];
        memcpy(cells, args, (size_t)argc * 8);
        memset(results, 0, (size_t)retc * 8);
        s32 status = 1;
        thread[0x10] = 1;
        __try {
                if (!*(u8 *)(block + 0xF48)) {
                        *(u8 *)(block + 0xF48) = 1;
                        u64 head;
                        do {
                                head = *(volatile u64 *)(natives_base + 0x98C1980);
                        } while ((u64)InterlockedCompareExchange64((volatile LONG64 *)(natives_base + 0x98C1980), (LONG64)(block + 0xB30), (LONG64)head) != head);
                        *(u64 *)(block + 0xF40) = head;
                }
                *(u32 *)(block + 0xF38) = *(const u32 *)(*(u8 **)(thread + 0x8) + 0x348);
                *(u32 *)(thread + 0x60) += 1;
                u64 *pushed = *(u64 **)(thread + 0x90);
                memcpy(pushed, cells, (size_t)argc * 8);
                *(u64 **)(thread + 0x90) = pushed + argc;
                ((void (*)(u8 *, u8 *, u32))(natives_base + 0x3DE2390))(thread, program, offset);
                uintptr_t outer = *(uintptr_t *)(thread + 0x50);
                *(uintptr_t *)(thread + 0x50) = *(uintptr_t *)(thread + 0x48);
                u8 *running = *(u8 **)(block + 0x1478);
                *(u8 **)(block + 0x1478) = thread;
                ((void (*)(u8 *))(natives_base + 0x3DE2550))(thread);
                *(u8 **)(block + 0x1478) = running;
                *(uintptr_t *)(thread + 0x50) = outer;
                u64 *top = *(u64 **)(thread + 0x90);
                u64 returned = (u64)((u8 *)top - (u8 *)pushed);
                if (top != pushed && thread[0x10] == 2) {
                        memcpy(results, pushed, (size_t)(returned >> 3 <= retc ? returned : (u64)retc * 8));
                        *(u64 **)(thread + 0x90) = pushed;
                }
                *(u32 *)(thread + 0x60) -= 1;
                status = thread[0x10] == 2 ? 1 : -1;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
                status = -3;
        }
        if (status != 1) {
                *(uintptr_t *)(thread + 0x48) = frame;
                *(uintptr_t *)(thread + 0x50) = bottom;
                *(u32 *)(thread + 0x60) = depth;
                *(uintptr_t *)(thread + 0x70) = locals_top;
                *(uintptr_t *)(thread + 0x90) = stack_top;
                *(u32 *)(block + 0xF30) = calls;
                *(u32 *)(block + 0xF34) = over;
                *(u8 **)(block + 0x1478) = thread;
        }
        thread[0x10] = state;
        return status;
}

static const u8 natives_vm_length[0x212] = {
        0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x02, 0x01, 0x02, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x02, 0x01, 0x01,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x04, 0x04,
        0x08, 0x04, 0x10, 0x01, 0x04, 0x00, 0x01, 0x01, 0xFF, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x02, 0x01, 0xFF, 0x01, 0xFF, 0xFF, 0x01, 0x01,
        0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x03, 0xFF, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x02, 0x01, 0xFF, 0x02, 0xFF, 0xFF, 0xFF, 0x02,
        0x03, 0x02, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x02, 0x02, 0xFF, 0x01, 0xFF, 0x01, 0x01, 0x01, 0x02, 0x01, 0x01, 0x01, 0x01, 0x01, 0x02, 0x02,
        0x02, 0xFF, 0xFF, 0xFF, 0x02, 0x03, 0x05, 0x05, 0x00, 0x01, 0x01, 0x01, 0x02, 0x05, 0x03, 0x06, 0x04, 0x03, 0x02, 0x06, 0x04, 0x05, 0x02, 0x01,
        0x00, 0x00, 0x01, 0x01, 0x00, 0x01, 0x04, 0x05, 0x00, 0x04, 0x00, 0x00, 0x04, 0x01, 0x08, 0x04, 0x01, 0x04, 0x04, 0x01, 0x04, 0x04, 0x04, 0x04,
        0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0xFF, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04,
        0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0x00, 0xFF, 0xFF, 0xFF, 0x00,
        0x00, 0x00, 0xFF, 0xFF, 0xFF, 0x00, 0xFF, 0xFF, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x02, 0x08, 0xFF, 0xFF, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0x00, 0xFF, 0x01, 0x01, 0x01, 0x01,
        0xFF, 0x00, 0x01, 0x01, 0x01, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0x00, 0xFF, 0xFF, 0x00, 0xFF,
        0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0x00, 0x00, 0xFF,
        0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF,
        0x00, 0x00, 0xFF, 0xFF, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0x00, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
        0xFF, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0x00, 0x02, 0x02, 0x02, 0x01, 0x04, 0x00, 0x02, 0x05, 0x04, 0x01, 0x02, 0x02, 0x04, 0x00, 0x00, 0xFF, 0x00,
        0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x04, 0xFF, 0xFF, 0xFF, 0xFF, 0x02, 0x02, 0xFF, 0x02, 0x02,
        0x02, 0x04, 0x02, 0xFF, 0xFF, 0xFF, 0xFF, 0x04, 0xFF, 0xFF, 0xFF, 0x02, 0xFF, 0xFF, 0x02, 0xFF, 0x04, 0x02, 0xFF, 0x05, 0xFF, 0xFF, 0x05, 0x05,
        0x07, 0x05, 0x02, 0x02, 0x02, 0x02, 0x02, 0x04, 0x02, 0xFF, 0x02, 0xFF, 0xFF, 0x04, 0x05, 0xFF, 0x05, 0x05, 0x07, 0xFF, 0x05, 0xFF, 0xFF, 0x05,
        0x05, 0xFF, 0xFF, 0x07, 0xFF, 0x04, 0x04, 0x04, 0x04, 0xFF, 0xFF, 0xFF, 0x01, 0xFF, 0x01, 0xFF, 0x01, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
        0x00, 0x00, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0xFF, 0xFF, 0x01, 0x01, 0x05, 0xFF, 0x02,
        0xFF, 0x0C, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
        0xFF, 0xFF,
};

static u8 *natives_script_hook_page;

static u8 natives_vm_operand(const u8 *code, u32 pc, u32 index)
{
        static const u8 mask[8] = { 0x85, 0x94, 0xA7, 0xB6, 0xC1, 0xD0, 0xE3, 0xF2 };
        return (u8)((code[pc + 2 + index] ^ mask[index]) * 0x6D);
}

static u32 natives_vm_case(const u8 *code, u32 pc)
{
        u16 raw = 0;
        memcpy(&raw, code + pc, 2);
        return (u16)(raw * 0x3315);
}

static bool natives_vm_entry(u32 kind)
{
        return kind == 0x83 || kind == 0x84 || kind == 0x18E;
}

static bool natives_vm_lands(u32 pc, s32 relative, u32 offset)
{
        s64 target = (s64)pc + 2 + relative;
        return target > (s64)offset && target < (s64)offset + 14;
}

static const char *natives_script_hook_check(const u8 *program, u32 offset, u32 *argc)
{
        const u8 *code = *(const u8 *const *)(program + 0xE8);
        u32 size = *(const u32 *)(program + 0xF8);
        const u8 *pool = *(const u8 *const *)(program + 0xF0);
        u32 pool_size = *(const u32 *)(program + 0xFC);
        if (!code || offset > size || size - offset < 16) {
                return "that offset is outside the program's code";
        }
        u32 kind = natives_vm_case(code, offset);
        if (!natives_vm_entry(kind)) {
                return "that offset isn't the start of a function";
        }
        u8 first = natives_vm_operand(code, offset, 0);
        *argc = kind == 0x18E ? first : first >> 4u;
        u32 pc = offset;
        while (pc + 2 <= size) {
                kind = natives_vm_case(code, pc);
                if (pc != offset && (natives_vm_entry(kind) || kind == 0x1F9)) {
                        break;
                }
                u32 length = kind < sizeof natives_vm_length ? natives_vm_length[kind] : 0xFF;
                if (length == 0xFF || pc + 2 + length > size) {
                        return "that function uses an instruction the scripthook hasn't proven the length of";
                }
                if (pc > offset && pc < offset + 14 && ((kind >= 0x85 && kind <= 0x8E) || kind == 0x1F9)) {
                        return "that function calls something in its first 14 bytes, where a waiting script thread could come back to";
                }
                if (kind >= 0x9C && kind <= 0xC4 && kind != 0x9E) {
                        u8 raw[4] = { 0 };
                        for (u32 i = 0; i < length && i < 4; i++) {
                                raw[i] = natives_vm_operand(code, pc, i);
                        }
                        s32 relative = length == 1 ? (s8)raw[0] : 0;
                        if (length == 4) {
                                memcpy(&relative, raw, 4);
                        }
                        if (natives_vm_lands(pc, relative, offset)) {
                                return "a jump in that function lands in its first 14 bytes";
                        }
                }
                if (kind == 0x9E) {
                        u8 raw[8];
                        for (u32 i = 0; i < 8; i++) {
                                raw[i] = natives_vm_operand(code, pc, i);
                        }
                        u32 count = 0;
                        u32 table = 0;
                        memcpy(&count, raw, 4);
                        memcpy(&table, raw + 4, 4);
                        if (!pool || count > 0x10000 || table > pool_size || (u64)count * 4 > pool_size - table) {
                                return "a switch in that function has a table the scripthook can't read";
                        }
                        for (u32 i = 0; i < count; i++) {
                                s32 relative = 0;
                                memcpy(&relative, pool + table + (size_t)i * 4, 4);
                                if (natives_vm_lands(pc, relative, offset)) {
                                        return "a switch in that function lands in its first 14 bytes";
                                }
                        }
                }
                pc += 2 + length;
        }
        if (pc - offset < 14) {
                return "that function is shorter than the 14 bytes a hook needs";
        }
        return NULL;
}

static bool natives_script_hook_call(NativeScriptHook *hook, u32 id, const u64 *args, u64 *results)
{
        DWORD thread = GetCurrentThreadId();
        bool held = natives_script_hook_holder == thread;
        bool locked = !held && TryAcquireSRWLockExclusive(&natives_script_hook_lock);
        if (!held && !locked) {
                LARGE_INTEGER now;
                LARGE_INTEGER rate;
                QueryPerformanceCounter(&now);
                QueryPerformanceFrequency(&rate);
                s64 until = now.QuadPart + rate.QuadPart / 200;
                while (!locked && now.QuadPart < until) {
                        SwitchToThread();
                        locked = TryAcquireSRWLockExclusive(&natives_script_hook_lock);
                        QueryPerformanceCounter(&now);
                }
        }
        bool answered = false;
        if (held || locked) {
                DWORD outer = natives_script_hook_holder;
                natives_script_hook_holder = thread;
                answered = hook->on && hook->owner && module_hook(hook->owner, id, args, hook->argc, results, hook->gives, hook->before ? args : NULL);
                natives_script_hook_holder = outer;
                if (locked) {
                        ReleaseSRWLockExclusive(&natives_script_hook_lock);
                }
        }
        if (!answered && !hook->warned) {
                hook->warned = true;
                client_log(LOG_WARN, "Script hook %u (program 0x%08X function 0x%X) couldn't run its resource, so %s", id, hook->hash, hook->offset, hook->before ? "the function ran with its own arguments" : "it gave the last answer its resource gave");
        }
        return answered;
}

static void natives_script_hook_run(NativeContext *context, u64 id)
{
        NativeScriptHook *hook = &natives_script_hooks[id];
        u64 results[32];
        if (natives_script_hook_call(hook, (u32)id, context->args, results)) {
                memcpy(hook->last, results, (size_t)hook->gives * 8);
        }
        memcpy(context->results, hook->last, (size_t)hook->gives * 8);
}

u64 natives_entry_bits[1024];
void *natives_entry_handlers[3];
void natives_entry_filter_83(void);
void natives_entry_filter_84(void);
void natives_entry_filter_18e(void);
static bool natives_entry_installed;

static u32 natives_entry_hash(uintptr_t pc)
{
        return (u32)((pc ^ (pc >> 12)) & 0xFFFF);
}

void *natives_entry_hook(const u8 *pc, u8 *vm, const u8 *operands, u32 kind)
{
        void *original = natives_entry_handlers[kind == 0x83 ? 0 : kind == 0x84 ? 1 : 2];
        __try {
                for (u32 id = 0; id < sizeof natives_script_hooks / sizeof *natives_script_hooks; id++) {
                        NativeScriptHook *hook = &natives_script_hooks[id];
                        if (!hook->on || !hook->before || hook->entry != pc) {
                                continue;
                        }
                        u32 argc = kind == 0x18E ? operands[0] : operands[0] >> 4u;
                        u64 *args = *(u64 **)(vm + 0x90) - argc;
                        u64 results[256];
                        if (argc == hook->argc && natives_script_hook_call(hook, id, args, results)) {
                                memcpy(args, results, (size_t)argc * 8);
                        }
                        break;
                }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
        return original;
}

static bool natives_entry_bits_make(void)
{
        u64 bits[1024] = { 0 };
        bool any = false;
        for (u32 id = 0; id < sizeof natives_script_hooks / sizeof *natives_script_hooks; id++) {
                NativeScriptHook *hook = &natives_script_hooks[id];
                if (hook->on && hook->before) {
                        u32 bit = natives_entry_hash((uintptr_t)hook->entry);
                        bits[bit / 64] |= 1ull << (bit % 64);
                        any = true;
                }
        }
        for (u32 i = 0; i < 1024; i++) {
                natives_entry_bits[i] = bits[i];
        }
        static const u32 cases[3] = { 0x83, 0x84, 0x18E };
        static const u32 handlers[3] = { 0x3DE5929, 0x3DE577A, 0x3DE3099 };
        void (*const filters[3])(void) = { natives_entry_filter_83, natives_entry_filter_84, natives_entry_filter_18e };
        uintptr_t table = natives_base + 0x6553900;
        if (any && !natives_entry_installed) {
                for (u32 i = 0; i < 3; i++) {
                        natives_entry_handlers[i] = *(void *const *)(table + (size_t)cases[i] * 8);
                        if ((uintptr_t)natives_entry_handlers[i] != natives_base + handlers[i]) {
                                client_log(LOG_WARN, "The game's function entry handler for case 0x%X isn't where build 930.048.020 has it, so no script hook can run before a function", cases[i]);
                                return false;
                        }
                }
                for (u32 i = 0; i < 3; i++) {
                        uintptr_t filter = (uintptr_t)filters[i];
                        memory_write(table + (size_t)cases[i] * 8, &filter, 8);
                }
                natives_entry_installed = true;
                client_log(LOG_INFO, "Script hooks that run before a function are on: the 3 function entry handlers check for them");
        } else if (!any && natives_entry_installed) {
                for (u32 i = 0; i < 3; i++) {
                        memory_write(table + (size_t)cases[i] * 8, &natives_entry_handlers[i], 8);
                }
                natives_entry_installed = false;
                client_log(LOG_INFO, "No script hook runs before a function any more, so the 3 function entry handlers are the game's again");
        }
        return true;
}

static bool natives_script_hook_page_make(void)
{
        if (natives_script_hook_page) {
                return true;
        }
        for (uintptr_t at = (natives_base + natives_image_size + 0xFFFF) & ~(uintptr_t)0xFFFF; !natives_script_hook_page && at + 0x1000 - natives_base <= 0xFFFFFFFF; at += 0x10000) {
                natives_script_hook_page = VirtualAlloc((void *)at, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        }
        if (!natives_script_hook_page) {
                return false;
        }
        u64 target = (u64)(uintptr_t)natives_script_hook_run;
        for (u64 id = 0; id < sizeof natives_script_hooks / sizeof *natives_script_hooks; id++) {
                u8 *stub = natives_script_hook_page + id * 32;
                stub[0] = 0x48;
                stub[1] = 0xBA;
                memcpy(stub + 2, &id, 8);
                stub[10] = 0x48;
                stub[11] = 0xB8;
                memcpy(stub + 12, &target, 8);
                stub[20] = 0xFF;
                stub[21] = 0xE0;
        }
        DWORD old = 0;
        VirtualProtect(natives_script_hook_page, 0x1000, PAGE_EXECUTE_READ, &old);
        FlushInstructionCache(GetCurrentProcess(), natives_script_hook_page, 0x1000);
        return true;
}

s32 natives_script_hook_add(Resource *owner, u32 hash, u32 offset, u32 gives, const char **why)
{
        static const u8 patch_entry[] = { 0x44, 0x8B, 0x0A, 0x4C, 0x8B, 0x81, 0xE8, 0x00, 0x00, 0x00, 0x47, 0x0F, 0xB7, 0x54, 0x08, 0x10, 0x4B, 0x8D, 0x04, 0x08, 0x66, 0x44, 0x89, 0x52, 0x20 };
        if (gives > 32) {
                *why = "a hooked function gives at most 32 cells";
                return -1;
        }
        if (!natives_program || !natives_code_is(natives_base + 0x3E09AB0, patch_entry, sizeof patch_entry)) {
                *why = "the scripthook script program or the game's script patch function isn't there";
                return -1;
        }
        if (!natives_script_hook_page_make()) {
                *why = "there was no memory for the hook stubs";
                return -1;
        }
        s32 id = -1;
        for (s32 i = 0; i < (s32)(sizeof natives_script_hooks / sizeof *natives_script_hooks); i++) {
                NativeScriptHook *other = &natives_script_hooks[i];
                if (other->on && other->hash == hash && other->offset == offset) {
                        *why = "that function is already hooked";
                        return -1;
                }
                if (id < 0 && !other->on) {
                        id = i;
                }
        }
        u8 *program = natives_program_find(hash);
        if (id < 0 || !program) {
                *why = id < 0 ? "all 128 hooks are in use" : "that program isn't loaded";
                return -1;
        }
        if (!(program[0x111] & 1)) {
                *why = "that program's code isn't encoded the way the game's scripts are";
                return -1;
        }
        u32 argc = 0;
        const char *problem = NULL;
        __try {
                problem = natives_script_hook_check(program, offset, &argc);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
                problem = "reading that function faulted";
        }
        if (problem) {
                *why = problem;
                return -1;
        }
        NativeScriptHook *hook = &natives_script_hooks[id];
        memset(hook, 0, sizeof *hook);
        u32 stub_offset = natives_program_hooks_at + (u32)id * 32;
        u8 *stub = *(u8 *const *)(natives_program + 0xE8) + stub_offset;
        u32 size = 0;
        u8 enter[4] = { (u8)argc, 0, 0, 3 };
        natives_encode(stub, &size, 0x18E, enter, sizeof enter);
        natives_call_op(stub, &size, (u32)((uintptr_t)(natives_script_hook_page + (u32)id * 32) - natives_base), (u8)argc, (u8)gives);
        u8 count = (u8)gives;
        natives_encode(stub, &size, gives == 0 ? 0x90 : gives == 1 ? 0x91 : 0x92, &count, gives > 1 ? 1 : 0);
        uintptr_t destination = (uintptr_t)natives_program;
        memcpy(hook->record, &offset, 4);
        memcpy(hook->record + 4, &stub_offset, 4);
        memcpy(hook->record + 8, &destination, 8);
        hook->owner = owner;
        hook->program = program;
        hook->hash = hash;
        hook->offset = offset;
        hook->argc = argc;
        hook->gives = gives;
        hook->on = true;
        __try {
                ((void (*)(u8 *, u8 *))(natives_base + 0x3E09AB0))(program, hook->record);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
                hook->on = false;
                *why = "the game's script patch function faulted";
                return -1;
        }
        client_log(LOG_INFO, "%s hooked program 0x%08X function 0x%X (%u arguments, %u results) as hook %d", owner->folder, hash, offset, argc, gives, id);
        return id;
}

s32 natives_script_hook_before(Resource *owner, u32 hash, u32 offset, const char **why)
{
        s32 id = -1;
        for (s32 i = 0; i < (s32)(sizeof natives_script_hooks / sizeof *natives_script_hooks); i++) {
                NativeScriptHook *other = &natives_script_hooks[i];
                if (other->on && other->hash == hash && other->offset == offset) {
                        *why = "that function is already hooked";
                        return -1;
                }
                if (id < 0 && !other->on) {
                        id = i;
                }
        }
        u8 *program = natives_program_find(hash);
        if (id < 0 || !program) {
                *why = id < 0 ? "all 128 hooks are in use" : "that program isn't loaded";
                return -1;
        }
        const u8 *code = *(const u8 *const *)(program + 0xE8);
        u32 size = *(const u32 *)(program + 0xF8);
        u32 kind = code && offset < size && size - offset >= 3 ? natives_vm_case(code, offset) : 0;
        if (!natives_vm_entry(kind) || !(program[0x111] & 1)) {
                *why = "that offset isn't the start of a function";
                return -1;
        }
        u8 first = natives_vm_operand(code, offset, 0);
        NativeScriptHook *hook = &natives_script_hooks[id];
        memset(hook, 0, sizeof *hook);
        hook->owner = owner;
        hook->program = program;
        hook->hash = hash;
        hook->offset = offset;
        hook->argc = kind == 0x18E ? first : first >> 4u;
        hook->gives = hook->argc;
        hook->entry = code + offset;
        hook->before = true;
        hook->on = true;
        if (!natives_entry_bits_make()) {
                hook->on = false;
                natives_entry_bits_make();
                *why = "the game's function entry handlers aren't the ones the scripthook knows";
                return -1;
        }
        client_log(LOG_INFO, "%s hooked program 0x%08X function 0x%X to run before it (%u arguments) as hook %d", owner->folder, hash, offset, hook->argc, id);
        return id;
}

bool natives_script_hook_remove(Resource *owner, s32 id)
{
        if (id < 0 || id >= (s32)(sizeof natives_script_hooks / sizeof *natives_script_hooks)) {
                return false;
        }
        NativeScriptHook *hook = &natives_script_hooks[id];
        if (!hook->on || hook->owner != owner) {
                return false;
        }
        if (!hook->before && natives_program_find(hook->hash) == hook->program) {
                u8 *code = *(u8 *const *)(hook->program + 0xE8);
                memcpy(code + hook->offset, hook->record + 0x10, 18);
        }
        hook->on = false;
        hook->owner = NULL;
        if (hook->before) {
                natives_entry_bits_make();
        }
        return true;
}

void natives_script_hooks_drop(Resource *owner)
{
        for (s32 id = 0; id < (s32)(sizeof natives_script_hooks / sizeof *natives_script_hooks); id++) {
                if (natives_script_hooks[id].on && natives_script_hooks[id].owner == owner) {
                        natives_script_hook_remove(owner, id);
                        client_log(LOG_INFO, "%s stopped, so its hook %d is taken out", owner->folder, id);
                }
        }
}

bool natives_game(u64 *base, u64 *size)
{
        *base = natives_base;
        *size = natives_image_size;
        return natives_base && natives_image_size;
}

void natives_console_frame(void)
{
        natives_tick_thread = GetCurrentThreadId();
        char lines[8][512];
        AcquireSRWLockExclusive(&natives_console_lock);
        size_t count = natives_console_count;
        memcpy(lines, natives_console_lines, sizeof lines);
        natives_console_count = 0;
        ReleaseSRWLockExclusive(&natives_console_lock);
        for (size_t i = 0; i < count; i++) {
                const char *rest = lines[i];
                while (*rest && *rest != ' ') {
                        rest++;
                }
                size_t length = (size_t)(rest - lines[i]);
                if (length == 7 && _strnicmp(lines[i], "natives", 7) == 0) {
                        natives_search(rest);
                } else if (length == 7 && _strnicmp(lines[i], "scripts", 7) == 0) {
                        natives_scripts_list(rest);
                } else if (length == 5 && _strnicmp(lines[i], "trace", 5) == 0) {
                        const char *problem = natives_trace_command(rest);
                        if (problem) {
                                client_log(LOG_INFO, "%s", problem);
                        }
                } else {
                        natives_console_run(rest);
                }
        }
        if (natives_trace_mode == 2 && GetTickCount64() >= natives_trace_until) {
                natives_trace_stop();
        }
}
