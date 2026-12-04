#include "firmware_files.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

static const char *const folders[] = { "", M65_FIRMWARE_UPLOAD_DIR, "DOWNLOADS" };

static bool ends_with_uf2(const char *name, size_t len)
{
    if (len < 5) return false;
    const char *ext = name + len - 4;
    return ext[0] == '.' &&
           tolower((unsigned char)ext[1]) == 'u' &&
           tolower((unsigned char)ext[2]) == 'f' &&
           ext[3] == '2';
}

bool firmware_upload_name_ok(const char *name)
{
    if (!name) return false;
    size_t len = strlen(name);
    if (len < 5 || len > M65_FIRMWARE_NAME_MAX) return false;
    if (name[0] == '.' || name[0] == ' ' || name[len - 5] == ' ') return false;
    if (!ends_with_uf2(name, len)) return false;
    for (const char *p = name; *p; p++) {
        unsigned char c = (unsigned char)*p;
        if (!isalnum(c) && !strchr("._-+() ", c)) return false;
    }
    if (strstr(name, "..")) return false;
    return true;
}

static bool folder_match(const char *path, const char *folder, const char **name_out)
{
    size_t n = strlen(folder);
    if (n == 0) {
        if (strchr(path, '/')) return false;
        *name_out = path;
        return true;
    }
    for (size_t i = 0; i < n; i++) {
        if (toupper((unsigned char)path[i]) != (unsigned char)folder[i]) return false;
    }
    if (path[n] != '/') return false;
    *name_out = path + n + 1;
    return true;
}

bool firmware_install_path_ok(const char *path)
{
    if (!path) return false;
    if (path[0] == '/') path++;
    for (size_t i = 0; i < sizeof folders / sizeof folders[0]; i++) {
        const char *name;
        if (folder_match(path, folders[i], &name)) return firmware_upload_name_ok(name);
    }
    return false;
}

bool firmware_delete_path_ok(const char *path)
{
    if (!path) return false;
    if (path[0] == '/') path++;
    const char *name;
    return folder_match(path, M65_FIRMWARE_UPLOAD_DIR, &name) && firmware_upload_name_ok(name);
}

bool firmware_path_normalise(const char *path, bool (*check)(const char *), char *out, size_t out_len)
{
    if (!path || !check || !check(path)) return false;
    if (path[0] == '/') path++;
    return snprintf(out, out_len, "%s", path) < (int)out_len;
}

bool firmware_file_exists(const char *path)
{
    storage_file_t f;
    if (!path || !storage_open(&f, path)) return false;
    storage_close(&f);
    return true;
}

typedef struct {
    const char *folder;
    firmware_file_cb_t cb;
    void *ctx;
    unsigned count;
    bool stopped;
} list_state_t;

static bool list_entry(const char *name, uint32_t size, bool is_dir,
                       const storage_timestamp_t *modified, void *ctx)
{
    list_state_t *st = (list_state_t *)ctx;
    if (is_dir || !firmware_upload_name_ok(name)) return true;
    char path[96];
    if (st->folder[0]) snprintf(path, sizeof path, "%s/%s", st->folder, name);
    else snprintf(path, sizeof path, "%s", name);
    st->count++;
    if (!st->cb(path, size, modified, st->ctx)) {
        st->stopped = true;
        return false;
    }
    return true;
}

unsigned firmware_files_list(firmware_file_cb_t cb, void *ctx)
{
    if (!cb) return 0;
    list_state_t st = { .cb = cb, .ctx = ctx };
    for (size_t i = 0; i < sizeof folders / sizeof folders[0] && !st.stopped; i++) {
        st.folder = folders[i];
        // A missing folder is normal (nothing uploaded or fetched yet).
        storage_list_dir(folders[i][0] ? folders[i] : "/", list_entry, &st);
    }
    return st.count;
}
