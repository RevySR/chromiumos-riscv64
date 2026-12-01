EAPI=7
inherit multilib-minimal

DESCRIPTION="Foreign function interface with the Linux RISC-V calling convention"
HOMEPAGE="https://sourceware.org/libffi/"
SRC_URI="https://github.com/libffi/libffi/releases/download/v${PV}/${P}.tar.gz"
LICENSE="MIT"
SLOT="0/8"
KEYWORDS="-* riscv"
IUSE="static-libs"

ECONF_SOURCE="${S}"

multilib_src_configure() {
	econf --disable-multi-os-directory "$(use_enable static-libs static)"
}
