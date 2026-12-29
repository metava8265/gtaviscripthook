#include "core.h"
#include "ext/natives/natives_layout.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

typedef struct ModuleImport {
        const char *name;
        wasmtime_func_unchecked_callback_t callback;
        size_t params;
        wasm_valkind_t param[6];
        size_t results;
        wasm_valkind_t result;
} ModuleImport;

static wasm_engine_t *module_engine;

static DWORD WINAPI module_epoch(void *engine)
{
        for (;;) {
                Sleep(10);
                wasmtime_engine_increment_epoch(engine);
        }
}

static void module_lines(s32 level, const char *folder, const char *text, u32 length)
{
        u32 from = 0;
        while (from <= length) {
                u32 to = from;
                while (to < length && text[to] != '\n') {
                        to++;
                }
                u32 shown = to > from && text[to - 1] == '\r' ? to - from - 1 : to - from;
                if (shown || from == 0) {
                        client_log(level, "%s: %.*s", folder, (int)shown, text + from);
                }
                from = to + 1;
        }
}

static ptrdiff_t module_output(s32 level, Resource *resource, const unsigned char *bytes, size_t length)
{
        size_t shown = length;
        while (shown && (bytes[shown - 1] == '\n' || bytes[shown - 1] == '\r')) {
                shown--;
        }
        if (shown) {
                module_lines(level, resource->folder, (const char *)bytes, (u32)shown);
        }
        return (ptrdiff_t)length;
}

static ptrdiff_t module_stdout(void *resource, const unsigned char *bytes, size_t length)
{
        return module_output(LOG_INFO, resource, bytes, length);
}

static ptrdiff_t module_stderr(void *resource, const unsigned char *bytes, size_t length)
{
        return module_output(LOG_ERROR, resource, bytes, length);
}

static void module_report(Resource *resource, const char *what, wasmtime_error_t *error, wasm_trap_t *trap)
{
        wasm_byte_vec_t message = { 0 };
        if (error) {
                wasmtime_error_message(error, &message);
                wasmtime_error_delete(error);
        } else if (trap) {
                wasm_trap_message(trap, &message);
                wasm_trap_delete(trap);
        }
        client_log(LOG_ERROR, "%s failed in %s:", resource->folder, what);
        module_lines(LOG_ERROR, resource->folder, message.data ? message.data : "", (u32)message.size);
        wasm_byte_vec_delete(&message);
}

static wasm_trap_t *module_trap(const char *text)
{
        return wasmtime_trap_new(text, strlen(text));
}

static u8 *module_memory(Resource *resource, wasmtime_caller_t *caller, size_t *size)
{
        if (!resource->ready) {
                return NULL;
        }
        wasmtime_context_t *context = wasmtime_caller_context(caller);
        *size = wasmtime_memory_data_size(context, &resource->memory);
        return wasmtime_memory_data(context, &resource->memory);
}

static const char *module_text_at(Resource *resource, wasmtime_caller_t *caller, u32 at, u32 length)
{
        size_t size = 0;
        u8 *memory = module_memory(resource, caller, &size);
        return memory && (u64)at + length <= size ? (const char *)memory + at : NULL;
}

static wasm_trap_t *module_log(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)count;
        Resource *resource = env;
        u32 length = (u32)args[2].i32;
        const char *text = module_text_at(resource, caller, (u32)args[1].i32, length);
        if (!text) {
                return module_trap("log was given text outside the module's memory");
        }
        module_lines(args[0].i32 >= 2 ? LOG_ERROR : args[0].i32 == 1 ? LOG_WARN : LOG_INFO, resource->folder, text, length);
        return NULL;
}

static wasm_trap_t *module_notify(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)count;
        u32 length = (u32)args[1].i32;
        const char *text = module_text_at(env, caller, (u32)args[0].i32, length);
        if (!text) {
                return module_trap("notify was given text outside the module's memory");
        }
        overlay_notify(text, length);
        return NULL;
}

static wasm_trap_t *module_keep(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)caller;
        (void)count;
        Resource *resource = env;
        if ((u32)args[0].i32 >= 2) {
                return module_trap("keep takes slot 0 or 1");
        }
        resource->kept[args[0].i32] = args[1].i64;
        return NULL;
}

static wasm_trap_t *module_kept(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)caller;
        (void)count;
        Resource *resource = env;
        if ((u32)args[0].i32 >= 2) {
                return module_trap("kept takes slot 0 or 1");
        }
        args[0].i64 = resource->kept[args[0].i32];
        return NULL;
}

static wasm_trap_t *module_now(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)env;
        (void)caller;
        (void)args;
        (void)count;
        args[0].i64 = (s64)GetTickCount64();
        return NULL;
}

static char module_texts[8][1024];
static u32 module_text_args[8];
static u32 module_text_count;

typedef struct ModuleRef {
        u32 index;
        u32 at;
        u32 size;
} ModuleRef;

static ModuleRef module_refs[8];
static u32 module_ref_count;

static wasm_trap_t *module_text(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)count;
        u32 index = (u32)args[0].i32;
        u32 length = (u32)args[2].i32;
        const char *text = module_text_at(env, caller, (u32)args[1].i32, length);
        if (!text || index >= 32) {
                return module_trap("a native's text was given outside the module's memory, or for an argument past 32");
        }
        if (module_text_count == sizeof module_text_args / sizeof *module_text_args || length >= sizeof *module_texts) {
                return module_trap("a native call was given more text than it takes (8 texts of up to 1023 bytes)");
        }
        memcpy(module_texts[module_text_count], text, length);
        module_texts[module_text_count][length] = 0;
        module_text_args[module_text_count++] = index;
        return NULL;
}

static wasm_trap_t *module_ref(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)count;
        u32 index = (u32)args[0].i32;
        u32 at = (u32)args[1].i32;
        u32 size = (u32)args[2].i32;
        if (!module_text_at(env, caller, at, size) || index >= 32 || size == 0 || size > 256) {
                return module_trap("a native's buffer was given outside the module's memory, of more than 256 bytes, or for an argument past 32");
        }
        if (module_ref_count == sizeof module_refs / sizeof *module_refs) {
                return module_trap("a native call was given more buffers than it takes (8)");
        }
        module_refs[module_ref_count++] = (ModuleRef){ index, at, size };
        return NULL;
}

