/*
 * libFuzzer harness for goxel's palette loaders, through palette_load_all(),
 * which goxel_init() calls at start-up: it loads the built-in palettes and
 * then every *.gpl (GIMP palette), *.dat (raw 256x RGB) and *.png file in
 * the user's config dir, <XDG_CONFIG_HOME>/goxel/palettes/.
 *
 * The harness points XDG_CONFIG_HOME at a private scratch dir (once, before
 * goxel first resolves its user dir) and writes the input there as the only
 * user palette.  The first input byte picks the file extension (gpl/dat/png),
 * the rest is the file content.
 *
 * State: the palette list is built fresh and freed for every input; the
 * user palette file is overwritten (and the other two extensions removed)
 * per input.
 */
#include "goxel.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const char *EXTS[] = {"gpl", "dat", "png"};
static char g_paldir[4096];

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
    const char *tmp = getenv("TMPDIR");
    char dir[4096], sub[4200];
    (void)argc; (void)argv;
    if (!tmp || !*tmp) tmp = "/tmp";
    snprintf(dir, sizeof(dir), "%s/goxel-fuzz-XXXXXX", tmp);
    if (!mkdtemp(dir)) {
        perror("mkdtemp");
        abort();
    }
    setenv("XDG_CONFIG_HOME", dir, 1);
    snprintf(sub, sizeof(sub), "%s/goxel", dir);
    mkdir(sub, 0700);
    snprintf(g_paldir, sizeof(g_paldir), "%s/goxel/palettes", dir);
    mkdir(g_paldir, 0700);
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    char path[4300];
    palette_t *list = NULL, *pal, *tmp;
    unsigned i, which;
    FILE *f;

    if (!g_paldir[0]) LLVMFuzzerInitialize(NULL, NULL);
    if (size < 1) return -1; // need the format selector byte
    which = data[0] % 3;
    for (i = 0; i < 3; i++) {
        snprintf(path, sizeof(path), "%s/user.%s", g_paldir, EXTS[i]);
        unlink(path);
    }
    snprintf(path, sizeof(path), "%s/user.%s", g_paldir, EXTS[which]);
    f = fopen(path, "wb");
    if (!f) abort();
    if (size > 1 && fwrite(data + 1, 1, size - 1, f) != size - 1) abort();
    fclose(f);

    palette_load_all(&list);
    DL_FOREACH_SAFE(list, pal, tmp) {
        DL_DELETE(list, pal);
        free(pal->entries);
        free(pal);
    }
    return 0;
}
