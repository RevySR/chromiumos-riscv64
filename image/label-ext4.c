/* Apply the board's runtime SELinux path rules to an unmounted ext4 image. */
#define _GNU_SOURCE
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <ext2fs/ext2fs.h>
#include <selinux/label.h>
#include <selinux/selinux.h>

static ext2_filsys fs;
static struct selabel_handle *labels;

static void check(errcode_t error, const char *path)
{
    if (error) {
        fprintf(stderr, "%s: %s\n", path, error_message(error));
        exit(EXIT_FAILURE);
    }
}

static void label_tree(ext2_ino_t ino, const char *path);

static int label_entry(ext2_ino_t dir, int type, struct ext2_dir_entry *entry,
                       int offset, int block_size, char *buf, void *parent)
{
    (void)dir;
    (void)offset;
    (void)block_size;
    (void)buf;
    if (type != DIRENT_OTHER_FILE)
        return 0;

    char *path;
    if (asprintf(&path, "%s/%.*s", (const char *)parent,
                 ext2fs_dirent_name_len(entry), entry->name) < 0) {
        perror("asprintf");
        exit(EXIT_FAILURE);
    }
    label_tree(entry->inode, path);
    free(path);
    return 0;
}

static void label_tree(ext2_ino_t ino, const char *path)
{
    struct ext2_inode inode;
    struct ext2_xattr_handle *attrs;
    char *context;

    /* The release builder also labels dev_image at its runtime bind mount. */
    if (strcmp(path, "/mnt/stateful_partition/dev_image") == 0)
        path = "/usr/local";

    check(ext2fs_read_inode(fs, ino, &inode), path);
    /* libselinux 3.0 can return a missing match without setting errno. */
    errno = ENOENT;
    if (selabel_lookup_raw(labels, &context, path, inode.i_mode) == 0) {
        check(ext2fs_xattrs_open(fs, ino, &attrs), path);
        check(ext2fs_xattrs_read(attrs), path);
        check(ext2fs_xattr_set(attrs, "security.selinux", context, strlen(context) + 1), path);
        check(ext2fs_xattrs_close(&attrs), path);
        freecon(context);
    } else if (errno != ENOENT) {
        perror(path);
        exit(EXIT_FAILURE);
    }

    if (LINUX_S_ISDIR(inode.i_mode))
        check(ext2fs_dir_iterate2(fs, ino, 0, NULL, label_entry, (void *)path), path);
}

int main(int argc, char **argv)
{
    if (argc != 4) {
        fprintf(stderr, "usage: %s IMAGE MOUNT_POINT FILE_CONTEXTS\n", argv[0]);
        return EXIT_FAILURE;
    }
    const struct selinux_opt opt = {SELABEL_OPT_PATH, argv[3]};
    labels = selabel_open(SELABEL_CTX_FILE, &opt, 1);
    if (!labels) {
        perror(argv[3]);
        return EXIT_FAILURE;
    }
    initialize_ext2_error_table();
    check(ext2fs_open(argv[1], EXT2_FLAG_RW | EXT2_FLAG_64BITS, 0, 0, unix_io_manager, &fs), argv[1]);
    check(ext2fs_read_bitmaps(fs), argv[1]);
    label_tree(EXT2_ROOT_INO, argv[2]);
    check(ext2fs_close_free(&fs), argv[1]);
    selabel_close(labels);
    return EXIT_SUCCESS;
}
