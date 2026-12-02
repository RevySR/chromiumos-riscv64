// Decode three Chromium AV1 frames and convert every pixel with libyuv.
#define _GNU_SOURCE
#include <dav1d/dav1d.h>
#include <libyuv/convert_argb.h>
#include <libyuv/cpu_id.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/auxv.h>
#include <sys/wait.h>
#include <unistd.h>

extern const uint8_t media_ivf[], media_ivf_end[];
extern unsigned dav1d_get_cpu_flags_riscv(void);
unsigned media_scalar_rows, media_vector_rows, media_vector_filters;

enum { WIDTH = 320, HEIGHT = 240, FRAMES = 3 };
static uint8_t converted[WIDTH * HEIGHT * 4], reference_argb[sizeof(converted)];

static uint64_t hash_bytes(uint64_t hash, const uint8_t *data, size_t length) {
    for (size_t i = 0; i < length; ++i)
        hash = (hash ^ data[i]) * UINT64_C(1099511628211);
    return hash;
}

static int convert_frame(const Dav1dPicture *pic, uint8_t *out) {
    return I420ToARGB(pic->data[0], pic->stride[0], pic->data[1], pic->stride[1],
                      pic->data[2], pic->stride[1], out, WIDTH * 4, WIDTH, HEIGHT);
}

static int check_media(int expect_vectors, int expect_proc) {
    const int has_proc = access("/proc/cpuinfo", R_OK) == 0;
    const int kernel_v = !!(getauxval(AT_HWCAP) & (1UL << ('V' - 'A')));
    const int yuv = InitCpuFlags(), dav = dav1d_get_cpu_flags_riscv();
    printf("media proc=%d hwcap_v=%d libyuv_v=%d libyuv_zvfh=%d dav1d_v=%d\n",
           has_proc, kernel_v, !!(yuv & kCpuHasRVV), !!(yuv & kCpuHasRVVZVFH), dav & 1);
    if (has_proc != expect_proc || kernel_v != expect_vectors ||
        !!(yuv & kCpuHasRVV) != expect_vectors || (dav & 1) != expect_vectors)
        return 1;

    Dav1dSettings settings;
    Dav1dContext *decoder = NULL;
    dav1d_default_settings(&settings);
    settings.n_threads = 1;
    settings.max_frame_delay = 1;
    if (dav1d_open(&decoder, &settings) < 0) return 1;

    uint64_t yuv_hash = UINT64_C(14695981039346656037), argb_hash = yuv_hash;
    unsigned frames = 0;
    const uint8_t *packet = media_ivf + 32;
    Dav1dData data = {0};
    Dav1dPicture pic = {0};
    int ok = 0;
    while (packet < media_ivf_end) {
        if (media_ivf_end - packet < 12) goto out;
        uint32_t length;
        memcpy(&length, packet, sizeof(length));  // IVF and RV64 are little endian.
        packet += 12;
        if (!length || length > (size_t)(media_ivf_end - packet)) goto out;
        uint8_t *dest = dav1d_data_create(&data, length);
        if (!dest) goto out;
        memcpy(dest, packet, length);
        packet += length;
        if (dav1d_send_data(decoder, &data) || dav1d_get_picture(decoder, &pic))
            goto out;
        if (pic.p.w != WIDTH || pic.p.h != HEIGHT || pic.p.bpc != 8 ||
            pic.p.layout != DAV1D_PIXEL_LAYOUT_I420) goto out;

        for (int plane = 0; plane < 3; ++plane) {
            int width = plane ? WIDTH / 2 : WIDTH, height = plane ? HEIGHT / 2 : HEIGHT;
            const uint8_t *row = pic.data[plane];
            for (int y = 0; y < height; ++y, row += pic.stride[plane != 0])
                yuv_hash = hash_bytes(yuv_hash, row, width);
        }
        if (convert_frame(&pic, converted)) goto out;
        unsigned dispatched_scalar = media_scalar_rows;
        MaskCpuFlags(1);
        if (convert_frame(&pic, reference_argb)) goto out;
        InitCpuFlags();
        media_scalar_rows = dispatched_scalar;  // Exclude the reference call.
        if (memcmp(converted, reference_argb, sizeof(converted))) goto out;
        argb_hash = hash_bytes(argb_hash, converted, sizeof(converted));
        ++frames;
        dav1d_picture_unref(&pic);
    }

    printf("media frames=%u yuv=%016" PRIx64 " argb=%016" PRIx64
           " cdef8_rvv=%u libyuv_rvv_rows=%u libyuv_c_rows=%u\n",
           frames, yuv_hash, argb_hash, media_vector_filters, media_vector_rows,
           media_scalar_rows);
    // FNV-1a over the FFmpeg reference: the first three yuv420p frames of
    // media/test/data/test-25fps.av1.ivf, in Y, U, V plane order.
    ok = frames == FRAMES && yuv_hash == UINT64_C(0x1dcacd4877e17025) &&
         !!media_vector_filters == expect_vectors &&
         media_vector_rows == (expect_vectors ? FRAMES * HEIGHT : 0) &&
         media_scalar_rows == (expect_vectors ? 0 : FRAMES * HEIGHT);
out:
    dav1d_picture_unref(&pic);
    dav1d_data_unref(&data);
    dav1d_close(&decoder);
    return ok ? 0 : 1;
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    int vectors = !strcmp(argv[1], "rva22v") || !strcmp(argv[1], "rva23");
    if (!vectors && strcmp(argv[1], "rva20") && strcmp(argv[1], "rva22")) return 2;
    setvbuf(stdout, NULL, _IONBF, 0);

    // Start the child before any library probes or caches CPU capabilities.
    char empty[] = "/run/media-noproc.XXXXXX";
    if (!mkdtemp(empty)) { perror("mkdtemp"); return 1; }
    pid_t child = fork();
    if (child == 0) {
        if (chroot(empty) || chdir("/")) { perror("chroot"); _exit(1); }
        _exit(check_media(vectors, 0));
    }
    int status;
    int waited = child > 0 && waitpid(child, &status, 0) == child;
    if (rmdir(empty) || !waited || !WIFEXITED(status) || WEXITSTATUS(status)) return 1;
    return check_media(vectors, 1);
}
