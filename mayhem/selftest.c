/*
 * Functional oracle for mayhem/test.sh (built with normal flags, no fuzzing).
 *
 * 1. Runs upstream's own unit tests (src/tests.c: tests_run), which load
 *    embedded .gox files and compare the resulting volume CRC32s; they exit(-1)
 *    on failure.
 * 2. Known-answer import of a .txt voxel list.
 * 3. Export/import round trips through the vox, qb, kvx and txt formats,
 *    comparing the voxel count and a position-independent colour checksum
 *    (some formats re-origin the model, so positions may shift).
 *
 * Prints "PASS <name>" / "FAIL <name>" per check; test.sh counts them.
 */
#include "goxel.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

void tests_run(void);

static int g_fail;
static char g_dir[4096];

static void check(const char *name, int ok)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok) g_fail++;
}

static void reset_image(void)
{
    if (goxel.image) image_delete(goxel.image);
    goxel.image = image_new();
}

static void put(volume_t *v, int x, int y, int z, uint8_t r, uint8_t g,
                uint8_t b)
{
    volume_set_at(v, NULL, (int[]){x, y, z}, (uint8_t[]){r, g, b, 255});
}

static void get(const volume_t *v, int x, int y, int z, uint8_t out[4])
{
    volume_get_at(v, NULL, (int[]){x, y, z}, out);
}

static void test_txt_known_answer(void)
{
    char path[4200];
    FILE *f;
    uint8_t c[4];

    snprintf(path, sizeof(path), "%s/known.txt", g_dir);
    f = fopen(path, "w");
    fputs("# comment\n1 2 3 ff0000\n-4 5 6 00ff80\n\n7 8 9 0a0b0c\n", f);
    fclose(f);
    reset_image();
    check("txt_import_rc", goxel_import_file(path, NULL) == 0);
    get(goxel.image->active_layer->volume, 1, 2, 3, c);
    check("txt_voxel_1", c[0] == 0xff && c[1] == 0 && c[2] == 0 && c[3] == 255);
    get(goxel.image->active_layer->volume, -4, 5, 6, c);
    check("txt_voxel_2", c[0] == 0 && c[1] == 0xff && c[2] == 0x80 &&
                         c[3] == 255);
    get(goxel.image->active_layer->volume, 7, 8, 9, c);
    check("txt_voxel_3", c[0] == 0x0a && c[1] == 0x0b && c[2] == 0x0c);
    get(goxel.image->active_layer->volume, 0, 0, 0, c);
    check("txt_empty_voxel", c[3] == 0);
}

// Count of solid voxels and sum of their colours inside a box that holds
// every test model.
static void summary(const volume_t *v, int *count, uint64_t *colsum)
{
    int x, y, z;
    uint8_t c[4];
    volume_iterator_t it = {0};
    *count = 0;
    *colsum = 0;
    for (z = -16; z < 16; z++)
    for (y = -16; y < 16; y++)
    for (x = -16; x < 16; x++) {
        volume_get_at(v, &it, (int[]){x, y, z}, c);
        if (!c[3]) continue;
        (*count)++;
        *colsum += c[0] * 65536u + c[1] * 256u + c[2];
    }
}

static void test_roundtrip(const char *ext)
{
    char path[4200], name[64];
    int n_before, n_after;
    uint64_t sum_before, sum_after;
    volume_t *v;
    int i;

    reset_image();
    v = goxel.image->active_layer->volume;
    for (i = 0; i < 6; i++) put(v, i, i % 3, 2, 10 * i, 255 - i, 7);
    put(v, 3, 3, 3, 1, 2, 3);
    summary(goxel_get_layers_volume(goxel.image), &n_before, &sum_before);
    snprintf(path, sizeof(path), "%s/rt.%s", g_dir, ext);
    snprintf(name, sizeof(name), "%s_export", ext);
    check(name, goxel_export_to_file(path, NULL) == 0);
    reset_image();
    snprintf(name, sizeof(name), "%s_import", ext);
    check(name, goxel_import_file(path, NULL) == 0);
    summary(goxel_get_layers_volume(goxel.image), &n_after, &sum_after);
    snprintf(name, sizeof(name), "%s_roundtrip_count", ext);
    check(name, n_before == 7 && n_after == n_before);
    // kvx stores a 256-colour palette, so its colours are quantised.
    if (strcmp(ext, "kvx") == 0) return;
    snprintf(name, sizeof(name), "%s_roundtrip_colors", ext);
    check(name, sum_after == sum_before);
}

int main(void)
{
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !*tmp) tmp = "/tmp";
    snprintf(g_dir, sizeof(g_dir), "%s/goxel-selftest-XXXXXX", tmp);
    if (!mkdtemp(g_dir)) { perror("mkdtemp"); return 1; }

    // What goxel_init() does for palettes (the kvx exporter reads
    // goxel.palette); the rest of goxel_init needs a GL context.
    palette_load_all(&goxel.palettes);
    goxel.palette = goxel.palettes;
    goxel.image = image_new();
    tests_run(); // exits non-zero on failure
    check("upstream_tests_run", 1);

    test_txt_known_answer();
    test_roundtrip("vox");
    test_roundtrip("qb");
    test_roundtrip("kvx");
    test_roundtrip("txt");
    printf("SELFTEST %s failures=%d\n", g_fail ? "FAILED" : "OK", g_fail);
    return g_fail ? 1 : 0;
}
