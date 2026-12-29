// Native Windows file dialogs and "reveal in folder" for the Music Remover GUI.
// Uses the classic comdlg32 dialogs (GetOpenFileNameW / GetSaveFileNameW) so it
// links cleanly through Blood's native linker without COM headers.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>


static const wchar_t MR_MEDIA_FILTER[] =
    L"Audio and video files\0"
    L"*.mp3;*.wav;*.flac;*.ogg;*.oga;*.opus;*.m4a;*.aac;*.wma;*.aiff;*.aif;*.mp4;*.m4v;*.mkv;*.mov;*.webm;*.avi;*.wmv;*.flv;*.ts;*.mts;*.m2ts;*.mpg;*.mpeg;*.ogv;*.3gp\0"
    L"All files (*.*)\0*.*\0";

static const wchar_t MR_SAVE_FILTER[] =
    L"Audio and video files\0*.wav;*.mp3;*.flac;*.opus;*.m4a;*.mp4;*.mkv;*.mov;*.webm\0"
    L"All files (*.*)\0*.*\0";

// Returns a heap-allocated wide copy, or NULL when empty/invalid/allocation fails.
static wchar_t *mr_utf8_to_wide(const uint8_t *s, uint64_t len) {
    if (s == NULL || len == 0u || len > 32767u) {
        return NULL;
    }
    int need = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)s, (int)len, NULL, 0);
    if (need <= 0) {
        return NULL;
    }
    wchar_t *w = (wchar_t *)malloc(((size_t)need + 1u) * sizeof(wchar_t));
    if (w == NULL) {
        return NULL;
    }
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)s, (int)len, w, need) <= 0) {
        free(w);
        return NULL;
    }
    w[need] = L'\0';
    return w;
}

// Encodes a NUL-terminated wide path as UTF-8 into `out`. Returns byte count,
// -1 on conversion failure, -2 when the buffer is too small.
static int32_t mr_wide_to_utf8(const wchar_t *w, uint8_t *out, uint64_t out_cap) {
    if (w == NULL || out == NULL) {
        return -1;
    }
    int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, w, -1, NULL, 0, NULL, NULL);
    if (n <= 1) {
        return -1;
    }
    int bytes = n - 1;
    if ((uint64_t)bytes > out_cap) {
        return -2;
    }
    if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, w, -1, (char *)out, bytes + 1, NULL, NULL) <= 0) {
        return -1;
    }
    return (int32_t)bytes;
}

// Open dialog. Returns UTF-8 byte count (>0), 0 on cancel, <0 on error.
int32_t blood_mr_open_media(
    const uint8_t *title, uint64_t title_len,
    const uint8_t *dir, uint64_t dir_len,
    uint8_t *out, uint64_t out_cap
) {
    if (out == NULL || out_cap == 0u) {
        return -3;
    }
    wchar_t *wtitle = mr_utf8_to_wide(title, title_len);
    wchar_t *wdir = mr_utf8_to_wide(dir, dir_len);
    wchar_t file[4096];
    file[0] = L'\0';

    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = GetActiveWindow();
    if (ofn.hwndOwner == NULL) {
        ofn.hwndOwner = GetForegroundWindow();
    }
    ofn.lpstrFilter = MR_MEDIA_FILTER;
    ofn.nFilterIndex = 1u;
    ofn.lpstrFile = file;
    ofn.nMaxFile = 4096u;
    ofn.lpstrTitle = wtitle;
    ofn.lpstrInitialDir = wdir;
    ofn.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;

    int32_t rc;
    if (GetOpenFileNameW(&ofn)) {
        rc = mr_wide_to_utf8(file, out, out_cap);
    } else {
        DWORD e = CommDlgExtendedError();
        rc = (e == 0u) ? 0 : -1;
    }
    free(wtitle);
    free(wdir);
    return rc;
}

// Save dialog. Returns UTF-8 byte count (>0), 0 on cancel, <0 on error.
int32_t blood_mr_save_media(
    const uint8_t *title, uint64_t title_len,
    const uint8_t *dir, uint64_t dir_len,
    const uint8_t *default_name, uint64_t name_len,
    uint8_t *out, uint64_t out_cap
) {
    if (out == NULL || out_cap == 0u) {
        return -3;
    }
    wchar_t *wtitle = mr_utf8_to_wide(title, title_len);
    wchar_t *wdir = mr_utf8_to_wide(dir, dir_len);
    wchar_t *wname = mr_utf8_to_wide(default_name, name_len);
    wchar_t file[4096];
    file[0] = L'\0';
    if (wname != NULL) {
        size_t n = wcslen(wname);
        if (n < 4095u) {
            memcpy(file, wname, (n + 1u) * sizeof(wchar_t));
        }
    }

    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = GetActiveWindow();
    if (ofn.hwndOwner == NULL) {
        ofn.hwndOwner = GetForegroundWindow();
    }
    ofn.lpstrFilter = MR_SAVE_FILTER;
    ofn.nFilterIndex = 1u;
    ofn.lpstrFile = file;
    ofn.nMaxFile = 4096u;
    ofn.lpstrTitle = wtitle;
    ofn.lpstrInitialDir = wdir;
    ofn.Flags = OFN_EXPLORER | OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY | OFN_NOREADONLYRETURN;

    int32_t rc;
    if (GetSaveFileNameW(&ofn)) {
        rc = mr_wide_to_utf8(file, out, out_cap);
    } else {
        DWORD e = CommDlgExtendedError();
        rc = (e == 0u) ? 0 : -1;
    }
    free(wtitle);
    free(wdir);
    free(wname);
    return rc;
}

// Opens Explorer with the given file selected. Returns 1 on success, 0 on failure.
int32_t blood_mr_reveal(const uint8_t *path, uint64_t path_len) {
    wchar_t *w = mr_utf8_to_wide(path, path_len);
    if (w == NULL) {
        return 0;
    }
    wchar_t args[4352];
    size_t plen = wcslen(w);
    int32_t ok = 0;
    if (plen + 16u < 4352u) {
        wcscpy(args, L"/select,\"");
        wcscat(args, w);
        wcscat(args, L"\"");
        HINSTANCE h = ShellExecuteW(NULL, L"open", L"explorer.exe", args, NULL, SW_SHOWNORMAL);
        ok = ((INT_PTR)h > 32) ? 1 : 0;
    }
    free(w);
    return ok;
}
