EAPI=7

inherit cros-unibuild

DESCRIPTION="Model configuration for the QEMU RISC-V virt board"
S="${WORKDIR}"
SLOT="0/${PVR}"
LICENSE="BSD-Google"
KEYWORDS="-* riscv"

src_install() {
	install_model_files
}
