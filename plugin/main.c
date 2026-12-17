/**
 * GoldHEN 2.4b18 Plugin (.prx) variant - Auto-runs on game launch via plugins.ini
 * Place compiled eboot_copier.prx in /data/GoldHEN/plugins/
 */

#include <Common.h>

#define attr_module_hidden __attribute__((weak)) __attribute__((visibility("hidden")))
#define attr_public __attribute__((visibility("default")))

#define DEST_DIR        "/mnt/sandbox/games"
#define SANDBOX_SRC     "/app0/eboot.bin"
#define COPY_BUF_SIZE   (64 * 1024)
#define PS4_O_RDONLY    0x0000
#define PS4_O_WRONLY    0x0001
#define PS4_O_CREAT     0x0200
#define PS4_O_TRUNC     0x0400

attr_public const char *g_pluginName = "eboot_copier";
attr_public const char *g_pluginDesc = "Copies app0/eboot.bin to /mnt/sandbox/games on game launch";
attr_public const char *g_pluginAuth = "PS4-11.02-GoldHEN";
attr_public uint32_t g_pluginVersion = 0x00000100;

static void notify_ps4(const char *fmt, ...) {
    OrbisNotificationRequest buf;
    memset(&buf, 0, sizeof(buf));
    buf.type = NotificationRequest;
    buf.useIconImageUri = 1;
    buf.targetId = -1;
    strcpy(buf.iconUri, "cxml://psnotification/tex_icon_system");
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf.message, sizeof(buf.message), fmt, args);
    va_end(args);
    sceKernelSendNotificationRequest(0, &buf, sizeof(buf), 0);
}

static void mkdir_recursive(const char *path, OrbisKernelMode mode) {
    char tmp[512];
    size_t len = strlen(path);
    if (len == 0 || len >= sizeof(tmp)) return;
    snprintf(tmp, sizeof(tmp), "%s", path);
    if (tmp[len - 1] == '/') tmp[len - 1] = '\0';

    OrbisKernelStat st;
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            if (sceKernelStat(tmp, &st) != 0) {
                sceKernelMkdir(tmp, mode);
            }
            *p = '/';
        }
    }
    if (sceKernelStat(tmp, &st) != 0) {
        sceKernelMkdir(tmp, mode);
    }
}

static void copy_eboot_on_boot(const char *title_id) {
    char src_file[512];
    char dest_file[512];
    OrbisKernelStat st;

    struct jailbreak_backup jb;
    memset(&jb, 0, sizeof(jb));
    int jailed_escaped = (sys_sdk_jailbreak(&jb) == 0);

    snprintf(src_file, sizeof(src_file), "/mnt/sandbox/%s_000/%s", title_id, "app0/eboot.bin");
    if (sceKernelStat(src_file, &st) != 0) {
        snprintf(src_file, sizeof(src_file), "%s", SANDBOX_SRC);
        if (sceKernelStat(src_file, &st) != 0) {
            if (jailed_escaped) sys_sdk_unjailbreak(&jb);
            return;
        }
    }

    mkdir_recursive(DEST_DIR, 0777);
    snprintf(dest_file, sizeof(dest_file), "%s/eboot.bin", DEST_DIR);

    int32_t in_fd = sceKernelOpen(src_file, PS4_O_RDONLY, 0);
    int32_t out_fd = sceKernelOpen(dest_file, PS4_O_WRONLY | PS4_O_CREAT | PS4_O_TRUNC, 0777);
    if (in_fd < 0 || out_fd < 0) {
        if (in_fd >= 0) sceKernelClose(in_fd);
        if (out_fd >= 0) sceKernelClose(out_fd);
        if (jailed_escaped) sys_sdk_unjailbreak(&jb);
        return;
    }

    uint8_t *buf = (uint8_t *)malloc(COPY_BUF_SIZE);
    if (buf) {
        size_t n;
        while ((n = sceKernelRead(in_fd, buf, COPY_BUF_SIZE)) > 0) {
            sceKernelWrite(out_fd, buf, n);
        }
        free(buf);
    }

    sceKernelClose(in_fd);
    sceKernelClose(out_fd);
    if (jailed_escaped) sys_sdk_unjailbreak(&jb);

    notify_ps4("Copied %s eboot.bin\n-> %s", title_id, dest_file);
}

s32 attr_public plugin_load(s32 argc, const char *argv[]) {
    (void)argc;
    (void)argv;
    struct proc_info procInfo;
    memset(&procInfo, 0, sizeof(procInfo));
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

s32 attr_module_hidden module_start(s64 argc, const void *args) {
    (void)argc;
    (void)args;
    return 0;
}

s32 attr_module_hidden module_stop(s64 argc, const void *args) {
    (void)argc;
    (void)args;
    return 0;
}
