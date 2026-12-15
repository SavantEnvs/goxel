/*
 * libFuzzer harness for goxel's file importers, through the public entry
 * point the application uses for File > Import / `goxel FILE`:
 * goxel_import_file(path, NULL), which dispatches on the file extension.
 *
 * Built once per format with -DFUZZ_EXT="\"vox\"" etc.  The importers only
 * take a path, so each input is written to <TMPDIR>/goxel-fuzz-XXXXXX/in.<ext>.
 *
 * Initialisation does what goxel_init() does for palettes (the .mts importer
 * maps node names through the built-in "Minetest" palette); that list is
 * only read by the importers.
 *
 * State: every input gets a fresh image_new() that is deleted afterwards.
 * The .gox LIGHT chunk also writes process globals (goxel.rend.light.* and
 * goxel.rend.settings.ambient/shadow, src/formats/gox.c load_from_file), so
 * goxel.rend is snapshotted once at initialisation and restored after every
 * input; nothing parsed from one input survives into the next.  The palette
 * list is kept on purpose: it is built once and only read by the importers.
 * The scratch directory is created once and the single file in it is
 * overwritten per input.
 */
#include "goxel.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifndef FUZZ_EXT
#error "FUZZ_EXT must be defined"
#endif

static char g_path[4096];
static renderer_t g_rend0;  /* goxel.rend as initialised, restored per input */

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
    const char *tmp = getenv("TMPDIR");
    char dir[4096];
    (void)argc; (void)argv;
    if (!tmp || !*tmp) tmp = "/tmp";
    snprintf(dir, sizeof(dir), "%s/goxel-fuzz-XXXXXX", tmp);
    if (!mkdtemp(dir)) {
        perror("mkdtemp");
        abort();
    }
    snprintf(g_path, sizeof(g_path), "%s/in.%s", dir, FUZZ_EXT);
    palette_load_all(&goxel.palettes);
    goxel.palette = goxel.palettes;
    g_rend0 = goxel.rend;
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    FILE *f;

    if (!g_path[0]) LLVMFuzzerInitialize(NULL, NULL);
    f = fopen(g_path, "wb");
    if (!f) abort();
    if (size && fwrite(data, 1, size, f) != size) abort();
    fclose(f);

    goxel.image = image_new();
    goxel_import_file(g_path, NULL);
    image_delete(goxel.image);
    goxel.image = NULL;
    goxel.rend = g_rend0;
    return 0;
}