Resource *module_running;
bool module_costing;
static u64 module_nested;

static u64 module_clock(void)
{
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        return (u64)now.QuadPart;
}

u64 module_memory_bytes(Resource *resource)
{
        return resource->ready ? wasmtime_memory_data_size(wasmtime_store_context(resource->store), &resource->memory) : 0;
}

static void module_fuel_set(Resource *resource, wasmtime_context_t *context)
{
        wasmtime_error_t *error = wasmtime_context_set_fuel(context, resource->started ? 100000000 : 1000000000);
        if (error) {
                wasmtime_error_delete(error);
        }
}

static bool module_call(Resource *resource, const wasmtime_func_t *function, const wasmtime_val_t *args, size_t count, const char *what)
{
        wasmtime_context_t *context = wasmtime_store_context(resource->store);
        wasmtime_context_set_epoch_deadline(context, 50);
        module_fuel_set(resource, context);
        wasm_trap_t *trap = NULL;
        Resource *outer = module_running;
        module_running = resource;
        module_text_count = 0;
        module_ref_count = 0;
        bool timed = module_costing;
        u64 nested = module_nested;
        module_nested = 0;
        u64 started = timed ? module_clock() : 0;
        wasmtime_error_t *error = wasmtime_func_call(context, function, args, count, NULL, 0, &trap);
        u64 spent = timed ? module_clock() - started : 0;
        resource->cost_frame += spent > module_nested ? spent - module_nested : 0;
        module_nested = nested + spent;
        module_text_count = 0;
        module_ref_count = 0;
        module_running = outer;
        if (error || trap) {
                module_report(resource, what, error, trap);
                resource->faulted = true;
                client_log(LOG_ERROR, "%s is stopped until it is restarted", resource->folder);
                return false;
        }
        return true;
}

typedef struct ModuleEvent {
        char to[128];
        char *record;
        u32 size;
} ModuleEvent;

typedef struct ModuleCall {
        Resource *caller;
        Resource *callee;
        char *record;
        u32 size;
        char *answer;
        u32 answer_size;
        bool ok;
} ModuleCall;

static ModuleEvent module_events[2][4096];
static size_t module_event_counts[2];
static size_t module_event_bytes[2];
static int module_event_queue;
static ModuleCall module_calls[8];
static size_t module_call_depth;

static char *module_record(const char *first, u32 first_size, const char *second, u32 second_size, const char *data, u32 data_size, u32 *size)
{
        *size = 8 + first_size + second_size + data_size;
        char *record = malloc(*size);
        if (!record) {
                return NULL;
        }
        memcpy(record, &first_size, 4);
        memcpy(record + 4, first, first_size);
        memcpy(record + 4 + first_size, &second_size, 4);
        memcpy(record + 8 + first_size, second, second_size);
        memcpy(record + 8 + first_size + second_size, data, data_size);
        return record;
}

static u32 module_hand(Resource *resource, wasmtime_caller_t *caller, u32 at, u32 room, const char *data, u32 size)
{
        size_t memory_size = 0;
        u8 *memory = module_memory(resource, caller, &memory_size);
        if (memory && room >= size && (u64)at + size <= memory_size) {
                memcpy(memory + at, data, size);
        }
        return size;
}

void module_events_next_frame(void)
{
        int delivered = module_event_queue ^ 1;
        for (size_t i = 0; i < module_event_counts[delivered]; i++) {
                free(module_events[delivered][i].record);
        }
        module_event_counts[delivered] = 0;
        module_event_bytes[delivered] = 0;
        module_event_queue = delivered;
}

static wasm_trap_t *module_emit(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)count;
        Resource *resource = env;
        u32 to_size = (u32)args[1].i32;
        u32 name_size = (u32)args[3].i32;
        u32 data_size = (u32)args[5].i32;
        const char *to = module_text_at(resource, caller, (u32)args[0].i32, to_size);
        const char *name = module_text_at(resource, caller, (u32)args[2].i32, name_size);
        const char *data = module_text_at(resource, caller, (u32)args[4].i32, data_size);
        if (!to || !name || !data || to_size >= sizeof module_events[0][0].to || name_size == 0) {
                return module_trap("emit was given its target, name or arguments outside the module's memory");
        }
        if (name_size + data_size > 1u << 20) {
                return module_trap("emit was given more than 1 MB of name and arguments");
        }
        size_t *queued = &module_event_counts[module_event_queue];
        bool room = *queued < sizeof module_events[0] / sizeof *module_events[0] && module_event_bytes[module_event_queue] + data_size <= 64u << 20;
        ModuleEvent *event = room ? &module_events[module_event_queue][*queued] : NULL;
        char *record = event ? module_record(resource->folder, (u32)strlen(resource->folder), name, name_size, data, data_size, &event->size) : NULL;
        if (record) {
                memcpy(event->to, to, to_size);
                event->to[to_size] = 0;
                event->record = record;
                module_event_bytes[module_event_queue] += event->size;
                (*queued)++;
        }
        args[0].i32 = record != NULL;
        return NULL;
}

static wasm_trap_t *module_next_event(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)count;
        Resource *resource = env;
        int delivered = module_event_queue ^ 1;
        u32 size = 0;
        while (resource->event_at < module_event_counts[delivered]) {
                ModuleEvent *event = &module_events[delivered][resource->event_at];
                if (!event->to[0] || _stricmp(event->to, resource->folder) == 0) {
                        size = module_hand(resource, caller, (u32)args[0].i32, (u32)args[1].i32, event->record, event->size);
                        resource->event_at += (u32)args[1].i32 >= size;
                        break;
                }
                resource->event_at++;
        }
        args[0].i32 = (s32)size;
        return NULL;
}

