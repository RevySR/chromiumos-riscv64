/* Check the exported SDK interface against the r249 RISC-V UAPI. */
#include <asm/hwprobe.h>
#include <asm/vendor/thead.h>

_Static_assert(RISCV_HWPROBE_KEY_MISALIGNED_SCALAR_PERF == 9, "scalar perf key");
_Static_assert(RISCV_HWPROBE_KEY_MISALIGNED_VECTOR_PERF == 10, "vector perf key");
_Static_assert(RISCV_HWPROBE_MISALIGNED_VECTOR_UNKNOWN == 0, "unknown");
_Static_assert(RISCV_HWPROBE_MISALIGNED_VECTOR_SLOW == 2, "slow");
_Static_assert(RISCV_HWPROBE_MISALIGNED_VECTOR_FAST == 3, "fast");
_Static_assert(RISCV_HWPROBE_MISALIGNED_VECTOR_UNSUPPORTED == 4, "unsupported");
_Static_assert(RISCV_HWPROBE_KEY_VENDOR_EXT_THEAD_0 == 11, "T-Head vendor key");
_Static_assert(RISCV_HWPROBE_VENDOR_EXT_XTHEADVECTOR == 1, "XTheadVector bit");
