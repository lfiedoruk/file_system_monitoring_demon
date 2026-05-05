#include <sys/types.h>
#include <sys/stat.h>
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <errno.h>
#include <unistd.h>
#include <syslog.h>
#include <string.h>
#include <signal.h>
#include <dirent.h>
#include <openssl/sha.h>
#include <openssl/evp.h>
#include <limits.h>

#define SHA256_HEX_LEN (SHA256_DIGEST_LENGTH * 2 + 1)

typedef struct {
    char name[PATH_MAX];
    char checksum[SHA256_HEX_LEN];
} FileInfo;

typedef struct {
    FileInfo *files;
    int count;
    int capacity;
} FileList;

static volatile sig_atomic_t wakeup_flag = 0;
static volatile sig_atomic_t dump_flag = 0;

void handle_sigusr1() {
    wakeup_flag = 1;
}

void handle_sigusr2() {
    dump_flag = 1;
}

void usageError(char *program) {
    fprintf(stderr, "Uzycie: %s [-i interval_w_sekundach] [-R] <sciezka>\n", program);
    exit(EXIT_FAILURE);
}

void parse_args(int argc, char *argv[], int *interval, char **path, int *recursive) {
    int opt;

    while ((opt = getopt(argc, argv, "i:R")) != -1) {
        switch (opt) {
        case 'i':
            *interval = atoi(optarg);
            if (*interval <= 0) {
                fprintf(stderr, "Interval musi byc liczba dodatnia\n");
                exit(EXIT_FAILURE);
            }
            break;
        case 'R':
            *recursive = 1;
            break;
        default:
            usageError(argv[0]);
        }
    }

    if (optind >= argc) {
        usageError(argv[0]);
    }

    DIR *dir = opendir(argv[optind]);
    if (dir == NULL) {
        fprintf(stderr, "'%s' nie jest katalogiem lub nie istnieje\n", *path);
        exit(EXIT_FAILURE);
    }
    closedir(dir);

    *path = realpath(argv[optind], NULL);
    if (*path == NULL) {
        fprintf(stderr, "realpath() nie powiodlo sie: %s\n", strerror(errno));
        exit(EXIT_FAILURE);
    }
}

int compute_sha256(const char *filepath, char *out_hex) {
    unsigned char buf[4096];
    unsigned char hash[SHA256_DIGEST_LENGTH];
    unsigned int hash_len;
    ssize_t n;

    int fd = open(filepath, O_RDONLY);
    if (fd < 0) return -1;

    EVP_MD_CTX *ctx = EVP_MD_CTX_new();
    if (ctx == NULL) { close(fd); return -1; }

    if (EVP_DigestInit(ctx, EVP_sha256()) != 1) {
        EVP_MD_CTX_free(ctx);
        close(fd);
        return -1;
    }

    while ((n = read(fd, buf, sizeof(buf))) > 0) {
        EVP_DigestUpdate(ctx, buf, n);
    }
    close(fd);

    if (n < 0) {
        EVP_MD_CTX_free(ctx);
        return -1;
    }

    EVP_DigestFinal(ctx, hash, &hash_len);
    EVP_MD_CTX_free(ctx);

    for (int i = 0; i < SHA256_DIGEST_LENGTH; i++) {
        sprintf(out_hex + i * 2, "%02x", hash[i]);
    }
    out_hex[SHA256_HEX_LEN - 1] = '\0';

    return 0;
}

FileList *scan_directory_recursive(const char *path, int recursive, FileList *list) {
    DIR *dir = opendir(path);
    if (dir == NULL) return list;

    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            continue;

        char filepath[PATH_MAX];
        snprintf(filepath, sizeof(filepath), "%s/%s", path, entry->d_name);

        struct stat st;
        if (stat(filepath, &st) < 0) continue;

        if (S_ISDIR(st.st_mode) && recursive) {
            scan_directory_recursive(filepath, recursive, list);
            continue;
        }

        if (!S_ISREG(st.st_mode)) continue;

        /* powiekszamy tablice jesli potrzeba */
        if (list->count >= list->capacity) {
            list->capacity *= 2;
            list->files = realloc(list->files, list->capacity * sizeof(FileInfo));
        }

        FileInfo *fi = &list->files[list->count];
        strncpy(fi->name, filepath, PATH_MAX - 1);
        fi->name[PATH_MAX - 1] = '\0';

        if (compute_sha256(filepath, fi->checksum) < 0) continue;

        list->count++;
    }

    closedir(dir);
    return list;
}