static wasm_trap_t *module_export_call(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)count;
        Resource *resource = env;
        u32 target_size = (u32)args[1].i32;
        u32 name_size = (u32)args[3].i32;
        u32 data_size = (u32)args[5].i32;
        const char *target = module_text_at(resource, caller, (u32)args[0].i32, target_size);
        const char *name = module_text_at(resource, caller, (u32)args[2].i32, name_size);
        const char *data = module_text_at(resource, caller, (u32)args[4].i32, data_size);
        if (!target || !name || !data) {
                return module_trap("export_call was given its resource, name or arguments outside the module's memory");
        }
        if (name_size + data_size > 1u << 20) {
                return module_trap("export_call was given more than 1 MB of name and arguments");
        }
        free(resource->answer);
        resource->answer = NULL;
        resource->answer_size = 0;
        Resource *callee = client_resource(target, target_size);
        const char *refused = !callee || !callee->loaded || callee->faulted ? "that resource isn't running" : !callee->exports ? "that resource has no exports" : module_call_depth == sizeof module_calls / sizeof *module_calls ? "exports call each other too deeply" : callee == resource ? "a resource can't call its own exports" : NULL;
        for (size_t i = 0; i < module_call_depth && !refused; i++) {
                refused = module_calls[i].caller == callee ? "that resource is waiting for an answer itself" : NULL;
        }
        s32 status = -1;
        if (!refused) {
                ModuleCall *call = &module_calls[module_call_depth++];
                *call = (ModuleCall){ .caller = resource, .callee = callee };
                call->record = module_record(resource->folder, (u32)strlen(resource->folder), name, name_size, data, data_size, &call->size);
                bool ran = call->record && module_call(callee, &callee->exported, NULL, 0, "an export");
                module_call_depth--;
                free(call->record);
                if (ran && call->answer) {
                        resource->answer = call->answer;
                        resource->answer_size = call->answer_size;
                        status = call->ok ? 1 : 0;
                } else {
                        free(call->answer);
                        refused = ran ? "that resource never answered" : "that resource faulted in its export";
                }
        }
        if (refused) {
                u32 length = (u32)strlen(refused);
                resource->answer = malloc(length + 2);
                resource->answer_size = resource->answer ? length + 2 : 0;
                if (resource->answer) {
                        resource->answer[0] = (char)0xD9;
                        resource->answer[1] = (char)length;
                        memcpy(resource->answer + 2, refused, length);
                }
        }
        args[0].i32 = status;
        return NULL;
}

static wasm_trap_t *module_export_args(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)count;
        ModuleCall *call = module_call_depth ? &module_calls[module_call_depth - 1] : NULL;
        if (!call || call->callee != env) {
                return module_trap("export_args was called outside an export");
        }
        args[0].i32 = (s32)module_hand(env, caller, (u32)args[0].i32, (u32)args[1].i32, call->record, call->size);
        return NULL;
}

static wasm_trap_t *module_export_return(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)count;
        ModuleCall *call = module_call_depth ? &module_calls[module_call_depth - 1] : NULL;
        u32 size = (u32)args[2].i32;
        const char *answer = module_text_at(env, caller, (u32)args[1].i32, size);
        if (!call || call->callee != env || !answer) {
                return module_trap("export_return was called outside an export, or with its answer outside the module's memory");
        }
        if (size > 1u << 20) {
                return module_trap("export_return was given an answer of more than 1 MB");
        }
        free(call->answer);
        call->answer = malloc(size ? size : 1);
        call->answer_size = call->answer ? size : 0;
        if (call->answer) {
                memcpy(call->answer, answer, size);
        }
        call->ok = args[0].i32 != 0;
        return NULL;
}

static wasm_trap_t *module_export_result(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)count;
        Resource *resource = env;
        args[0].i32 = resource->answer ? (s32)module_hand(resource, caller, (u32)args[0].i32, (u32)args[1].i32, resource->answer, resource->answer_size) : 0;
        return NULL;
}

static wasm_trap_t *module_storage_get(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)count;
        u32 key_size = (u32)args[1].i32;
        const char *key = module_text_at(env, caller, (u32)args[0].i32, key_size);
        if (!key) {
                return module_trap("storage_get was given its key outside the module's memory");
        }
        const char *value = NULL;
        u32 value_size = 0;
        args[0].i32 = storage_get(env, key, key_size, &value, &value_size) ? (s32)module_hand(env, caller, (u32)args[2].i32, (u32)args[3].i32, value, value_size) : -1;
        return NULL;
}

static wasm_trap_t *module_storage_set(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)count;
        u32 key_size = (u32)args[1].i32;
        u32 value_size = (u32)args[3].i32;
        const char *key = module_text_at(env, caller, (u32)args[0].i32, key_size);
        const char *value = module_text_at(env, caller, (u32)args[2].i32, value_size);
        if (!key || !value) {
                return module_trap("storage_set was given its key or value outside the module's memory");
        }
        args[0].i32 = storage_set(env, key, key_size, value, value_size);
        return NULL;
}

static wasm_trap_t *module_storage_remove(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)count;
        u32 key_size = (u32)args[1].i32;
        const char *key = module_text_at(env, caller, (u32)args[0].i32, key_size);
        if (!key) {
                return module_trap("storage_remove was given its key outside the module's memory");
        }
        args[0].i32 = storage_remove(env, key, key_size);
        return NULL;
}

static wasm_trap_t *module_storage_clear(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)caller;
        (void)args;
        (void)count;
        storage_clear(env);
        return NULL;
}

static wasm_trap_t *module_storage_count(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)caller;
        (void)count;
        args[0].i32 = (s32)storage_count(env);
        return NULL;
}

static wasm_trap_t *module_storage_key(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)count;
        const char *key = NULL;
        u32 key_size = 0;
        args[0].i32 = storage_key(env, (u32)args[0].i32, &key, &key_size) ? (s32)module_hand(env, caller, (u32)args[1].i32, (u32)args[2].i32, key, key_size) : -1;
        return NULL;
}

static wasm_trap_t *module_input(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)count;
        args[0].i32 = (s32)module_hand(env, caller, (u32)args[0].i32, (u32)args[1].i32, (const char *)&client_input, sizeof client_input);
        return NULL;
}

static wasm_trap_t *module_resource_name(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)count;
        Resource *resource = env;
        args[0].i32 = (s32)module_hand(resource, caller, (u32)args[0].i32, (u32)args[1].i32, resource->folder, (u32)strlen(resource->folder));
        return NULL;
}

