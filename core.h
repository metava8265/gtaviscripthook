#ifndef CORE_H
#define CORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <wchar.h>
#include <wasmtime.h>

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef unsigned long long u64;
typedef signed char s8;
typedef int s32;
typedef long long s64;

enum { LOG_ERROR, LOG_WARN, LOG_INFO };

typedef struct Resource {
        char folder[128];
        char entry[520];
        char depends[512];
        wchar_t root[520];
        wasmtime_module_t *module;
        wasmtime_store_t *store;
        wasmtime_linker_t *linker;
        wasmtime_instance_t instance;
        wasmtime_memory_t memory;
        wasmtime_func_t start;
        wasmtime_func_t tick;
        wasmtime_func_t exported;
        wasmtime_func_t stop;
        wasmtime_func_t hooked;
        s64 kept[2];
        char *answer;
        u32 answer_size;
        size_t event_at;
        u32 memory_limit;
        bool trusted;
        u64 cost_frame;
        u64 cost_total;
        u64 cost_peak;
        u64 cost_natives;
        u64 cost_calls;
        u64 stamp;
        u64 seen;
        bool exports;
        bool stops;
        bool hooks;
        bool ready;
        bool loaded;
        bool started;
        bool faulted;
        bool waiting;
} Resource;

typedef struct ClientKey {
        u8 vk;
        u8 down;
} ClientKey;

typedef struct ClientInput {
        u8 held[32];
        u8 pressed[32];
        u8 released[32];
        s32 wheel;
        s32 moved_x;
        s32 moved_y;
        s32 x;
        s32 y;
        u32 pointed;
        u32 typed_size;
        char typed[256];
} ClientInput;

_Static_assert(sizeof(ClientInput) == 380, "the input frame resources read is 380 bytes");

extern ClientInput client_input;
extern wchar_t client_folder[520];
extern const u8 client_notice_face[];
extern const size_t client_notice_face_size;

void client_log(s32 level, const char *format, ...) __attribute__((format(printf, 2, 3)));
bool client_readable(uintptr_t at, size_t size);
bool client_restart_request(const char *name);
bool client_cost_request(u32 seconds);
extern bool module_costing;
u64 module_memory_bytes(Resource *resource);
Resource *client_resource(const char *name, size_t size);
bool client_read_file(const wchar_t *path, size_t most, char **data, size_t *size);
bool client_ini_find(const char *text, const char *section, const char *key, char *out, size_t cap);
bool client_ini_next(const char **list, char *name, size_t cap);
void compiler_start(const char *sdk);
u8 *client_page_near(const u8 *code);
uintptr_t client_find_game(void);
void mods_begin(void);
const wchar_t *proxy_attach(const wchar_t *module);
bool natives_install(uintptr_t base);
bool natives_call(u64 hash, u64 *args, u32 count, u64 results[4]);
bool natives_is_async(u64 hash);
bool natives_task_start(Resource *owner, u64 hash, u64 *args, u32 count, u64 results[4]);
s32 natives_task_status(Resource *owner, s32 id);
s32 natives_task_result(Resource *owner, s32 id, u8 *out, u32 room);
bool natives_task_cancel(Resource *owner, s32 id);
void natives_task_free(Resource *owner, s32 id);
void natives_tasks_drop(Resource *owner);
void natives_trace_prepare(void);
bool natives_console_request(const char *line);
void natives_console_frame(void);
s32 natives_script_call(u32 hash, u32 offset, const u64 *args, u32 argc, u64 *results, u32 retc);
extern Resource *module_running;
u8 *natives_global(u32 hash, u32 offset, u32 width);
bool natives_frame(s64 *frame, s64 *thread);
bool natives_thread_alive(void);
void natives_thread_start(void);
void client_tick(void *context);
void natives_redirect(u64 hash, uintptr_t handler);
size_t natives_found(void);
bool module_load(Resource *resource);
void module_start(Resource *resource);
void module_tick(Resource *resource, s64 now);
void module_free(Resource *resource);
bool module_hook(Resource *resource, u32 id, const u64 *args, u32 argc, u64 *results, u32 gives, const u64 *initial);
s32 natives_script_hook_add(Resource *owner, u32 hash, u32 offset, u32 gives, const char **why);
s32 natives_script_hook_before(Resource *owner, u32 hash, u32 offset, const char **why);
bool natives_script_hook_remove(Resource *owner, s32 id);
void natives_script_hooks_drop(Resource *owner);
bool natives_game(u64 *base, u64 *size);
u32 memory_read(u64 address, void *out, u32 size);
u32 memory_write(u64 address, const void *data, u32 size);
u64 memory_find(const char *text, u32 length, u32 index, u64 from, u64 size, const char **why);
s32 memory_call(u64 address, const u64 *args, u32 count, u32 xmm_mask, u64 *rax, u64 *xmm0);
void module_events_next_frame(void);
bool storage_get(const Resource *resource, const char *key, u32 key_size, const char **value, u32 *value_size);
s32 storage_set(const Resource *resource, const char *key, u32 key_size, const char *value, u32 value_size);
bool storage_remove(const Resource *resource, const char *key, u32 key_size);
void storage_clear(const Resource *resource);
u32 storage_count(const Resource *resource);
bool storage_key(const Resource *resource, u32 index, const char **key, u32 *key_size);
void storage_save(const Resource *resource, bool now);
void overlay_install(void);
void overlay_notify(const char *text, size_t size);
void overlay_quit(void);
bool overlay_game_has_keys(void);
u32 overlay_input(ClientKey *keys, u32 room, ClientInput *frame);
void console_log(const char *line, size_t size);
struct ImFont;
bool console_draw(struct ImFont *face, float pixels, bool released, bool let_go, bool opened);

#endif