FileList *scan_directory(const char *path, int recursive) {
    FileList *list = malloc(sizeof(FileList));
    list->count = 0;
    list->capacity = 16;
    list->files = malloc(list->capacity * sizeof(FileInfo));

    return scan_directory_recursive(path, recursive, list);
}

void compare_and_log(const char *path, FileList *old, FileList *new) {
    /* szukamy nowych i zmodyfikowanych plikow */
    for (int i = 0; i < new->count; i++) {
        int found = 0;
        for (int j = 0; j < old->count; j++) {
            if (strcmp(new->files[i].name, old->files[j].name) == 0) {
                found = 1;
                if (strcmp(new->files[i].checksum, old->files[j].checksum) != 0) {
                    syslog(LOG_INFO, "Zmodyfikowano: %s/%s", path, new->files[i].name);
                }
                break;
            }
        }
        if (!found) {
            syslog(LOG_INFO, "Dodano: %s/%s", path, new->files[i].name);
        }
    }

    /* szukamy usunietych plikow */
    for (int i = 0; i < old->count; i++) {
        int found = 0;
        for (int j = 0; j < new->count; j++) {
            if (strcmp(old->files[i].name, new->files[j].name) == 0) {
                found = 1;
                break;
            }
        }
        if (!found) {
            syslog(LOG_INFO, "Usunieto: %s/%s", path, old->files[i].name);
        }
    }
}

void free_list(FileList *list) {
    free(list->files);
    free(list);
}

void dump_state(const char *path, FileList *list) {
    syslog(LOG_INFO, "=== Stan obserwowanych plikow (%s) ===", path);
    for (int i = 0; i < list->count; i++) {
        syslog(LOG_INFO, "%s  %s", list->files[i].checksum, list->files[i].name);
    }
    syslog(LOG_INFO, "=== Koniec stanu (%d plikow) ===", list->count);
}

int main(int argc, char *argv[]) {
    pid_t pid, sid;
    int interval = 300;
    int recursive = 0;
    char *path = NULL;
    parse_args(argc, argv, &interval, &path, &recursive);

    pid = fork();
    if (pid < 0) {
        exit(EXIT_FAILURE);
    }
 
    if (pid > 0) {
        exit(EXIT_SUCCESS);
    }
 
    umask(0);
 
    openlog("file_system_monitoring", LOG_PID | LOG_CONS, LOG_DAEMON);
    syslog(LOG_INFO, "Demon uruchomiony, katalog: %s, interval: %d sekund, rekurencja: %s", path, interval, recursive ? "tak" : "nie");

    sid = setsid();
    if (sid < 0) {
        syslog(LOG_ERR, "setsid() nie powiodlo sie");
        exit(EXIT_FAILURE);
    }
 
    if (chdir("/") < 0) {
        syslog(LOG_ERR, "chdir() nie powiodlo sie");
        exit(EXIT_FAILURE);
    }
 
    close(STDIN_FILENO);
    close(STDOUT_FILENO);
    close(STDERR_FILENO);

    signal(SIGUSR1, handle_sigusr1);
    signal(SIGUSR2, handle_sigusr2);

    FileList *old_list = scan_directory(path, recursive);

    while (1) {
        wakeup_flag = 0;

        for (int i = 0; i < interval; i++) {
            sleep(1);
            if (wakeup_flag) {
                syslog(LOG_INFO, "SIGUSR1 - rozpoczynam skanowanie");
                break;
            }
            if (dump_flag) {
                syslog(LOG_INFO, "SIGUSR2 - rozpoczynam wypisywanie");
                dump_flag = 0;
                dump_state(path, old_list);
            }
        }

        if (!wakeup_flag) {
            syslog(LOG_INFO, "Timer - rozpoczynam skanowanie");
        }

        FileList *new_list = scan_directory(path, recursive);
        compare_and_log(path, old_list, new_list);
        free_list(old_list);
        old_list = new_list;
    }
 
    closelog();
    exit(EXIT_SUCCESS);
}