static wasm_trap_t *module_metadata(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)count;
        Resource *resource = env;
        u32 name_size = (u32)args[1].i32;
        u32 key_size = (u32)args[3].i32;
        const char *name = module_text_at(resource, caller, (u32)args[0].i32, name_size);
        const char *key = module_text_at(resource, caller, (u32)args[2].i32, key_size);
        char wanted[128];
        if (!name || !key || key_size == 0 || key_size >= sizeof wanted) {
                return module_trap("metadata was given its resource or key outside the module's memory, or a key of more than 127 bytes");
        }
        memcpy(wanted, key, key_size);
        wanted[key_size] = 0;
        Resource *owner = name_size ? client_resource(name, name_size) : resource;
        wchar_t path[600];
        char *text = NULL;
        size_t size = 0;
        char value[1024];
        bool found = false;
        if (owner) {
                _snwprintf(path, sizeof path / sizeof *path, L"%ls\\resource.ini", owner->root);
                found = client_read_file(path, 1u << 20, &text, &size) && client_ini_find(text, "resource", wanted, value, sizeof value);
                free(text);
        }
        args[0].i32 = found ? (s32)module_hand(resource, caller, (u32)args[4].i32, (u32)args[5].i32, value, (u32)strlen(value)) : -1;
        return NULL;
}

static wasm_trap_t *module_global(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)count;
        u32 at = (u32)args[2].i32;
        u32 width = (u32)args[3].i32;
        bool write = args[4].i32 != 0;
        u8 *global = natives_global((u32)args[0].i32, (u32)args[1].i32, width);
        size_t size = 0;
        u8 *memory = module_memory(env, caller, &size);
        bool done = global && memory && (u64)at + width <= size;
        if (done && write) {
                memcpy(global, memory + at, width);
        } else if (done) {
                memcpy(memory + at, global, width);
        }
        args[0].i32 = done;
        return NULL;
}

static wasm_trap_t *module_script_call(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)count;
        Resource *resource = env;
        if (!resource->trusted) {
                return module_trap("a game script function was called, which only resources with trusted = true in resource.ini may do");
        }
        u32 at = (u32)args[2].i32;
        u32 given = (u32)args[3].i32;
        u32 out = (u32)args[4].i32;
        u32 room = (u32)args[5].i32;
        size_t size = 0;
        u8 *memory = module_memory(resource, caller, &size);
        if (!memory || given % 8 || room % 8 || given > 256 || room > 256 || (u64)at + given > size || (u64)out + room > size) {
                return module_trap("a game script function call was given its arguments or results outside the module's memory, not in 8-byte cells, or more than 32 cells of either");
        }
        u64 cells[32];
        u64 results[32];
        memcpy(cells, memory + at, given);
        s32 status = natives_script_call((u32)args[0].i32, (u32)args[1].i32, cells, given / 8, results, room / 8);
        if (status == 1) {
                memcpy(memory + out, results, room);
        }
        args[0].i32 = status;
        return NULL;
}

typedef struct ModuleHookCall {
        Resource *resource;
        const u64 *args;
        u32 argc;
        u64 *results;
        u32 gives;
} ModuleHookCall;

static ModuleHookCall module_hook_calls[8];
static u32 module_hook_depth;

bool module_hook(Resource *resource, u32 id, const u64 *args, u32 argc, u64 *results, u32 gives, const u64 *initial)
{
        if (!resource->loaded || resource->faulted || !resource->hooks || module_hook_depth == sizeof module_hook_calls / sizeof *module_hook_calls) {
                return false;
        }
        if (initial) {
                memcpy(results, initial, (size_t)gives * 8);
        } else {
                memset(results, 0, (size_t)gives * 8);
        }
        module_hook_calls[module_hook_depth++] = (ModuleHookCall){ resource, args, argc, results, gives };
        u32 texts = module_text_count;
        u32 refs = module_ref_count;
        wasmtime_val_t value;
        value.kind = WASMTIME_I32;
        value.of.i32 = (s32)id;
        bool ran = module_call(resource, &resource->hooked, &value, 1, "a script hook");
        module_text_count = texts;
        module_ref_count = refs;
        module_hook_depth--;
        return ran;
}

static ModuleHookCall *module_hook_current(void *env)
{
        ModuleHookCall *call = module_hook_depth ? &module_hook_calls[module_hook_depth - 1] : NULL;
        return call && call->resource == env ? call : NULL;
}

static wasm_trap_t *module_script_hook(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)caller;
        (void)count;
        Resource *resource = env;
        if (!resource->trusted) {
                return module_trap("a game script function was hooked, which only resources with trusted = true in resource.ini may do");
        }
        if (!resource->hooks) {
                return module_trap("a game script function was hooked by a resource that has no __engine_hook export");
        }
        const char *why = NULL;
        s32 id = natives_script_hook_add(resource, (u32)args[0].i32, (u32)args[1].i32, (u32)args[2].i32, &why);
        if (id < 0) {
                client_log(LOG_WARN, "%s couldn't hook program 0x%08X function 0x%X: %s", resource->folder, (u32)args[0].i32, (u32)args[1].i32, why);
        }
        args[0].i32 = id;
        return NULL;
}

static wasm_trap_t *module_script_hook_before(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)caller;
        (void)count;
        Resource *resource = env;
        if (!resource->trusted) {
                return module_trap("a game script function was hooked, which only resources with trusted = true in resource.ini may do");
        }
        if (!resource->hooks) {
                return module_trap("a game script function was hooked by a resource that has no __engine_hook export");
        }
        const char *why = NULL;
        s32 id = natives_script_hook_before(resource, (u32)args[0].i32, (u32)args[1].i32, &why);
        if (id < 0) {
                client_log(LOG_WARN, "%s couldn't hook program 0x%08X function 0x%X: %s", resource->folder, (u32)args[0].i32, (u32)args[1].i32, why);
        }
        args[0].i32 = id;
        return NULL;
}

static wasm_trap_t *module_script_unhook(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)caller;
        (void)count;
        args[0].i32 = natives_script_hook_remove(env, args[0].i32) ? 1 : 0;
        return NULL;
}

