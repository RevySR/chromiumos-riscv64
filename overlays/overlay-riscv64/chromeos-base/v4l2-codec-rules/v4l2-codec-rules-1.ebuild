# Distributed under the terms of the GNU General Public License v2

EAPI=7
inherit toolchain-funcs udev

DESCRIPTION="Identify V4L2 codec device nodes for the Chromium GPU sandbox"
S="${WORKDIR}"
SLOT="0"
LICENSE="BSD-2"
KEYWORDS="-* riscv"
RDEPEND="virtual/udev"

src_unpack() {
	cp "${FILESDIR}"/{LICENSE,v4l2-codec-id.c} "${S}/" || die
}

src_compile() {
	"$(tc-getCC)" ${CPPFLAGS} ${CFLAGS} v4l2-codec-id.c \
		${LDFLAGS} -o v4l2-codec-id || die
}

src_install() {
	exeinto "$(get_udevdir)"
	doexe v4l2-codec-id
	udev_dorules "${FILESDIR}/60-v4l2-codec.rules"
}
