EAPI=7

inherit appid cros-unibuild

DESCRIPTION="Model configuration for the generic RV64 UEFI board"
S="${WORKDIR}"
SLOT="0/${PVR}"
LICENSE="BSD-Google"
KEYWORDS="-* riscv"

src_install() {
	install_model_files
	doappid "{BA7CFB7C-44C3-5E8F-8D1F-5A809C96E573}" REFERENCE
}