static wasm_trap_t *module_hook_args(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)count;
        ModuleHookCall *call = module_hook_current(env);
        u32 at = (u32)args[0].i32;
        u32 room = (u32)args[1].i32;
        size_t size = 0;
        u8 *memory = module_memory(env, caller, &size);
        if (!call || !memory || (u64)at + room > size) {
                return module_trap("hook_args was called outside a script hook, or with its buffer outside the module's memory");
        }
        u32 bytes = call->argc * 8;
        memcpy(memory + at, call->args, room < bytes ? room : bytes);
        args[0].i32 = (s32)bytes;
        return NULL;
}

static wasm_trap_t *module_hook_return(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)count;
        ModuleHookCall *call = module_hook_current(env);
        u32 at = (u32)args[0].i32;
        u32 given = (u32)args[1].i32;
        size_t size = 0;
        u8 *memory = module_memory(env, caller, &size);
        if (!call || !memory || (u64)at + given > size) {
                return module_trap("hook_return was called outside a script hook, or with its results outside the module's memory");
        }
        u32 bytes = call->gives * 8;
        memcpy(call->results, memory + at, given < bytes ? given : bytes);
        return NULL;
}

static wasm_trap_t *module_trusted(Resource *resource, const char *what)
{
        static char text[256];
        snprintf(text, sizeof text, "%s, which only resources with trusted = true in resource.ini may do", what);
        return resource->trusted ? NULL : module_trap(text);
}

static wasm_trap_t *module_game_image(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)count;
        wasm_trap_t *refused = module_trusted(env, "the game's image was asked for");
        if (refused) {
                return refused;
        }
        u32 at = (u32)args[0].i32;
        u32 room = (u32)args[1].i32;
        size_t size = 0;
        u8 *memory = module_memory(env, caller, &size);
        u64 image[2] = { 0, 0 };
        if (!memory || room < sizeof image || (u64)at + sizeof image > size) {
                return module_trap("game_image was given a buffer outside the module's memory");
        }
        bool found = natives_game(&image[0], &image[1]);
        memcpy(memory + at, image, sizeof image);
        args[0].i32 = found ? 1 : 0;
        return NULL;
}

static wasm_trap_t *module_memory_read(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)count;
        wasm_trap_t *refused = module_trusted(env, "game memory was read");
        if (refused) {
                return refused;
        }
        u32 at = (u32)args[1].i32;
        u32 room = (u32)args[2].i32;
        size_t size = 0;
        u8 *memory = module_memory(env, caller, &size);
        if (!memory || (u64)at + room > size || room > 1u << 20) {
                return module_trap("memory_read was given a buffer outside the module's memory, or more than 1 MB");
        }
        args[0].i32 = (s32)memory_read((u64)args[0].i64, memory + at, room);
        return NULL;
}

static wasm_trap_t *module_memory_write(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)count;
        wasm_trap_t *refused = module_trusted(env, "game memory was written");
        if (refused) {
                return refused;
        }
        u32 at = (u32)args[1].i32;
        u32 given = (u32)args[2].i32;
        size_t size = 0;
        u8 *memory = module_memory(env, caller, &size);
        if (!memory || (u64)at + given > size || given > 1u << 20) {
                return module_trap("memory_write was given data outside the module's memory, or more than 1 MB");
        }
        args[0].i32 = (s32)memory_write((u64)args[0].i64, memory + at, given);
        return NULL;
}

static wasm_trap_t *module_memory_find(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)count;
        Resource *resource = env;
        wasm_trap_t *refused = module_trusted(resource, "game memory was searched");
        if (refused) {
                return refused;
        }
        u32 length = (u32)args[1].i32;
        const char *pattern = module_text_at(resource, caller, (u32)args[0].i32, length);
        if (!pattern || length > 4096) {
                return module_trap("memory_find was given a pattern outside the module's memory, or longer than 4096 characters");
        }
        const char *why = NULL;
        u64 found = memory_find(pattern, length, (u32)args[2].i32, (u64)args[3].i64, (u64)args[4].i64, &why);
        wasmtime_context_set_epoch_deadline(wasmtime_caller_context(caller), 50);
        if (!found) {
                client_log(LOG_INFO, "%s: the pattern %.*s wasn't found: %s", resource->folder, (int)(length < 200 ? length : 200), pattern, why);
        }
        args[0].i64 = (s64)found;
        return NULL;
}

static wasm_trap_t *module_function_call(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)count;
        Resource *resource = env;
        wasm_trap_t *refused = module_trusted(resource, "a game function was called");
        if (refused) {
                return refused;
        }
        u32 at = (u32)args[1].i32;
        u32 cells = (u32)args[2].i32;
        u32 out = (u32)args[4].i32;
        u32 room = (u32)args[5].i32;
        size_t size = 0;
        u8 *memory = module_memory(resource, caller, &size);
        if (!memory || cells > 16 || room < 16 || (u64)at + (u64)cells * 8 > size || (u64)out + 16 > size) {
                return module_trap("function_call was given its arguments or results outside the module's memory, or more than 16 arguments");
        }
        u64 given[16];
        memcpy(given, memory + at, (size_t)cells * 8);
        u64 returned[2] = { 0, 0 };
        s32 status = memory_call((u64)args[0].i64, given, cells, (u32)args[3].i32, &returned[0], &returned[1]);
        wasmtime_context_set_epoch_deadline(wasmtime_caller_context(caller), 50);
        if (status == -3) {
                client_log(LOG_WARN, "%s: the game function at 0x%llX faulted", resource->folder, (unsigned long long)args[0].i64);
        }
        memcpy(memory + out, returned, sizeof returned);
        args[0].i32 = status;
        return NULL;
}

