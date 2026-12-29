#include "core.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

static wchar_t compiler_sdk[520];
static wchar_t compiler_script[600];
static HANDLE compiler_job;
static char compiler_names[256][128];
static u64 compiler_tried[256];
static size_t compiler_count;
static const wchar_t *const compiler_sources[] = { L".c", L".cpp", L".cs", L".blood" };
static const wchar_t *const compiler_watched[] = { L".c", L".cpp", L".h", L".hpp", L".cs", L".blood" };

static char compiler_output[1u << 16];

static u64 compiler_written(FILETIME written)
{
        return (u64)written.dwHighDateTime << 32 | written.dwLowDateTime;
}

static bool compiler_has(const wchar_t *name, const wchar_t *const *list, size_t count)
{
        const wchar_t *dot = wcsrchr(name, L'.');
        for (size_t i = 0; dot && i < count; i++) {
                if (_wcsicmp(dot, list[i]) == 0) {
                        return true;
                }
        }
        return false;
}

static void compiler_newest(const wchar_t *folder, u32 depth, u64 *newest, bool *sources)
{
        wchar_t path[600];
        _snwprintf(path, sizeof path / sizeof *path, L"%ls\\*", folder);
        WIN32_FIND_DATAW found;
        HANDLE search = FindFirstFileW(path, &found);
        while (search != INVALID_HANDLE_VALUE) {
                const wchar_t *name = found.cFileName;
                bool skipped = name[0] == L'.' || _wcsicmp(name, L"bin") == 0 || _wcsicmp(name, L"obj") == 0 || _wcsicmp(name, L"build") == 0;
                if (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                        if (!skipped && depth < 8) {
                                _snwprintf(path, sizeof path / sizeof *path, L"%ls\\%ls", folder, name);
                                compiler_newest(path, depth + 1, newest, sources);
                        }
                } else if (compiler_has(name, compiler_watched, sizeof compiler_watched / sizeof *compiler_watched)) {
                        u64 written = compiler_written(found.ftLastWriteTime);
                        *newest = written > *newest ? written : *newest;
                        *sources = *sources || compiler_has(name, compiler_sources, sizeof compiler_sources / sizeof *compiler_sources);
                }
                if (!FindNextFileW(search, &found)) {
                        FindClose(search);
                        search = INVALID_HANDLE_VALUE;
                }
        }
}

static u64 *compiler_tried_of(const char *name)
{
        for (size_t i = 0; i < compiler_count; i++) {
                if (_stricmp(compiler_names[i], name) == 0) {
                        return &compiler_tried[i];
                }
        }
        if (compiler_count == sizeof compiler_names / sizeof *compiler_names) {
                return NULL;
        }
        snprintf(compiler_names[compiler_count], sizeof *compiler_names, "%s", name);
        compiler_tried[compiler_count] = 0;
        return &compiler_tried[compiler_count++];
}

static void compiler_report(const char *name, char *output, bool built)
{
        size_t shown = 0;
        char *line = output;
        while (line && *line) {
                char *end = strchr(line, '\n');
                if (end) {
                        *end = 0;
                }
                size_t length = strlen(line);
                while (length && (line[length - 1] == '\r' || line[length - 1] == ' ')) {
                        line[--length] = 0;
                }
                bool fetching = strncmp(line, "fetching ", 9) == 0;
                if (length && (fetching || (!built && shown < 40))) {
                        client_log(fetching ? LOG_INFO : LOG_WARN, "%s: %s", name, line);
                        shown += !fetching;
                }
                line = end ? end + 1 : NULL;
        }
}

static void compiler_run(const char *name, const wchar_t *folder)
{
        wchar_t command[1800];
        _snwprintf(command, sizeof command / sizeof *command, L"powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -File \"%ls\" \"%ls\"", compiler_script, folder);
        SECURITY_ATTRIBUTES inherit = { .nLength = sizeof inherit, .bInheritHandle = TRUE };
        HANDLE reader = NULL;
        HANDLE writer = NULL;
        if (!CreatePipe(&reader, &writer, &inherit, 0)) {
                client_log(LOG_WARN, "%s can't be compiled: no pipe for the compiler's output (error %lu)", name, GetLastError());
                return;
        }
        SetHandleInformation(reader, HANDLE_FLAG_INHERIT, 0);
        STARTUPINFOEXW start = { .StartupInfo = { .cb = sizeof start, .dwFlags = STARTF_USESTDHANDLES, .hStdOutput = writer, .hStdError = writer } };
        u64 attributes[16];
        SIZE_T attributes_size = sizeof attributes;
        start.lpAttributeList = (LPPROC_THREAD_ATTRIBUTE_LIST)attributes;
        bool listed = InitializeProcThreadAttributeList(start.lpAttributeList, 1, 0, &attributes_size) && UpdateProcThreadAttribute(start.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, &writer, sizeof writer, NULL, NULL);
        PROCESS_INFORMATION process = { 0 };
        client_log(LOG_INFO, "%s changed, so it is compiled", name);
        u64 began = GetTickCount64();
        bool started = listed && CreateProcessW(NULL, command, NULL, NULL, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED | BELOW_NORMAL_PRIORITY_CLASS | EXTENDED_STARTUPINFO_PRESENT, NULL, compiler_sdk, &start.StartupInfo, &process);
        if (listed) {
                DeleteProcThreadAttributeList(start.lpAttributeList);
        }
        CloseHandle(writer);
        if (!started) {
                client_log(LOG_WARN, "%s can't be compiled: PowerShell didn't start (error %lu)", name, GetLastError());
                CloseHandle(reader);
                return;
        }
        if (compiler_job) {
                AssignProcessToJobObject(compiler_job, process.hProcess);
        }
        ResumeThread(process.hThread);
        CloseHandle(process.hThread);
        size_t room = sizeof compiler_output - 1;
        size_t used = 0;
        bool ended = false;
        for (;;) {
                DWORD waiting = 0;
                if (PeekNamedPipe(reader, NULL, 0, NULL, &waiting, NULL) && waiting) {
                        char chunk[4096];
                        DWORD got = 0;
                        if (ReadFile(reader, chunk, waiting < sizeof chunk ? waiting : sizeof chunk, &got, NULL)) {
                                size_t kept = got < room - used ? got : room - used;
                                memcpy(compiler_output + used, chunk, kept);
                                used += kept;
                        }
                        continue;
                }
                if (ended) {
                        break;
                }
                ended = WaitForSingleObject(process.hProcess, 50) == WAIT_OBJECT_0;
        }
        DWORD code = 1;
        GetExitCodeProcess(process.hProcess, &code);
        CloseHandle(process.hProcess);
        CloseHandle(reader);
        compiler_output[used] = 0;
        compiler_report(name, compiler_output, code == 0);
        double took = (double)(GetTickCount64() - began) / 1000.0;
        if (code == 0) {
                client_log(LOG_INFO, "%s compiled in %.1f s", name, took);
        } else {
                client_log(LOG_WARN, "%s didn't compile (%.1f s), so its old .wasm keeps running", name, took);
        }
}

