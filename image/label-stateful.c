/* Apply the board's SELinux path rules to an unmounted ext4 image.
 * mkfs.ext4 -d has already copied the tree, its owners and other xattrs.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <ftw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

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

static int label_path(const char *path, const struct stat *st, int type,
                      struct FTW *walk)
{
    const char mount[] = "/mnt/stateful_partition";
    const char *relative = walk->level ? path + 1 : "/";
    const char *prefix = mount;
    const char *suffix = walk->level ? relative : "";
    struct ext2_xattr_handle *attrs;
    ext2_ino_t ino;
    char *context;

    if (type == FTW_NS || type == FTW_DNR) {
        perror(path);
        return 1;
    }
    /* The release builder also labels dev_image at its runtime bind mount. */
    if (strcmp(relative, "/dev_image") == 0 ||
        strncmp(relative, "/dev_image/", sizeof("/dev_image/") - 1) == 0) {
        prefix = "/usr/local";
        suffix = relative + strlen("/dev_image");
    }
    char *target;
    if (asprintf(&target, "%s%s", prefix, suffix) < 0) {
        perror("asprintf");
        return 1;
    }
    /* libselinux 3.0 can return a missing match without setting errno. */
    errno = ENOENT;
    if (selabel_lookup_raw(labels, &context, target, st->st_mode) < 0) {
        int missing = errno == ENOENT;
        if (!missing)
            perror(target);
        free(target);
        return missing ? 0 : 1;
    }
    free(target);
    check(ext2fs_namei(fs, EXT2_ROOT_INO, EXT2_ROOT_INO, relative, &ino), path);
    check(ext2fs_xattrs_open(fs, ino, &attrs), path);
    check(ext2fs_xattrs_read(attrs), path);
    check(ext2fs_xattr_set(attrs, "security.selinux", context, strlen(context) + 1), path);
    check(ext2fs_xattrs_close(&attrs), path);
    freecon(context);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 4) {
        fprintf(stderr, "usage: %s IMAGE SOURCE_DIRECTORY FILE_CONTEXTS\n", argv[0]);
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
    if (chdir(argv[2]) < 0 || nftw(".", label_path, 16, FTW_PHYS) != 0) {
        fprintf(stderr, "Cannot label the state tree at %s\n", argv[2]);
        return EXIT_FAILURE;
    }
    check(ext2fs_close_free(&fs), argv[1]);
    selabel_close(labels);
    return EXIT_SUCCESS;
}