static wasm_trap_t *module_invoke(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)count;
        Resource *resource = env;
        size_t size = 0;
        u8 *memory = module_memory(resource, caller, &size);
        u64 hash = (u64)args[0].i64;
        u32 at = (u32)args[1].i32;
        u32 given = (u32)args[2].i32;
        u32 outs = (u32)args[3].i32;
        u32 out = (u32)args[4].i32;
        u32 room = (u32)args[5].i32;
        u32 written = 4 + 2 * (u32)__builtin_popcount(outs);
        u32 texts = module_text_count;
        u32 refs = module_ref_count;
        module_text_count = 0;
        module_ref_count = 0;
        if (!memory || hash == 0 || given > 32 || (u64)at + (u64)given * 8 > size || room < written || (u64)out + (u64)room * 8 > size) {
                return module_trap("a native call was given its arguments or results outside the module's memory, or too little room for its results");
        }
        size_t low = 0;
        size_t high = sizeof module_layouts / sizeof *module_layouts;
        while (low < high) {
                size_t mid = low + (high - low) / 2;
                if (module_layouts[mid].hash < hash) {
                        low = mid + 1;
                } else {
                        high = mid;
                }
        }
        bool known = low < sizeof module_layouts / sizeof *module_layouts && module_layouts[low].hash == hash;
        if (!resource->trusted && !known) {
                return module_trap("a native call named a native with no known argument types, which resources can't call");
        }
        if (hash == 0x86791FDDB8F1D6FAull) {
                return module_trap("a native call named _UNNAMED::_0X86791FDDB8F1D6FA, which keeps its buffer pointer and writes through it after the call, so no resource may call it");
        }
        if (!resource->trusted && hash == 0x57CD9BE02CC675FCull) {
                return module_trap("a native call named _UNNAMED::_0X57CD9BE02CC675FC, which runs a game script function, which only resources with trusted = true in resource.ini may do");
        }
        if (!resource->trusted && given != module_layouts[low].cells) {
                return module_trap("a native call was given another number of argument cells than the native takes");
        }
        _Alignas(16) u64 call[32];
        static _Alignas(16) u64 scratch[32][32];
        memcpy(call, memory + at, (size_t)given * 8);
        u32 texted = 0;
        for (u32 k = 0; k < texts; k++) {
                texted |= module_text_args[k] < 32 ? 1u << module_text_args[k] : 0;
        }
        size_t first = 0;
        size_t last = sizeof module_sizes / sizeof *module_sizes;
        while (first < last) {
                size_t mid = first + (last - first) / 2;
                if (module_sizes[mid].hash < hash) {
                        first = mid + 1;
                } else {
                        last = mid;
                }
        }
        u32 reffed = 0;
        u32 bytes[8];
        u32 direction[8];
        for (u32 k = 0; k < refs; k++) {
                reffed |= 1u << module_refs[k].index;
                bytes[k] = module_refs[k].size;
                direction[k] = 3;
                bool sized = false;
                for (size_t m = first; m < sizeof module_sizes / sizeof *module_sizes && module_sizes[m].hash == hash && !sized; m++) {
                        sized = module_sizes[m].cell == module_refs[k].index;
                        bytes[k] = sized ? module_sizes[m].bytes : bytes[k];
                        direction[k] = sized ? module_sizes[m].direction : direction[k];
                }
                if (!resource->trusted && (!sized || module_refs[k].size < bytes[k] || module_refs[k].index >= given)) {
                        return module_trap("a native call gave a buffer where the native takes none, or one smaller than the bytes the native reads or writes there");
                }
        }
        for (u32 i = 0; i < given && !resource->trusted; i++) {
                bool text = module_layouts[low].texts >> i & 1;
                bool buffer = (module_layouts[low].pointers >> i & 1) && !text;
                if (text != (bool)(texted >> i & 1) || buffer != (bool)((outs | reffed) >> i & 1)) {
                        return module_trap("a native call put a value of its own where the native takes a pointer or text, or a buffer or text where it takes a value");
                }
                if (buffer && !(module_layouts[low].sized >> i & 1)) {
                        return module_trap("a native call gave a buffer to a pointer whose use by the game is not verified yet, which only trusted resources may do");
                }
                if (module_layouts[low].addresses >> i & 1) {
                        return module_trap("a native call gave a buffer the game reads game object addresses from, which only trusted resources may do");
                }
                if ((module_layouts[low].objects >> i & 1) && call[i] != 0) {
                        return module_trap("a native call passed a game object address, which resources can't make, so only 0 is taken there");
                }
        }
        for (u32 k = 0; k < texts; k++) {
                if (module_text_args[k] < given) {
                        call[module_text_args[k]] = (u64)(uintptr_t)module_texts[k];
                }
        }
        static _Alignas(16) u8 held[8][256];
        for (u32 k = 0; k < refs; k++) {
                memset(held[k], 0, sizeof held[k]);
                if (direction[k] & 1) {
                        memcpy(held[k], memory + module_refs[k].at, bytes[k]);
                }
                call[module_refs[k].index] = (u64)(uintptr_t)held[k];
        }
        u32 used = 0;
        for (u32 i = 0; i < given; i++) {
                if (!(outs >> i & 1)) {
                        continue;
                }
                memset(scratch[used], 0, sizeof scratch[used]);
                scratch[used][0] = call[i];
                call[i] = (u64)(uintptr_t)scratch[used];
                used++;
        }
        u64 returned[4] = { 0, 0, 0, 0 };
        u64 started = module_costing ? module_clock() : 0;
        bool done = natives_is_async(hash) ? natives_task_start(resource, hash, call, given, returned) : natives_call(hash, call, given, returned);
        if (started) {
                resource->cost_natives += module_clock() - started;
                resource->cost_calls++;
        }
        memcpy(memory + out, returned, sizeof returned);
        for (u32 k = 0; k < used; k++) {
                memcpy(memory + out + 32 + 16 * k, scratch[k], 16);
        }
        for (u32 k = 0; k < refs; k++) {
                if (direction[k] & 2) {
                        memcpy(memory + module_refs[k].at, held[k], bytes[k]);
                }
        }
        args[0].i32 = done;
        return NULL;
}

static wasm_trap_t *module_task_status(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)caller;
        (void)count;
        args[0].i32 = natives_task_status(env, args[0].i32);
        return NULL;
}

static wasm_trap_t *module_task_result(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)count;
        u8 result[256];
        s32 size = natives_task_result(env, args[0].i32, result, sizeof result);
        args[0].i32 = size >= 0 ? (s32)module_hand(env, caller, (u32)args[1].i32, (u32)args[2].i32, (const char *)result, (u32)size) : -1;
        return NULL;
}

static wasm_trap_t *module_task_cancel(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)caller;
        (void)count;
        args[0].i32 = natives_task_cancel(env, args[0].i32);
        return NULL;
}