static void compiler_scan(void)
{
        wchar_t path[600];
        _snwprintf(path, sizeof path / sizeof *path, L"%ls\\resources\\*", client_folder);
        WIN32_FIND_DATAW found;
        HANDLE search = FindFirstFileW(path, &found);
        while (search != INVALID_HANDLE_VALUE) {
                char name[128];
                bool folder = (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && found.cFileName[0] != L'.' && WideCharToMultiByte(CP_UTF8, 0, found.cFileName, -1, name, sizeof name, NULL, NULL);
                wchar_t root[600];
                char *text = NULL;
                size_t size = 0;
                char entry[260] = "";
                if (folder) {
                        _snwprintf(root, sizeof root / sizeof *root, L"%ls\\resources\\%ls", client_folder, found.cFileName);
                        _snwprintf(path, sizeof path / sizeof *path, L"%ls\\resource.ini", root);
                        if (client_read_file(path, 1u << 20, &text, &size)) {
                                client_ini_find(text, "resource", "entry", entry, sizeof entry);
                                free(text);
                        }
                }
                size_t length = strlen(entry);
                wchar_t wasm[260];
                if (length > 5 && _stricmp(entry + length - 5, ".wasm") == 0 && !strpbrk(entry, "\\/") && MultiByteToWideChar(CP_UTF8, 0, entry, -1, wasm, sizeof wasm / sizeof *wasm)) {
                        u64 newest = 0;
                        bool sources = false;
                        compiler_newest(root, 0, &newest, &sources);
                        WIN32_FILE_ATTRIBUTE_DATA data;
                        _snwprintf(path, sizeof path / sizeof *path, L"%ls\\%ls", root, wasm);
                        u64 built = GetFileAttributesExW(path, GetFileExInfoStandard, &data) ? compiler_written(data.ftLastWriteTime) : 0;
                        u64 *tried = sources ? compiler_tried_of(name) : NULL;
                        if (tried && newest > built && newest != *tried) {
                                *tried = newest;
                                compiler_run(name, root);
                        }
                }
                if (!FindNextFileW(search, &found)) {
                        FindClose(search);
                        search = INVALID_HANDLE_VALUE;
                }
        }
}

static DWORD WINAPI compiler_watch(void *unused)
{
        (void)unused;
        for (;;) {
                compiler_scan();
                Sleep(1000);
        }
}

void compiler_start(const char *sdk)
{
        if (!MultiByteToWideChar(CP_UTF8, 0, sdk, -1, compiler_sdk, sizeof compiler_sdk / sizeof *compiler_sdk)) {
                client_log(LOG_WARN, "resources.ini has too long an sdk path, so resources are not compiled");
                return;
        }
        _snwprintf(compiler_script, sizeof compiler_script / sizeof *compiler_script, L"%ls\\tools\\build.ps1", compiler_sdk);
        if (GetFileAttributesW(compiler_script) == INVALID_FILE_ATTRIBUTES) {
                client_log(LOG_WARN, "resources.ini sets sdk = %s, but it has no tools\\build.ps1, so resources are not compiled", sdk);
                return;
        }
        compiler_job = CreateJobObjectW(NULL, NULL);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits = { .BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE };
        if (compiler_job && !SetInformationJobObject(compiler_job, JobObjectExtendedLimitInformation, &limits, sizeof limits)) {
                CloseHandle(compiler_job);
                compiler_job = NULL;
        }
        HANDLE thread = CreateThread(NULL, 0, compiler_watch, NULL, 0, NULL);
        if (!thread) {
                client_log(LOG_WARN, "Resources can't be compiled: no thread for it (error %lu)", GetLastError());
                return;
        }
        SetThreadPriority(thread, THREAD_PRIORITY_LOWEST);
        CloseHandle(thread);
        client_log(LOG_INFO, "Resources are compiled from source when it changes, with the SDK at %s", sdk);
}
