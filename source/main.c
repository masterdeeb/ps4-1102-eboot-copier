/**
 * PS4 11.02 GoldHEN 2.4b18 - Resident eboot.bin Copier Payload (.bin)
 * Built with Scene-Collective/ps4-payload-sdk (libPS4)
 * Watches: /mnt/sandbox/<TITLE_ID>_000/app0/eboot.bin
 * Copies to: /mnt/sandbox/games/...
 */

#include "ps4.h"

#define SOURCE_ROOT          "/mnt/sandbox"
#define SOURCE_SUBPATH       "app0/eboot.bin"
#define DEST_DIR             "/mnt/sandbox/games"
#define POLL_INTERVAL_US     (1000u * 1000u)
#define MOUNT_SETTLE_US      (1500u * 1000u)
#define COPY_BUFFER_SIZE     (64 * 1024)
#define MAX_TRACKED_TITLES   64

typedef struct {
    int active;
    char title_id[16];
} TrackedTitle;

static TrackedTitle g_tracked[MAX_TRACKED_TITLES];

#define notify_ps4(...) printf_notification(__VA_ARGS__)

static int mkdir_recursive(const char *path, mode_t mode) {
    char tmp[512];
    size_t len = strlen(path);
    if (len == 0 || len >= sizeof(tmp)) return -1;

    snprintf(tmp, sizeof(tmp), "%s", path);
    if (tmp[len - 1] == '/') {
        tmp[len - 1] = '\0';
    }

    struct stat st;
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            if (stat(tmp, &st) != 0) {
                if (mkdir(tmp, mode) != 0 && stat(tmp, &st) != 0) {
                    return -1;
                }
            }
            *p = '/';
        }
    }
    if (stat(tmp, &st) != 0) {
        if (mkdir(tmp, mode) != 0 && stat(tmp, &st) != 0) {
            return -1;
        }
    }
    return 0;
}

static int is_valid_sandbox_dir(const char *name) {
    size_t len = strlen(name);
    if (len < 9 || len >= 16) return 0;
    if (strcmp(name + len - 4, "_000") != 0) return 0;
    if (strcmp(name, "games_000") == 0) return 0;
    if (strncmp(name, "CUSA", 4) != 0) return 0;
    return 1;
}

static int is_title_tracked(const char *title_id) {
    for (int i = 0; i < MAX_TRACKED_TITLES; i++) {
        if (g_tracked[i].active && strcmp(g_tracked[i].title_id, title_id) == 0) {
            return 1;
        }
    }
    return 0;
}

static void mark_title_tracked(const char *title_id) {
    for (int i = 0; i < MAX_TRACKED_TITLES; i++) {
        if (!g_tracked[i].active) {
            g_tracked[i].active = 1;
            snprintf(g_tracked[i].title_id, sizeof(g_tracked[i].title_id), "%s", title_id);
            return;
        }
    }
}

/* Remove titles that closed so re-launching copies eboot.bin again */
static void prune_closed_titles(void) {
    for (int i = 0; i < MAX_TRACKED_TITLES; i++) {
        if (!g_tracked[i].active) continue;
        char sandbox_path[512];
        struct stat st;
        snprintf(sandbox_path, sizeof(sandbox_path), "%s/%s_000", SOURCE_ROOT, g_tracked[i].title_id);
        if (stat(sandbox_path, &st) != 0) {
            g_tracked[i].active = 0;
            g_tracked[i].title_id[0] = '\0';
        }
    }
}

static int copy_file_buffered(const char *src_path, const char *dst_path) {
    int in_fd = open(src_path, O_RDONLY, 0);
    if (in_fd < 0) return -1;

    int out_fd = open(dst_path, O_WRONLY | O_CREAT | O_TRUNC, 0777);
    if (out_fd < 0) {
        close(in_fd);
        return -2;
    }

    uint8_t *buf = (uint8_t *)malloc(COPY_BUFFER_SIZE);
    if (!buf) {
        close(in_fd);
        close(out_fd);
        return -3;
    }

    ssize_t nread;
    int status = 0;
    while ((nread = read(in_fd, buf, COPY_BUFFER_SIZE)) > 0) {
        ssize_t written = 0;
        while (written < nread) {
            ssize_t n = write(out_fd, buf + written, (size_t)(nread - written));
            if (n <= 0) {
                status = -4;
                break;
            }
            written += n;
        }
        if (status != 0) break;
    }
    if (nread < 0) status = -5;

    free(buf);
    close(in_fd);
    close(out_fd);
    return status;
}

static void process_sandbox_entry(const char *dir_name) {
    char title_id[16];
    size_t id_len = strlen(dir_name) - 4; /* strip _000 */
    if (id_len >= sizeof(title_id)) return;

    memcpy(title_id, dir_name, id_len);
    title_id[id_len] = '\0';

    if (is_title_tracked(title_id)) {
        return;
    }

    char src_file[512];
    snprintf(src_file, sizeof(src_file), "%s/%s/%s", SOURCE_ROOT, dir_name, SOURCE_SUBPATH);

    struct stat st;
    if (stat(src_file, &st) != 0 || st.st_size <= 0) {
        return;
    }

    /* Wait briefly for app0 mount to finish settling after game launch */
    if (MOUNT_SETTLE_US > 0) {
        sceKernelUsleep(MOUNT_SETTLE_US);
    }

    if (mkdir_recursive(DEST_DIR, 0777) != 0) {
        notify_ps4("eboot-copier: failed to create %s", DEST_DIR);
        return;
    }

    char dest_file[512];
    snprintf(dest_file, sizeof(dest_file), "%s/eboot.bin", DEST_DIR);

    int rc = copy_file_buffered(src_file, dest_file);
    if (rc == 0) {
        mark_title_tracked(title_id);
        notify_ps4("Copied %s eboot.bin\n-> %s", title_id, dest_file);
    } else {
        notify_ps4("Copy failed (%d) for %s", rc, title_id);
    }
}

static void *watcher_thread(void *arg) {
    UNUSED(arg);
    notify_ps4("eboot-copier active\nTarget: %s", DEST_DIR);

    for (;;) {
        prune_closed_titles();

        DIR *dir = opendir(SOURCE_ROOT);
        if (dir) {
            struct dirent *entry;
            while ((entry = readdir(dir)) != NULL) {
                if (is_valid_sandbox_dir(entry->d_name)) {
                    process_sandbox_entry(entry->d_name);
                }
            }
            closedir(dir);
        }

        sceKernelUsleep(POLL_INTERVAL_US);
    }
    return NULL;
}

int _main(struct thread *td) {
    UNUSED(td);

    initKernel();
    initLibc();
    initPthread();

    jailbreak();
    initSysUtil();

    mkdir_recursive(DEST_DIR, 0777);

    ScePthread tid;
    if (scePthreadCreate(&tid, NULL, watcher_thread, NULL, "eboot_copier") == 0) {
        scePthreadJoin(tid, NULL);
    } else {
        watcher_thread(NULL);
    }

    return 0;
}