static wasm_trap_t *module_task_free(void *env, wasmtime_caller_t *caller, wasmtime_val_raw_t *args, size_t count)
{
        (void)caller;
        (void)count;
        natives_task_free(env, args[0].i32);
        return NULL;
}

static bool module_export(Resource *resource, const char *name, wasmtime_func_t *out)
{
        wasmtime_extern_t item;
        if (!wasmtime_instance_export_get(wasmtime_store_context(resource->store), &resource->instance, name, strlen(name), &item) || item.kind != WASMTIME_EXTERN_FUNC) {
                return false;
        }
        *out = item.of.func;
        return true;
}

bool module_load(Resource *resource)
{
        wchar_t entry[520];
        wchar_t path[520];
        bool inside = !strstr(resource->entry, "..") && !strchr(resource->entry, ':') && resource->entry[0] != '\\' && resource->entry[0] != '/';
        if (!inside || !MultiByteToWideChar(CP_UTF8, 0, resource->entry, -1, entry, sizeof entry / sizeof *entry)) {
                client_log(LOG_ERROR, "%s's entry = %s must name a .wasm file inside its folder", resource->folder, resource->entry);
                return false;
        }
        _snwprintf(path, sizeof path / sizeof *path, L"%ls\\%ls", resource->root, entry);
        char *bytes = NULL;
        size_t size = 0;
        if (!client_read_file(path, 64u << 20, &bytes, &size)) {
                client_log(LOG_ERROR, "%s's %s couldn't be read (missing, or over 64 MB)", resource->folder, resource->entry);
                return false;
        }
        if (!module_engine) {
                wasm_config_t *config = wasm_config_new();
                wasmtime_config_epoch_interruption_set(config, true);
                wasmtime_config_consume_fuel_set(config, true);
                module_engine = wasm_engine_new_with_config(config);
                HANDLE thread = CreateThread(NULL, 0, module_epoch, module_engine, 0, NULL);
                if (thread) {
                        CloseHandle(thread);
                }
        }
        wasmtime_error_t *error = wasmtime_module_new(module_engine, (const u8 *)bytes, size, &resource->module);
        free(bytes);
        if (error) {
                module_report(resource, resource->entry, error, NULL);
                return false;
        }
        static const ModuleImport imports[] = {
                { "log", module_log, 3, { WASM_I32, WASM_I32, WASM_I32 }, 0, WASM_I32 },
                { "now", module_now, 0, { 0 }, 1, WASM_I64 },
                { "native", module_invoke, 6, { WASM_I64, WASM_I32, WASM_I32, WASM_I32, WASM_I32, WASM_I32 }, 1, WASM_I32 },
                { "native_text", module_text, 3, { WASM_I32, WASM_I32, WASM_I32 }, 0, WASM_I32 },
                { "native_ref", module_ref, 3, { WASM_I32, WASM_I32, WASM_I32 }, 0, WASM_I32 },
                { "notify", module_notify, 2, { WASM_I32, WASM_I32 }, 0, WASM_I32 },
                { "keep", module_keep, 2, { WASM_I32, WASM_I64 }, 0, WASM_I32 },
                { "kept", module_kept, 1, { WASM_I32 }, 1, WASM_I64 },
                { "input", module_input, 2, { WASM_I32, WASM_I32 }, 1, WASM_I32 },
                { "storage_get", module_storage_get, 4, { WASM_I32, WASM_I32, WASM_I32, WASM_I32 }, 1, WASM_I32 },
                { "storage_set", module_storage_set, 4, { WASM_I32, WASM_I32, WASM_I32, WASM_I32 }, 1, WASM_I32 },
                { "storage_remove", module_storage_remove, 2, { WASM_I32, WASM_I32 }, 1, WASM_I32 },
                { "storage_clear", module_storage_clear, 0, { 0 }, 0, WASM_I32 },
                { "storage_count", module_storage_count, 0, { 0 }, 1, WASM_I32 },
                { "storage_key", module_storage_key, 3, { WASM_I32, WASM_I32, WASM_I32 }, 1, WASM_I32 },
                { "resource_name", module_resource_name, 2, { WASM_I32, WASM_I32 }, 1, WASM_I32 },
                { "metadata", module_metadata, 6, { WASM_I32, WASM_I32, WASM_I32, WASM_I32, WASM_I32, WASM_I32 }, 1, WASM_I32 },
                { "global", module_global, 5, { WASM_I32, WASM_I32, WASM_I32, WASM_I32, WASM_I32 }, 1, WASM_I32 },
                { "script_call", module_script_call, 6, { WASM_I32, WASM_I32, WASM_I32, WASM_I32, WASM_I32, WASM_I32 }, 1, WASM_I32 },
                { "script_hook", module_script_hook, 3, { WASM_I32, WASM_I32, WASM_I32 }, 1, WASM_I32 },
                { "script_hook_before", module_script_hook_before, 2, { WASM_I32, WASM_I32 }, 1, WASM_I32 },
                { "script_unhook", module_script_unhook, 1, { WASM_I32 }, 1, WASM_I32 },
                { "hook_args", module_hook_args, 2, { WASM_I32, WASM_I32 }, 1, WASM_I32 },
                { "hook_return", module_hook_return, 2, { WASM_I32, WASM_I32 }, 0, WASM_I32 },
                { "game_image", module_game_image, 2, { WASM_I32, WASM_I32 }, 1, WASM_I32 },
                { "memory_read", module_memory_read, 3, { WASM_I64, WASM_I32, WASM_I32 }, 1, WASM_I32 },
                { "memory_write", module_memory_write, 3, { WASM_I64, WASM_I32, WASM_I32 }, 1, WASM_I32 },
                { "memory_find", module_memory_find, 5, { WASM_I32, WASM_I32, WASM_I32, WASM_I64, WASM_I64 }, 1, WASM_I64 },
                { "function_call", module_function_call, 6, { WASM_I64, WASM_I32, WASM_I32, WASM_I32, WASM_I32, WASM_I32 }, 1, WASM_I32 },
                { "emit", module_emit, 6, { WASM_I32, WASM_I32, WASM_I32, WASM_I32, WASM_I32, WASM_I32 }, 1, WASM_I32 },
                { "next_event", module_next_event, 2, { WASM_I32, WASM_I32 }, 1, WASM_I32 },
                { "export_call", module_export_call, 6, { WASM_I32, WASM_I32, WASM_I32, WASM_I32, WASM_I32, WASM_I32 }, 1, WASM_I32 },
                { "export_args", module_export_args, 2, { WASM_I32, WASM_I32 }, 1, WASM_I32 },
                { "export_return", module_export_return, 3, { WASM_I32, WASM_I32, WASM_I32 }, 0, WASM_I32 },
                { "export_result", module_export_result, 2, { WASM_I32, WASM_I32 }, 1, WASM_I32 },
                { "task_status", module_task_status, 1, { WASM_I32 }, 1, WASM_I32 },
                { "task_result", module_task_result, 3, { WASM_I32, WASM_I32, WASM_I32 }, 1, WASM_I32 },
                { "task_cancel", module_task_cancel, 1, { WASM_I32 }, 1, WASM_I32 },
                { "task_free", module_task_free, 1, { WASM_I32 }, 0, WASM_I32 },
        };
        static wasm_functype_t *types[sizeof imports / sizeof *imports];
        resource->store = wasmtime_store_new(module_engine, NULL, NULL);
        wasmtime_store_limiter(resource->store, (int64_t)resource->memory_limit << 20, -1, -1, -1, -1);
        if (resource->memory_limit != 64) {
                client_log(LOG_INFO, "%s may use up to %u MB of memory", resource->folder, resource->memory_limit);
        }
        wasmtime_context_t *context = wasmtime_store_context(resource->store);
        wasmtime_context_set_epoch_deadline(context, 50);
        module_fuel_set(resource, context);
        resource->linker = wasmtime_linker_new(module_engine);
        error = wasmtime_linker_define_wasi(resource->linker);
        if (!error) {
                wasi_config_t *wasi = wasi_config_new();
                wasi_config_set_stdout_custom(wasi, module_stdout, resource, NULL);
                wasi_config_set_stderr_custom(wasi, module_stderr, resource, NULL);
                error = wasmtime_context_set_wasi(context, wasi);
        }
        for (size_t i = 0; i < sizeof imports / sizeof *imports && !error; i++) {
                if (!types[i]) {
                        wasm_valtype_t *param[6];
                        for (size_t k = 0; k < imports[i].params; k++) {
                                param[k] = wasm_valtype_new(imports[i].param[k]);
                        }
                        wasm_valtype_vec_t params;
                        wasm_valtype_vec_t results;
                        wasm_valtype_vec_new(&params, imports[i].params, param);
                        if (imports[i].results) {
                                wasm_valtype_t *result = wasm_valtype_new(imports[i].result);
                                wasm_valtype_vec_new(&results, 1, &result);
                        } else {
                                wasm_valtype_vec_new_empty(&results);
                        }
                        types[i] = wasm_functype_new(&params, &results);
                }
                const char *spaces[] = { "engine", "env" };
                for (size_t k = 0; k < 2 && !error; k++) {
                        error = wasmtime_linker_define_func_unchecked(resource->linker, spaces[k], strlen(spaces[k]), imports[i].name, strlen(imports[i].name), types[i], imports[i].callback, resource, NULL);
                }
        }
        wasm_trap_t *trap = NULL;
        error = error ? error : wasmtime_linker_instantiate(resource->linker, context, resource->module, &resource->instance, &trap);
        if (error || trap) {
                module_report(resource, "loading", error, trap);
                module_free(resource);
                return false;
        }
        wasmtime_extern_t memory;
        wasmtime_func_t setup;
        bool complete = wasmtime_instance_export_get(context, &resource->instance, "memory", 6, &memory) && memory.kind == WASMTIME_EXTERN_MEMORY;
        complete = complete && module_export(resource, "__engine_start", &resource->start) && module_export(resource, "__engine_tick", &resource->tick);
        if (!complete) {
                client_log(LOG_ERROR, "%s's %s isn't a module made with the scripthook SDK: it needs memory, __engine_start and __engine_tick", resource->folder, resource->entry);
                module_free(resource);
                return false;
        }
        resource->memory = memory.of.memory;
        resource->exports = module_export(resource, "__engine_export", &resource->exported);
        resource->stops = module_export(resource, "__engine_stop", &resource->stop);
        resource->hooks = module_export(resource, "__engine_hook", &resource->hooked);
        resource->event_at = module_event_counts[module_event_queue ^ 1];
        resource->ready = true;
        bool set = !(module_export(resource, "_initialize", &setup) || module_export(resource, "__wasm_call_ctors", &setup)) || module_call(resource, &setup, NULL, 0, "its setup");
        if (!set) {
                module_free(resource);
                return false;
        }
        resource->loaded = true;
        return true;
}

