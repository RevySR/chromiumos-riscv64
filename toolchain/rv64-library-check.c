/* Exercise the board's shared libraries on the same input for each guest CPU. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/auxv.h>

#include <gcrypt.h>
#include <jpeglib.h>
#include <openssl/evp.h>
#include <png.h>
#include <zlib.h>
#include <zstd.h>

static unsigned char input[32768];
static unsigned char compressed[65536];
static unsigned char decoded[sizeof(input)];

static int check_zlib(void)
{
    uLongf size = sizeof(compressed);
    uLongf out_size = sizeof(decoded);
    return crc32(0, input, sizeof(input)) == 0x05cb6d43UL &&
           compress2(compressed, &size, input, sizeof(input), 6) == Z_OK &&
           uncompress(decoded, &out_size, compressed, size) == Z_OK &&
           out_size == sizeof(input) && memcmp(decoded, input, out_size) == 0;
}

static int check_zstd(void)
{
    size_t size = ZSTD_compress(compressed, sizeof(compressed), input, sizeof(input), 3);
    if (ZSTD_isError(size))
        return 0;
    memset(decoded, 0, sizeof(decoded));
    return ZSTD_decompress(decoded, sizeof(decoded), compressed, size) == sizeof(input) &&
           memcmp(decoded, input, sizeof(input)) == 0;
}

static int check_crypto(void)
{
    static const unsigned char sha256[] = {
        0x74, 0x4c, 0xcf, 0x13, 0x06, 0x71, 0x24, 0xc6, 0xbd, 0x72, 0x21, 0x66, 0x45, 0x92, 0x8e, 0xab,
        0xf8, 0x0c, 0xbc, 0x8e, 0xb2, 0xa6, 0x7a, 0x24, 0xa6, 0x1f, 0x41, 0xad, 0xab, 0xc7, 0x21, 0xf2
    };
    /* FIPS 197 AES-128 example. */
    static const unsigned char key[] = {
        0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f
    };
    static const unsigned char plain[] = {
        0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff
    };
    static const unsigned char encrypted[] = {
        0x69, 0xc4, 0xe0, 0xd8, 0x6a, 0x7b, 0x04, 0x30, 0xd8, 0xcd, 0xb7, 0x80, 0x70, 0xb4, 0xc5, 0x5a
    };
    unsigned char digest[EVP_MAX_MD_SIZE], cipher[sizeof(plain) + EVP_MAX_BLOCK_LENGTH];
    unsigned int digest_size = 0;
    int len = 0, tail = 0;
    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    int ok = ctx && EVP_Digest(input, sizeof(input), digest, &digest_size, EVP_sha256(), NULL) &&
             digest_size == sizeof(sha256) && memcmp(digest, sha256, sizeof(sha256)) == 0 &&
             EVP_EncryptInit_ex(ctx, EVP_aes_128_ecb(), NULL, key, NULL) &&
             EVP_CIPHER_CTX_set_padding(ctx, 0) &&
             EVP_EncryptUpdate(ctx, cipher, &len, plain, sizeof(plain)) &&
             EVP_EncryptFinal_ex(ctx, cipher + len, &tail) && len + tail == sizeof(encrypted) &&
             memcmp(cipher, encrypted, sizeof(encrypted)) == 0;
    EVP_CIPHER_CTX_free(ctx);
    return ok;
}

static int check_gcrypt(void)
{
    /* SHA-256 of 32 KiB of zero input encrypted with ChaCha20, all-zero
     * 256-bit key, 96-bit nonce and initial counter 0. */
    static const unsigned char expected[] = {
        0xa2, 0x32, 0x36, 0x85, 0xa9, 0x8d, 0x1f, 0xc2, 0xd0, 0xb2, 0x3e, 0x40, 0x67, 0x7a, 0x9b, 0xc9,
        0x52, 0xda, 0x7c, 0x64, 0xd2, 0x72, 0xe7, 0x1b, 0xc7, 0x3e, 0x42, 0xc7, 0x67, 0x97, 0x26, 0xd0
    };
    const unsigned char key[32] = {0}, nonce[12] = {0};
    unsigned char digest[sizeof(expected)];
    gcry_cipher_hd_t cipher;
    if (!gcry_check_version(NULL))
        return 0;
    char *features = gcry_get_config(0, "hwflist");
    if (!features)
        return 0;
    int has_v = strstr(features, ":riscv-v:") != NULL;
    printf("%s", features);
    gcry_free(features);
    if (has_v != !!(getauxval(AT_HWCAP) & (1UL << ('V' - 'A'))))
        return 0;
    if (gcry_cipher_open(&cipher, GCRY_CIPHER_CHACHA20, GCRY_CIPHER_MODE_STREAM, 0))
        return 0;
    memset(decoded, 0, sizeof(decoded));
    int ok = !gcry_cipher_setkey(cipher, key, sizeof(key)) &&
             !gcry_cipher_setiv(cipher, nonce, sizeof(nonce)) &&
             !gcry_cipher_encrypt(cipher, decoded, sizeof(decoded), NULL, 0);
    gcry_cipher_close(cipher);
    gcry_md_hash_buffer(GCRY_MD_SHA256, digest, decoded, sizeof(decoded));
    return ok && memcmp(digest, expected, sizeof(expected)) == 0;
}

