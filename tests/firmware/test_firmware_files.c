// Host tests for the firmware file rules in src/firmware_files.c.
// Run with tests/firmware/run.sh.
#include <stdio.h>
#include <string.h>

#include "firmware_files.h"

// Storage stubs: a fake card with a few folders.
typedef struct { const char *dir, *name; uint32_t size; bool is_dir; } fake_t;
static const fake_t card[] = {
    { "/", "mega65-pico-jtag-factory.uf2", 1200000, false },
    { "/", "notes.txt", 10, false },
    { "/", "FIRMWARE", 0, true },
    { "/", "core.cor", 5000000, false },
    { "FIRMWARE", "test build (2).uf2", 1300000, false },
    { "FIRMWARE", "old.UF2", 1100000, false },
    { "FIRMWARE", "bad name?.uf2", 1, false },
    { "DOWNLOADS", "mega65-integrated-jtag-firmware.uf2", 1250000, false },
    { "DOWNLOADS", "download-00.dat", 9, false },
};

list_result_t storage_list_dir(const char *path, storage_list_cb_t cb, void *ctx)
{
    storage_timestamp_t ts = { .valid = true, .year = 2026, .month = 12, .day = 4,
                               .hour = 13, .minute = 40 };
    for (size_t i = 0; i < sizeof card / sizeof card[0]; i++) {
        if (strcmp(card[i].dir, path) != 0) continue;
        if (!cb(card[i].name, card[i].size, card[i].is_dir, &ts, ctx)) return lrFull;
    }
    return lrSuccess;
}
bool storage_open(storage_file_t *f, const char *path) { (void)f; return strcmp(path, "FIRMWARE/old.UF2") == 0; }
void storage_close(storage_file_t *f) { (void)f; }

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static char listed[16][96];
static unsigned nlisted;
static bool collect(const char *path, uint32_t size, const storage_timestamp_t *m, void *ctx)
{
    (void)size; (void)m; (void)ctx;
    if (nlisted < 16) snprintf(listed[nlisted++], sizeof listed[0], "%s", path);
    return true;
}

int main(void)
{
    // Upload names.
    CHECK(firmware_upload_name_ok("mega65-pico-jtag-factory.uf2"));
    CHECK(firmware_upload_name_ok("test build (2).uf2"));
    CHECK(firmware_upload_name_ok("X.UF2"));
    CHECK(!firmware_upload_name_ok(".uf2"));
    CHECK(!firmware_upload_name_ok("core.cor"));
    CHECK(!firmware_upload_name_ok("a.uf2.txt"));
    CHECK(!firmware_upload_name_ok("../x.uf2"));
    CHECK(!firmware_upload_name_ok("dir/x.uf2"));
    CHECK(!firmware_upload_name_ok(".hidden.uf2"));
    CHECK(!firmware_upload_name_ok("trailing .uf2"));
    CHECK(!firmware_upload_name_ok("a..b.uf2"));
    CHECK(!firmware_upload_name_ok("bad name?.uf2"));
    CHECK(!firmware_upload_name_ok("semi;colon.uf2"));
    char longname[80];
    memset(longname, 'a', 61); strcpy(longname + 61, ".uf2");      // 65 chars
    CHECK(!firmware_upload_name_ok(longname));
    longname[60] = 0; strcat(longname, ".uf2");                   // 64 chars
    CHECK(firmware_upload_name_ok(longname));

    // Install paths.
    CHECK(firmware_install_path_ok("new.uf2"));
    CHECK(firmware_install_path_ok("/new.uf2"));
    CHECK(firmware_install_path_ok("FIRMWARE/new.uf2"));
    CHECK(firmware_install_path_ok("firmware/new.uf2"));
    CHECK(firmware_install_path_ok("DOWNLOADS/mega65-integrated-jtag-firmware.uf2"));
    CHECK(!firmware_install_path_ok("cores/new.uf2"));
    CHECK(!firmware_install_path_ok("FIRMWARE/sub/new.uf2"));
    CHECK(!firmware_install_path_ok("FIRMWARE/../x.uf2"));
    CHECK(!firmware_install_path_ok("FIRMWAREX/new.uf2"));
    CHECK(!firmware_install_path_ok("WWW/app.uf2"));
    CHECK(!firmware_install_path_ok(""));
    CHECK(!firmware_install_path_ok(NULL));

    // Deletes: FIRMWARE/ only.
    CHECK(firmware_delete_path_ok("FIRMWARE/new.uf2"));
    CHECK(firmware_delete_path_ok("/FIRMWARE/new.uf2"));
    CHECK(!firmware_delete_path_ok("new.uf2"));
    CHECK(!firmware_delete_path_ok("DOWNLOADS/mega65-integrated-jtag-firmware.uf2"));
    CHECK(!firmware_delete_path_ok("FIRMWARE/core.cor"));

    char out[64];
    CHECK(firmware_path_normalise("/FIRMWARE/a.uf2", firmware_install_path_ok, out, sizeof out) &&
          strcmp(out, "FIRMWARE/a.uf2") == 0);
    CHECK(!firmware_path_normalise("cores/a.uf2", firmware_install_path_ok, out, sizeof out));
    CHECK(!firmware_path_normalise("FIRMWARE/a-very-long-name.uf2", firmware_install_path_ok, out, 10));

    // Listing: top level, FIRMWARE/, DOWNLOADS/; UF2s only; bad names skipped.
    unsigned n = firmware_files_list(collect, NULL);
    CHECK(n == 4 && nlisted == 4);
    CHECK(nlisted > 3 && strcmp(listed[0], "mega65-pico-jtag-factory.uf2") == 0);
    CHECK(nlisted > 3 && strcmp(listed[1], "FIRMWARE/test build (2).uf2") == 0);
    CHECK(nlisted > 3 && strcmp(listed[2], "FIRMWARE/old.UF2") == 0);
    CHECK(nlisted > 3 && strcmp(listed[3], "DOWNLOADS/mega65-integrated-jtag-firmware.uf2") == 0);
    for (unsigned i = 0; i < nlisted; i++) CHECK(firmware_install_path_ok(listed[i]));

    CHECK(firmware_file_exists("FIRMWARE/old.UF2"));
    CHECK(!firmware_file_exists("FIRMWARE/missing.uf2"));

    if (failures) { fprintf(stderr, "%d failure(s)\n", failures); return 1; }
    printf("firmware_files: all tests passed\n");
    return 0;
}
