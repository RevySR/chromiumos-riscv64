# RISC-V QEMU storage firmware

These EDK2 pflash images run on the host's QEMU `virt` machine. A physical
board supplies its own UEFI firmware and a device description for its SoC.
The guest uses the standard RISC-V EFI loader on the disk in both cases.

Debian's RISC-V EDK2 2025.02 image includes NVMe and SATA drivers. To
boot a native SD card or eMMC, this QEMU variant also includes three
existing EDK2 drivers. `SdMmcPciHcDxe` drives the PCI SD host controller.
`SdDxe` and `EmmcDxe` expose their respective media to the EFI boot manager.
The patch lists them in the RISC-V platform build description and firmware
volume. The driver sources come from the pinned Debian EDK2 source package.

Build and verify the firmware from the port repository on Debian 13 amd64.

```sh
firmware/qemu-riscv64/build
fw="$PWD/work/efi/qemu-firmware"
(cd "$fw" && sha256sum -c SHA256SUMS)
EFI_CODE="$fw/RISCV_VIRT_CODE.fd" EFI_VARS_TEMPLATE="$fw/RISCV_VIRT_VARS.fd" \
    GUEST_STORAGE=sd scripts/run-qemu path/to/base.img
```

The build needs GNU make, a host C/C++ toolchain, `gcc-riscv64-linux-gnu`,
Python 3, `uuid-dev`, `acpica-tools`, `nasm`, `dpkg-dev`, `debian-keyring`,
`gpgv`, `patch`, `curl` and `xz-utils`. Source archives are verified with
SHA-256 and the Debian source descriptor signature. The output contains
the empty variable-store template, the firmware code and license notices.

Use QEMU 11.1.3 or a compatible version for the SD/eMMC controller. Debian
13 backports provides `qemu-system-riscv` and matching
`qemu-system-common` modules. Set `GUEST_STORAGE=emmc` for the eMMC model.
QEMU 10.0.13 accepts a user-created SD card. With this firmware the card
stays in the idle state during the identification sequence. Its eMMC
model cannot be attached to the `virt` machine from the command line.

The launcher uses SDHCI v3 with 64-bit ADMA for both card models.
With 4 GiB of guest RAM, the QEMU 11.1.3 SDMA controller can stall at
a 512 KiB boundary when EDK2 reads the r245 EFI kernel. ADMA completes
that read. QEMU's controller does not dispatch automatic CMD23. For its
eMMC model the launcher passes `sdhci.debug_quirks2=0x4000` to Linux
so the guest sends CMD23 explicitly before multiblock transfers.
Physical boards use their own controller and firmware.

The RISC-V platform and QEMU device documentation describe the firmware
and card models. [Debian EDK2](https://sources.debian.org/src/edk2/2025.02-8%2Bdeb13u1/),
[upstream platform](https://github.com/tianocore/edk2/tree/edk2-stable202502/OvmfPkg/RiscVVirt)
and [QEMU eMMC](https://www.qemu.org/docs/master/system/devices/emmc.html).