static int check_png(void)
{
    static const unsigned char png[] = {
        0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44,
        0x52, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x01, 0x08, 0x06, 0x00, 0x00, 0x00, 0xf4,
        0x22, 0x7f, 0x8a, 0x00, 0x00, 0x00, 0x11, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9c, 0x63, 0x50,
        0x9d, 0x7a, 0xf9, 0xff, 0x1d, 0x3f, 0xe1, 0x06, 0x00, 0x14, 0x31, 0x04, 0x4a, 0x6e, 0x0e,
        0x37, 0xec, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82
    };
    static const unsigned char expected[] = {37, 149, 211, 255, 220, 78, 19, 128};
    unsigned char pixels[sizeof(expected)];
    png_image image = {.version = PNG_IMAGE_VERSION};
    int ok = png_image_begin_read_from_memory(&image, png, sizeof(png));
    image.format = PNG_FORMAT_RGBA;
    ok = ok && image.width == 2 && image.height == 1 &&
         png_image_finish_read(&image, NULL, pixels, 0, NULL) &&
         memcmp(pixels, expected, sizeof(expected)) == 0;
    png_image_free(&image);
    return ok;
}

static int check_jpeg(void)
{
    struct jpeg_error_mgr error;
    struct jpeg_compress_struct enc = {.err = jpeg_std_error(&error)};
    unsigned char *stream = NULL;
    unsigned long stream_size = 0;
    unsigned char row[16], pixels[sizeof(row)];
    JSAMPROW source = row, dest = pixels;
    memset(row, 32, 8);
    memset(row + 8, 224, 8);
    jpeg_create_compress(&enc);
    jpeg_mem_dest(&enc, &stream, &stream_size);
    enc.image_width = sizeof(row);
    enc.image_height = 8;
    enc.input_components = 1;
    enc.in_color_space = JCS_GRAYSCALE;
    jpeg_set_defaults(&enc);
    jpeg_set_quality(&enc, 100, TRUE);
    jpeg_start_compress(&enc, TRUE);
    while (enc.next_scanline < enc.image_height)
        jpeg_write_scanlines(&enc, &source, 1);
    jpeg_finish_compress(&enc);
    jpeg_destroy_compress(&enc);

    struct jpeg_decompress_struct dec = {.err = jpeg_std_error(&error)};
    jpeg_create_decompress(&dec);
    jpeg_mem_src(&dec, stream, stream_size);
    int ok = jpeg_read_header(&dec, TRUE) == JPEG_HEADER_OK && jpeg_start_decompress(&dec) &&
             dec.output_width == sizeof(row) && dec.output_height == 8 && dec.output_components == 1;
    while (ok && dec.output_scanline < dec.output_height)
        ok = jpeg_read_scanlines(&dec, &dest, 1) == 1 && memcmp(pixels, row, sizeof(row)) == 0;
    ok = ok && jpeg_finish_decompress(&dec);
    jpeg_destroy_decompress(&dec);
    free(stream);
    return ok;
}

int main(void)
{
    static const struct {
        const char *name;
        int (*run)(void);
    } checks[] = {{"zlib", check_zlib}, {"zstd", check_zstd}, {"OpenSSL", check_crypto},
                  {"libgcrypt", check_gcrypt},
                  {"libpng", check_png}, {"libjpeg", check_jpeg}};
    for (size_t i = 0; i < sizeof(input); ++i)
        input[i] = (unsigned char)(i * 37 + i / 64);
    for (size_t i = 0; i < sizeof(checks) / sizeof(checks[0]); ++i) {
        printf("%s ", checks[i].name);
        fflush(stdout);
        if (!checks[i].run()) {
            puts("FAIL");
            return EXIT_FAILURE;
        }
        puts("PASS");
    }
    return EXIT_SUCCESS;
}
