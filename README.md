# ChromiumOS for RISC-V

> [!WARNING]
> These development images come with no guarantee of quality.

Build ChromiumOS R158 (16868.37.0) with Linux 6.12 for RV64 UEFI systems.
The image targets are QEMU `virt` (`qemu`), Milk-V Pioneer (`sg2042`)
and Sophgo SRD3-10 (`sg2044`). They share the `riscv64` package set and
use the device tree supplied by UEFI. A board profile selects the kernel serial
console. With no target selected, the default `generic` image uses the
firmware console selection.

## Build an image

Select the target and build from the repository root as a regular user.

```sh
export IMAGE_BOARD=sg2042      # qemu, sg2042 or sg2044
scripts/build-image
```

The first build fetches the pinned sources and prepares the SDK. To select
another target for one build, use `scripts/build-image --board sg2044`.
Use `scripts/build-image --board all` to build the software once and write
separate QEMU, SG2042 and SG2044 disks.

For subsequent builds, choose the command that matches your change.

| Command | Result |
| --- | --- |
| `scripts/build-image --incremental` | Rebuild Ash in the existing Ninja output, update board packages and assemble a disk. |
| `scripts/build-image --from-packages` | Assemble a disk offline from the existing board packages. |

The build prints each output path. Single-target disks are at
`work/sdk/var/lib/riscv64/images/<target>.*/base.img`. An `all` build
writes `qemu.img`, `sg2042.img` and `sg2044.img` under `all.*/disks/`
in the same images directory.

On Debian 13 amd64 the host needs Git, curl, GnuPG, Python 3,
`build-essential`, `pkgconf`, `bubblewrap`, `uidmap`, `util-linux`, `zstd`,
`gcc-riscv64-linux-gnu`, `g++-riscv64-linux-gnu`,
`libc6-dev-riscv64-cross` and `qemu-user`. Enable unprivileged user
namespaces and assign subordinate UIDs and GIDs to the build user. Set a
Git committer name and email so the build can apply the patch series.

## Boot

For QEMU, install `qemu-system-misc` and `qemu-efi-riscv64`. Pass the path
to the QEMU or generic disk.

```sh
DISPLAY_BACKEND=gtk scripts/run-qemu /path/to/base.img
```

On a board, write the whole `base.img` to a drive with 512-byte logical
sectors and at least 8 GiB of space. Select the drive in the UEFI boot menu.
