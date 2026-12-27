#include "core.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

typedef struct StorageItem {
        char *key;
        u32 key_size;
        char *value;
        u32 value_size;
} StorageItem;

typedef struct Storage {
        char folder[128];
        StorageItem *items;
        u32 count;
        u32 room;
        u64 bytes;
        u64 written_at;
        bool dirty;
} Storage;

static Storage storage_all[256];
static u32 storage_count_all;

static void storage_path(const Storage *storage, const wchar_t *ending, wchar_t *path, size_t room)
{
        wchar_t folder[128];
        MultiByteToWideChar(CP_UTF8, 0, storage->folder, -1, folder, sizeof folder / sizeof *folder);
        _snwprintf(path, room, L"%ls\\storage\\%ls%ls", client_folder, folder, ending);
}

static bool storage_grow(Storage *storage)
{
        if (storage->count < storage->room) {
                return true;
        }
        u32 room = storage->room ? storage->room * 2 : 16;
        StorageItem *items = realloc(storage->items, room * sizeof *items);
        if (!items) {
                return false;
        }
        storage->items = items;
        storage->room = room;
        return true;
}

static int storage_compare(const char *key, u32 key_size, const StorageItem *item)
{
        int order = memcmp(key, item->key, key_size < item->key_size ? key_size : item->key_size);
        return order ? order : key_size < item->key_size ? -1 : key_size > item->key_size ? 1 : 0;
}

static u32 storage_find(const Storage *storage, const char *key, u32 key_size, bool *found)
{
        u32 low = 0;
        u32 high = storage->count;
        while (low < high) {
                u32 mid = low + (high - low) / 2;
                int order = storage_compare(key, key_size, &storage->items[mid]);
                if (order == 0) {
                        *found = true;
                        return mid;
                }
                if (order > 0) {
                        low = mid + 1;
                } else {
                        high = mid;
                }
        }
        *found = false;
        return low;
}

static bool storage_put(Storage *storage, const char *key, u32 key_size, const char *value, u32 value_size)
{
        bool found = false;
        u32 at = storage_find(storage, key, key_size, &found);
        char *copy = malloc(value_size ? value_size : 1);
        if (!copy) {
                return false;
        }
        memcpy(copy, value, value_size);
        if (found) {
                storage->bytes = storage->bytes - storage->items[at].value_size + value_size;
                free(storage->items[at].value);
                storage->items[at].value = copy;
                storage->items[at].value_size = value_size;
                return true;
        }
        char *name = malloc(key_size ? key_size : 1);
        if (!name || !storage_grow(storage)) {
                free(name);
                free(copy);
                return false;
        }
        memcpy(name, key, key_size);
        memmove(&storage->items[at + 1], &storage->items[at], (storage->count - at) * sizeof *storage->items);
        storage->items[at] = (StorageItem){ name, key_size, copy, value_size };
        storage->count++;
        storage->bytes += key_size + value_size;
        return true;
}

static void storage_load(Storage *storage)
{
        wchar_t path[600];
        storage_path(storage, L".dat", path, sizeof path / sizeof *path);
        char *data = NULL;
        size_t size = 0;
        if (!client_read_file(path, 16u << 20, &data, &size)) {
                return;
        }
        size_t at = 8;
        u32 count = size >= 8 && memcmp(data, "GVSD", 4) == 0 ? *(const u32 *)(data + 4) : UINT32_MAX;
        bool whole = count != UINT32_MAX;
        for (u32 i = 0; whole && i < count; i++) {
                u32 key_size = at + 4 <= size ? *(const u32 *)(data + at) : UINT32_MAX;
                whole = key_size != UINT32_MAX && at + 4 + (u64)key_size + 4 <= size;
                u32 value_size = whole ? *(const u32 *)(data + at + 4 + key_size) : 0;
                whole = whole && at + 8 + (u64)key_size + value_size <= size;
                whole = whole && storage_put(storage, data + at + 4, key_size, data + at + 8 + key_size, value_size);
                at += whole ? 8 + (size_t)key_size + value_size : 0;
        }
        free(data);
        if (!whole) {
                wchar_t bad[600];
                storage_path(storage, L".bad", bad, sizeof bad / sizeof *bad);
                MoveFileExW(path, bad, MOVEFILE_REPLACE_EXISTING);
                client_log(LOG_WARN, "%s's storage file isn't one the scripthook wrote, so it was moved to storage\\%s.bad and the resource starts with nothing kept", storage->folder, storage->folder);
                for (u32 i = 0; i < storage->count; i++) {
                        free(storage->items[i].key);
                        free(storage->items[i].value);
                }
                storage->count = 0;
                storage->bytes = 0;
        }
}

