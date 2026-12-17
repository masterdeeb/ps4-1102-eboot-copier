/**
 * GoldHEN 2.4b18 Plugin (.prx) variant - Auto-runs on game launch via plugins.ini
 * Place compiled eboot_copier.prx in /data/GoldHEN/plugins/
 */

#include <Common.h>
#include "plugin_common.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define DEST_DIR        "/mnt/sandbox/games"
#define SANDBOX_SRC     "/app0/eboot.bin"
#define COPY_BUF_SIZE   (64 * 1024)

attr_public const char *g_pluginName = "eboot_copier";
attr_public const char *g_pluginDesc = "Copies app0/eboot.bin to /mnt/sandbox/games on game launch";
attr_public const char *g_pluginAuth = "PS4-11.02-GoldHEN";
attr_public uint32_t g_pluginVersion = 0x00000100;

static void copy_eboot_on_boot(const char *title_id) {
    char src_file[256];
    char dest_file[256];
    struct stat st;

    /* Inside a game's sandbox, /app0/eboot.bin maps directly to /mnt/sandbox/<TITLE>_000/app0/eboot.bin */
    snprintf(src_file, sizeof(src_file), "%s", SANDBOX_SRC);
    if (stat(src_file, &st) != 0) {
        snprintf(src_file, sizeof(src_file), "/mnt/sandbox/%s_000/%s", title_id, "app0/eboot.bin");
        if (stat(src_file, &st) != 0) {
            return;
        }
    }

    mkdir(DEST_DIR, 0777);
    snprintf(dest_file, sizeof(dest_file), "%s/eboot.bin", DEST_DIR);

    int in_fd = open(src_file, O_RDONLY);
    int out_fd = open(dest_file, O_WRONLY | O_CREAT | O_TRUNC, 0777);
    if (in_fd < 0 || out_fd < 0) {
        if (in_fd >= 0) close(in_fd);
        if (out_fd >= 0) close(out_fd);
        return;
    }

    uint8_t *buf = (uint8_t *)malloc(COPY_BUF_SIZE);
    if (buf) {
        ssize_t n;
        while ((n = read(in_fd, buf, COPY_BUF_SIZE)) > 0) {
            write(out_fd, buf, (size_t)n);
        }
        free(buf);
    }

    close(in_fd);
    close(out_fd);
    NotifyStatic(TEX_ICON_SYSTEM, "Copied %s eboot.bin\n-> %s", title_id, dest_file);
}

s32 attr_public plugin_load(s32 argc, const char *argv[]) {
    (void)argc;
    (void)argv;
    struct proc_info procInfo;
    if (sys_sdk_proc_info(&procInfo) == 0 && procInfo.titleid[0] != '\0') {
        if (strncmp(procInfo.titleid, "CUSA", 4) == 0) {
            copy_eboot_on_boot(procInfo.titleid);
        }
    }
    return 0;
}

s32 attr_public plugin_unload(s32 argc, const char *argv[]) {
    (void)argc;
    (void)argv;
    return 0;
}
