/* The log file of our game plugins, for C and C++.
 *
 * A log is at most PLUGIN_LOG_MAX_BYTES long. When a line does not fit, we rename the log from "name.log" to
 * "name.prev.log", replacing the older one, and start again, so a plugin never has more than two files of that size.
 *
 * We write at most PLUGIN_LOG_LINES_PER_SECOND lines per second and leave out the rest, so a fault that logs in every
 * frame costs little time. The number of lines left out is in the log before the next line we write. */

#ifndef PLUGIN_LOG_H
#define PLUGIN_LOG_H

#include <windows.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define PLUGIN_LOG_MAX_BYTES (1024 * 1024)
#define PLUGIN_LOG_LINES_PER_SECOND 200
#define PLUGIN_LOG_LINE_SIZE 2048

/* Write `text` and a line end to the log at `path`, which ends with ".log". */
__attribute__((unused, noinline)) static void plugin_log_write(const wchar_t *path, const char *text) {
    /* Mod Loader redirects the file functions in our import table and does not allow new files in the folder of a mod,
     * so we get these functions from kernel32. */
    typedef HANDLE(WINAPI * CreateFileFn)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
    typedef BOOL(WINAPI * MoveFileFn)(LPCWSTR, LPCWSTR, DWORD);
    static CreateFileFn create_file;
    static MoveFileFn move_file;
    static SRWLOCK lock = SRWLOCK_INIT;
    static DWORD second_start;
    static int lines, left_out;

    /* A crash handler can log while the crashed thread is in here, so we do not wait forever. */
    for (int tries = 0; !TryAcquireSRWLockExclusive(&lock); tries++) {
        if (tries == 50) return;
        Sleep(1);
    }
    DWORD now = GetTickCount();
    if (now - second_start >= 1000) {
        second_start = now;
        lines = 0;
    }
    if (lines >= PLUGIN_LOG_LINES_PER_SECOND) {
        left_out++;
        ReleaseSRWLockExclusive(&lock);
        return;
    }
    lines++;
    if (!create_file) {
        HMODULE kernel = GetModuleHandleA("kernel32.dll");
        create_file = (CreateFileFn)(void *)GetProcAddress(kernel, "CreateFileW");
        move_file = (MoveFileFn)(void *)GetProcAddress(kernel, "MoveFileExW");
    }
    char note[64] = "";
    if (left_out) snprintf(note, sizeof note, "(%d lines left out)\r\n", left_out);
    DWORD note_length = (DWORD)strlen(note), text_length = (DWORD)strlen(text), written;
    const DWORD access = FILE_APPEND_DATA | FILE_READ_ATTRIBUTES;
    HANDLE file = create_file(path, access, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    LARGE_INTEGER size;
    if (file != INVALID_HANDLE_VALUE && GetFileSizeEx(file, &size) && size.QuadPart > 0 &&
        size.QuadPart + note_length + text_length + 2 > PLUGIN_LOG_MAX_BYTES) {
        wchar_t previous[MAX_PATH + 8];
        size_t name = wcslen(path);
        CloseHandle(file);
        file = INVALID_HANDLE_VALUE;
        if (name > 4 && name < MAX_PATH) {
            wcscpy(previous, path);
            wcscpy(previous + name - 4, L".prev.log");
            /* Without the rename the log would grow past its limit, so in that case we empty it. */
            BOOL moved = move_file(path, previous, MOVEFILE_REPLACE_EXISTING);
            file = create_file(path, moved ? access : access | GENERIC_WRITE, FILE_SHARE_READ, NULL,
                               moved ? OPEN_ALWAYS : TRUNCATE_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        }
    }
    if (file != INVALID_HANDLE_VALUE) {
        if (note_length) WriteFile(file, note, note_length, &written, NULL);
        WriteFile(file, text, text_length, &written, NULL);
        WriteFile(file, "\r\n", 2, &written, NULL);
        CloseHandle(file);
        left_out = 0;
    }
    ReleaseSRWLockExclusive(&lock);
}

/* Write a line with the date and time to the log at `path`. */
__attribute__((unused, noinline)) static void plugin_log_v(const char *path, const char *format, va_list args) {
    char line[PLUGIN_LOG_LINE_SIZE];
    wchar_t wide[MAX_PATH];
    SYSTEMTIME t;
    GetLocalTime(&t);
    int n = snprintf(line, sizeof line, "%04d-%02d-%02d %02d:%02d:%02d ", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    vsnprintf(line + n, sizeof line - (size_t)n, format, args);
    if (MultiByteToWideChar(CP_ACP, 0, path, -1, wide, MAX_PATH)) plugin_log_write(wide, line);
}

#endif
