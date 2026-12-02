// Inspect the running Linux user ABI in the same binary on every CPU model.
#include <asm/hwprobe.h>
#include <errno.h>
#include <inttypes.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/auxv.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

#ifndef PR_PMLEN_SHIFT
#define PR_PMLEN_SHIFT 24  // Linux 6.13 UAPI
#endif

static int vector_sum(void)
{
    const uint32_t input[] = {2, 5, 11, 17};
    uint32_t output[4] = {0};
    unsigned long bytes, lanes;
    // Keep the binary's ISA baseline at RV64GC. The child alone executes V.
    __asm__ volatile(
        ".option push\n"
        ".option arch,+v\n"
        "vsetivli %[lanes], 4, e32, m1, ta, ma\n"
        "csrr %[bytes], vlenb\n"
        "vle32.v v8, (%[src])\n"
        "vadd.vi v8, v8, 3\n"
        "vse32.v v8, (%[dst])\n"
        ".option pop"
        : [bytes] "=&r"(bytes), [lanes] "=&r"(lanes)
        : [src] "r"(input), [dst] "r"(output) : "memory");
    printf("RVV vlen=%lu lanes=%lu sum=%u,%u,%u,%u\n", bytes * 8,
           lanes, output[0], output[1], output[2], output[3]);
    return !(bytes == 16 && lanes == 4 && output[0] == 5 && output[1] == 8 &&
             output[2] == 14 && output[3] == 20);
}

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    const int rva20 = strcmp(argv[1], "rva20") == 0;
    const int rva23 = strcmp(argv[1], "rva23") == 0;
    const int vector = rva23 || strcmp(argv[1], "rva22v") == 0;
    if (!rva20 && !vector && strcmp(argv[1], "rva22") != 0) return 2;
    setvbuf(stdout, NULL, _IONBF, 0);
    struct riscv_hwprobe caps[] = {
        {.key = RISCV_HWPROBE_KEY_BASE_BEHAVIOR},
        {.key = RISCV_HWPROBE_KEY_IMA_EXT_0},
        {.key = RISCV_HWPROBE_KEY_ZICBOZ_BLOCK_SIZE},
    };
    if (syscall(__NR_riscv_hwprobe, caps, 3, 0, NULL, 0) != 0) {
        perror("riscv_hwprobe");
        return 1;
    }
    const uint64_t ext = caps[1].value;
    const uint64_t fdc = RISCV_HWPROBE_IMA_FD | RISCV_HWPROBE_IMA_C;
    const uint64_t b = RISCV_HWPROBE_EXT_ZBA | RISCV_HWPROBE_EXT_ZBB |
                       RISCV_HWPROBE_EXT_ZBS | RISCV_HWPROBE_EXT_ZICBOZ;
    const uint64_t new23 = RISCV_HWPROBE_EXT_ZICOND | RISCV_HWPROBE_EXT_ZVBB |
                           RISCV_HWPROBE_EXT_ZFA;
    const unsigned long hwcap = getauxval(AT_HWCAP);
    printf("%s AT_HWCAP=%#lx hwprobe.base=%#" PRIx64
           " hwprobe.ext0=%#" PRIx64 " cboz=%" PRIu64 "\n", argv[1], hwcap,
           (uint64_t)caps[0].value, ext, (uint64_t)caps[2].value);
    if (caps[0].key < 0 || caps[1].key < 0 ||
        !(caps[0].value & RISCV_HWPROBE_BASE_BEHAVIOR_IMA) ||
        (ext & fdc) != fdc || !!(ext & RISCV_HWPROBE_IMA_V) != vector ||
        !!(hwcap & (1UL << ('V' - 'A'))) != vector ||
        (ext & b) != (rva20 ? 0 : b) ||
        (!rva20 && (caps[2].key < 0 || caps[2].value != 64)) ||
        (ext & new23) != (rva23 ? new23 : 0)) {
        fputs("Unexpected hwprobe/HWCAP capabilities\n", stderr);
        return 1;
    }

    const struct rlimit core = {0, 0};
    if (setrlimit(RLIMIT_CORE, &core) != 0) return 1;
    pid_t child = fork();
    if (child < 0) return 1;
    if (child == 0) _exit(vector_sum());
    int status;
    if (waitpid(child, &status, 0) != child) return 1;
    if (vector) {
        if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) return 1;
    } else {
        if (!WIFSIGNALED(status) || WTERMSIG(status) != SIGILL) return 1;
        puts("RVV instruction raised SIGILL on the scalar model");
    }
    if (rva23) {
        // The profile specifies pointer masking in the execution environment.
        // Report whether this kernel exposes the Linux API independently of V.
        if (prctl(PR_SET_TAGGED_ADDR_CTRL,
                  PR_TAGGED_ADDR_ENABLE | (7UL << PR_PMLEN_SHIFT), 0, 0, 0) < 0) {
            printf("Supm PMLEN=7 prctl unavailable: %s (%d)\n", strerror(errno), errno);
        } else {
            printf("Supm tagged-address control=%#x\n",
                   prctl(PR_GET_TAGGED_ADDR_CTRL, 0, 0, 0, 0));
        }
    }
    return 0;
}
