// Count entries to the real RV64 kernels while preserving their arguments.
.macro count_call name, counter
.text
.p2align 2
.globl __wrap_\name
__wrap_\name:
    lla t0, \counter
    li t1, 1
    amoadd.w zero, t1, (t0)
    tail __real_\name
.endm

count_call I422ToARGBRow_C, media_scalar_rows
count_call I422ToARGBRow_RVV, media_vector_rows
count_call dav1d_cdef_filter_8x8_8bpc_rvv, media_vector_filters

.section .rodata
.globl media_ivf
media_ivf:
.incbin "three.ivf"
.globl media_ivf_end
media_ivf_end:
.section .note.GNU-stack,"",@progbits