void module_start(Resource *resource)
{
        if (resource->loaded && !module_call(resource, &resource->start, NULL, 0, "its start")) {
                module_free(resource);
        }
        resource->started = resource->loaded;
}

void module_tick(Resource *resource, s64 now)
{
        if (!resource->loaded || resource->faulted) {
                return;
        }
        wasmtime_val_t args[1];
        args[0].kind = WASMTIME_I64;
        args[0].of.i64 = now;
        module_call(resource, &resource->tick, args, 1, "a tick");
}

void module_free(Resource *resource)
{
        if (resource->loaded && !resource->faulted && resource->stops) {
                module_call(resource, &resource->stop, NULL, 0, "its stop");
        }
        natives_tasks_drop(resource);
        natives_script_hooks_drop(resource);
        storage_save(resource, true);
        if (resource->linker) {
                wasmtime_linker_delete(resource->linker);
        }
        if (resource->store) {
                wasmtime_store_delete(resource->store);
        }
        if (resource->module) {
                wasmtime_module_delete(resource->module);
        }
        free(resource->answer);
        resource->answer = NULL;
        resource->answer_size = 0;
        resource->linker = NULL;
        resource->store = NULL;
        resource->module = NULL;
        resource->exports = false;
        resource->stops = false;
        resource->hooks = false;
        resource->ready = false;
        resource->loaded = false;
        resource->started = false;
}