static Storage *storage_of(const Resource *resource)
{
        for (u32 i = 0; i < storage_count_all; i++) {
                if (_stricmp(storage_all[i].folder, resource->folder) == 0) {
                        return &storage_all[i];
                }
        }
        if (storage_count_all == sizeof storage_all / sizeof *storage_all) {
                return NULL;
        }
        Storage *storage = &storage_all[storage_count_all++];
        memset(storage, 0, sizeof *storage);
        snprintf(storage->folder, sizeof storage->folder, "%s", resource->folder);
        storage_load(storage);
        return storage;
}

static void storage_write(Storage *storage)
{
        wchar_t folder[600];
        wchar_t path[600];
        wchar_t temporary[600];
        _snwprintf(folder, sizeof folder / sizeof *folder, L"%ls\\storage", client_folder);
        CreateDirectoryW(folder, NULL);
        storage_path(storage, L".dat", path, sizeof path / sizeof *path);
        storage_path(storage, L".tmp", temporary, sizeof temporary / sizeof *temporary);
        HANDLE file = CreateFileW(temporary, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        bool written = file != INVALID_HANDLE_VALUE;
        DWORD done = 0;
        char head[8] = { 'G', 'V', 'S', 'D' };
        memcpy(head + 4, &storage->count, 4);
        written = written && WriteFile(file, head, sizeof head, &done, NULL) && done == sizeof head;
        for (u32 i = 0; written && i < storage->count; i++) {
                const StorageItem *item = &storage->items[i];
                written = WriteFile(file, &item->key_size, 4, &done, NULL) && done == 4;
                written = written && WriteFile(file, item->key, item->key_size, &done, NULL) && done == item->key_size;
                written = written && WriteFile(file, &item->value_size, 4, &done, NULL) && done == 4;
                written = written && WriteFile(file, item->value, item->value_size, &done, NULL) && done == item->value_size;
        }
        if (file != INVALID_HANDLE_VALUE) {
                written = FlushFileBuffers(file) && written;
                CloseHandle(file);
        }
        written = written && MoveFileExW(temporary, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
        if (!written) {
                DeleteFileW(temporary);
                client_log(LOG_ERROR, "%s's storage couldn't be written to storage\\%s.dat (error %lu)", storage->folder, storage->folder, GetLastError());
                return;
        }
        storage->dirty = false;
        storage->written_at = GetTickCount64();
}

bool storage_get(const Resource *resource, const char *key, u32 key_size, const char **value, u32 *value_size)
{
        Storage *storage = storage_of(resource);
        bool found = false;
        u32 at = storage ? storage_find(storage, key, key_size, &found) : 0;
        *value = found ? storage->items[at].value : NULL;
        *value_size = found ? storage->items[at].value_size : 0;
        return found;
}

s32 storage_set(const Resource *resource, const char *key, u32 key_size, const char *value, u32 value_size)
{
        Storage *storage = storage_of(resource);
        if (!storage) {
                return -1;
        }
        bool found = false;
        u32 at = storage_find(storage, key, key_size, &found);
        u64 bytes = storage->bytes + value_size + (found ? 0 : key_size) - (found ? storage->items[at].value_size : 0);
        if (bytes > 1u << 20) {
                return 0;
        }
        if (!storage_put(storage, key, key_size, value, value_size)) {
                return -1;
        }
        storage->dirty = true;
        return 1;
}

bool storage_remove(const Resource *resource, const char *key, u32 key_size)
{
        Storage *storage = storage_of(resource);
        bool found = false;
        u32 at = storage ? storage_find(storage, key, key_size, &found) : 0;
        if (!found) {
                return false;
        }
        storage->bytes -= storage->items[at].key_size + storage->items[at].value_size;
        free(storage->items[at].key);
        free(storage->items[at].value);
        memmove(&storage->items[at], &storage->items[at + 1], (storage->count - at - 1) * sizeof *storage->items);
        storage->count--;
        storage->dirty = true;
        return true;
}

void storage_clear(const Resource *resource)
{
        Storage *storage = storage_of(resource);
        if (!storage || !storage->count) {
                return;
        }
        for (u32 i = 0; i < storage->count; i++) {
                free(storage->items[i].key);
                free(storage->items[i].value);
        }
        storage->count = 0;
        storage->bytes = 0;
        storage->dirty = true;
}

u32 storage_count(const Resource *resource)
{
        Storage *storage = storage_of(resource);
        return storage ? storage->count : 0;
}

bool storage_key(const Resource *resource, u32 index, const char **key, u32 *key_size)
{
        Storage *storage = storage_of(resource);
        bool found = storage && index < storage->count;
        *key = found ? storage->items[index].key : NULL;
        *key_size = found ? storage->items[index].key_size : 0;
        return found;
}

void storage_save(const Resource *resource, bool now)
{
        u64 at = GetTickCount64();
        for (u32 i = 0; i < storage_count_all; i++) {
                Storage *storage = &storage_all[i];
                bool asked = !resource || _stricmp(storage->folder, resource->folder) == 0;
                if (asked && storage->dirty && (now || at - storage->written_at >= 1000)) {
                        storage_write(storage);
                }
        }
}
