#define FUSE_USE_VERSION 26

#include <fuse.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#define MAX_FILES 128
#define MAX_NAME 255

struct tiny_file { // 文件定义
    int used;
    char name[MAX_NAME + 1];
    char *data;
    size_t size;
    mode_t mode;
};

static struct tiny_file files[MAX_FILES];

static struct tiny_file *find_file(const char *path) {
    if (!path || path[0] != '/') return NULL;
    if (strcmp(path, "/") == 0) return NULL;

    {
        const char *name = path + 1;
        if (strchr(name, '/')) {
            return NULL;
        }

        {
            int i;
            for (i = 0; i < MAX_FILES; i++) {
                if (files[i].used && strcmp(files[i].name, name) == 0) {
                    return &files[i];
                }
            }
        }
    }

    return NULL;
}

static struct tiny_file *alloc_file(const char *path) {
    if (!path || path[0] != '/') return NULL;
    if (strcmp(path, "/") == 0) return NULL;

    {
        const char *name = path + 1;
        if (*name == '\0' || strchr(name, '/')) {
            return NULL;
        }
        if (strlen(name) > MAX_NAME) {
            return NULL;
        }

        {
            int i;
            for (i = 0; i < MAX_FILES; i++) {
                if (!files[i].used) {
                    files[i].used = 1;
                    memset(files[i].name, 0, sizeof(files[i].name));
                    strcpy(files[i].name, name);
                    files[i].data = NULL;
                    files[i].size = 0;
                    files[i].mode = 0644;
                    return &files[i];
                }
            }
        }
    }

    return NULL;
}

static void free_file(struct tiny_file *f) {
    if (!f) return;
    free(f->data);
    f->data = NULL;
    f->size = 0;
    f->used = 0;
    f->name[0] = '\0';
    f->mode = 0;
}

static int tinyfs_getattr(const char *path, struct stat *stbuf) { // 文件属性读取
    struct tiny_file *f;

    memset(stbuf, 0, sizeof(struct stat));

    if (strcmp(path, "/") == 0) {
        stbuf->st_mode = S_IFDIR | 0755;
        stbuf->st_nlink = 2;
        return 0;
    }

    f = find_file(path);
    if (!f) {
        return -ENOENT;
    }

    stbuf->st_mode = S_IFREG | f->mode;
    stbuf->st_nlink = 1;
    stbuf->st_size = (off_t)f->size;
    return 0;
}

static int tinyfs_readdir(const char *path, void *buf, fuse_fill_dir_t filler,
                          off_t offset, struct fuse_file_info *fi) {
    int i;
    (void)offset;
    (void)fi;

    if (strcmp(path, "/") != 0) {
        return -ENOENT;
    }

    filler(buf, ".", NULL, 0);
    filler(buf, "..", NULL, 0);

    for (i = 0; i < MAX_FILES; i++) {
        if (files[i].used) {
            filler(buf, files[i].name, NULL, 0);
        }
    }

    return 0;
}

static int tinyfs_open(const char *path, struct fuse_file_info *fi) {
    struct tiny_file *f;
    int accmode;

    f = find_file(path);
    if (!f) {
        return -ENOENT;
    }

    accmode = fi->flags & O_ACCMODE;
    if (accmode != O_RDONLY && accmode != O_WRONLY && accmode != O_RDWR) {
        return -EACCES;
    }

    return 0;
}

static int tinyfs_read(const char *path, char *buf, size_t size, off_t offset,
                       struct fuse_file_info *fi) {
    struct tiny_file *f;
    (void)fi;

    f = find_file(path);
    if (!f) {
        return -ENOENT;
    }

    if ((size_t)offset >= f->size) {
        return 0;
    }

    if (offset + (off_t)size > (off_t)f->size) {
        size = f->size - offset;
    }

    memcpy(buf, f->data + offset, size);
    return (int)size;
}

static int tinyfs_write(const char *path, const char *buf, size_t size,
                        off_t offset, struct fuse_file_info *fi) {
    struct tiny_file *f;
    size_t new_size;
    char *new_data;
    (void)fi;

    f = find_file(path);
    if (!f) {
        return -ENOENT;
    }

    new_size = (size_t)offset + size;
    if (new_size > f->size) {
        new_data = (char *)realloc(f->data, new_size);
        if (!new_data) {
            return -ENOMEM;
        }

        if (new_size > f->size) {
            memset(new_data + f->size, 0, new_size - f->size);
        }

        f->data = new_data;
        f->size = new_size;
    }

    memcpy(f->data + offset, buf, size);
    return (int)size;
}

static int tinyfs_create(const char *path, mode_t mode,
                         struct fuse_file_info *fi) {
    struct tiny_file *f;
    (void)fi;

    if (find_file(path)) {
        return -EEXIST;
    }

    f = alloc_file(path);
    if (!f) {
        return -ENOSPC;
    }

    f->mode = mode & 0777;
    return 0;
}

static int tinyfs_truncate(const char *path, off_t size) {
    struct tiny_file *f;
    char *new_data;

    f = find_file(path);
    if (!f) {
        return -ENOENT;
    }

    if (size == 0) {
        free(f->data);
        f->data = NULL;
        f->size = 0;
        return 0;
    }

    new_data = (char *)realloc(f->data, (size_t)size);
    if (!new_data) {
        return -ENOMEM;
    }

    if ((size_t)size > f->size) {
        memset(new_data + f->size, 0, (size_t)size - f->size);
    }

    f->data = new_data;
    f->size = (size_t)size;
    return 0;
}

static int tinyfs_unlink(const char *path) {
    struct tiny_file *f;

    f = find_file(path);
    if (!f) {
        return -ENOENT;
    }

    free_file(f);
    return 0;
}

static int tinyfs_utimens(const char *path, const struct timespec tv[2]) {
    (void)path;
    (void)tv;
    return 0;
}

static struct fuse_operations tinyfs_ops = {
    .getattr  = tinyfs_getattr,
    .readdir  = tinyfs_readdir,
    .open     = tinyfs_open,
    .read     = tinyfs_read,
    .write    = tinyfs_write,
    .create   = tinyfs_create,
    .truncate = tinyfs_truncate,
    .unlink   = tinyfs_unlink,
    .utimens  = tinyfs_utimens,
};

int main(int argc, char *argv[]) {
    files[0].used = 1;
    strcpy(files[0].name, "hello.txt");
    files[0].data = strdup("Hello from tinyfs!\n");
    if (!files[0].data) {
        fprintf(stderr, "strdup failed\n");
        return 1;
    }
    files[0].size = strlen(files[0].data);
    files[0].mode = 0644;

    return fuse_main(argc, argv, &tinyfs_ops, NULL); // 安装文件系统
}