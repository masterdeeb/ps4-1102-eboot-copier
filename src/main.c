/**
 * PS4 11.02 GoldHEN 2.4b18 - Resident eboot.bin Copier Payload
 * Watches: /mnt/sandbox/<TITLE_ID>_000/app0/eboot.bin
 * Copies to: /mnt/sandbox/games/...
 */

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define SOURCE_ROOT          "/mnt/sandbox"
#define SOURCE_SUBPATH       "app0/eboot.bin"
#define DEST_DIR             "/mnt/sandbox/games"
#define POLL_INTERVAL_US     (1000 * 1000)
#define MOUNT_SETTLE_US      (1500 * 1000)
#define COPY_BUFFER_SIZE     (64 * 1024)
#define MAX_TRACKED_TITLES   64

typedef struct {
    int active;
    char title_id[16];
} TrackedTitle;

static TrackedTitle g_tracked[MAX_TRACKED_TITLES];

typedef struct {
    int32_t type;
    int32_t reqId;
    int32_t priority;
    int32_t msgId;
    int32_t targetId;
    int32_t userId;
    int32_t unk1;
    int32_t unk2;
    int32_t post;
    int32_t unk3;
    char uri[256];
    char message[1024];
} OrbisNotificationRequest;

extern int sceKernelSendNotificationRequest(int32_t device, OrbisNotificationRequest *req, size_t size, int32_t blocking);

static void notify_ps4(const char *fmt, ...) {
    OrbisNotificationRequest req;
    memset(&req, 0, sizeof(req));
    req.type = 0;
    req.reqId = 0;
    req.priority = 0;
    req.msgId = 0;
    req.targetId = -1;
    req.userId = -1;

    va_list args;
    va_start(args, fmt);
    vsnprintf(req.message, sizeof(req.message), fmt, args);
    va_end(args);

    sceKernelSendNotificationRequest(0, &req, sizeof(req), 0);
}

static int mkdir_recursive(const char *path, mode_t mode) {
    char tmp[PATH_MAX];
    size_t len = strlen(path);
    if (len == 0 || len >= sizeof(tmp)) return -1;

    snprintf(tmp, sizeof(tmp), "%s", path);
    if (tmp[len - 1] == '/') {
        tmp[len - 1] = '\0';
    }

    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            if (mkdir(tmp, mode) != 0 && errno != EEXIST) {
                return -1;
            }
            *p = '/';
        }
    }
    if (mkdir(tmp, mode) != 0 && errno != EEXIST) {
        return -1;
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
        char sandbox_path[PATH_MAX];
        struct stat st;
        snprintf(sandbox_path, sizeof(sandbox_path), "%s/%s_000", SOURCE_ROOT, g_tracked[i].title_id);
        if (stat(sandbox_path, &st) != 0) {
            g_tracked[i].active = 0;
            g_tracked[i].title_id[0] = '\0';
        }
    }
}

static int copy_file_buffered(const char *src_path, const char *dst_path) {
    int in_fd = open(src_path, O_RDONLY);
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

    char src_file[PATH_MAX];
    snprintf(src_file, sizeof(src_file), "%s/%s/%s", SOURCE_ROOT, dir_name, SOURCE_SUBPATH);

    struct stat st;
    if (stat(src_file, &st) != 0 || st.st_size <= 0) {
        return;
    }

    /* Wait briefly for app0 mount to finish settling after game launch */
    if (MOUNT_SETTLE_US > 0) {
        usleep(MOUNT_SETTLE_US);
    }

    if (mkdir_recursive(DEST_DIR, 0777) != 0) {
        notify_ps4("eboot-copier: failed to create %s", DEST_DIR);
        return;
    }

    char dest_file[PATH_MAX];
    snprintf(dest_file, sizeof(dest_file), "%s/eboot.bin", DEST_DIR);

    int rc = copy_file_buffered(src_file, dest_file);
    if (rc == 0) {
        mark_title_tracked(title_id);
        notify_ps4("Copied %s eboot.bin -> %s", title_id, dest_file);
    } else {
        notify_ps4("Copy failed (%d) for %s", rc, title_id);
    }
}

static void *watcher_thread(void *arg) {
    (void)arg;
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

        usleep(POLL_INTERVAL_US);
    }
    return NULL;
}

int main(void) {
    mkdir_recursive(DEST_DIR, 0777);

    pthread_t tid;
    if (pthread_create(&tid, NULL, watcher_thread, NULL) == 0) {
        pthread_join(tid, NULL);
    } else {
        watcher_thread(NULL);
    }
    return 0;
}
