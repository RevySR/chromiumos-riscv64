# Copyright 1999-2010 Gentoo Foundation
# Distributed under the terms of the GNU General Public License v2

EAPI=7
PYTHON_COMPAT=( python3_11 )

# Use the Mesa source of the release-R158 mesa-iris-24.2.3-r209 package.
CROS_WORKON_COMMIT="303e956c226e019052df21b99bfc9a8c913bfd67"
CROS_WORKON_TREE="83dfd58d15135d69f71aabceb32d81471ae6d1f9"
CROS_WORKON_PROJECT="chromiumos/third_party/mesa"
CROS_WORKON_LOCALNAME="mesa-iris"
CROS_WORKON_EGIT_BRANCH="chromeos-iris"

inherit meson cros-workon cros-sanitizers python-any-r1

DESCRIPTION="Mesa EGL and Gallium drivers for the RV64 QEMU board"
HOMEPAGE="https://mesa3d.org/"
LICENSE="MIT SGI-B-2.0"
SLOT="0"
KEYWORDS="-* riscv"
IUSE="egl gbm gles2 llvm video_cards_llvmpipe video_cards_virgl"
REQUIRED_USE="video_cards_llvmpipe? ( llvm )
	|| ( video_cards_llvmpipe video_cards_virgl )"

RDEPEND="
	dev-libs/expat
	sys-libs/zlib
	virtual/libudev:=
	>=x11-libs/libdrm-2.4.110
"
DEPEND="${RDEPEND}
	llvm? ( sys-devel/llvm:15= )
"
BDEPEND="
	sys-devel/bison
	sys-devel/flex
	virtual/pkgconfig
	$(python_gen_any_dep '
		dev-python/mako[${PYTHON_USEDEP}]
		dev-python/packaging[${PYTHON_USEDEP}]
		dev-python/ply[${PYTHON_USEDEP}]
		dev-python/pyyaml[${PYTHON_USEDEP}]
	')
"

PATCHES=(
	"${FILESDIR}/0001-orcjit-avoid-mcjit-references.patch"
	"${FILESDIR}/0002-orcjit-link-static-component.patch"
)

python_check_deps() {
	python_has_version -b "dev-python/mako[${PYTHON_USEDEP}]" \
		"dev-python/packaging[${PYTHON_USEDEP}]" \
		"dev-python/ply[${PYTHON_USEDEP}]" \
		"dev-python/pyyaml[${PYTHON_USEDEP}]"
}

src_configure() {
	sanitizers-setup-env
	cros_optimize_package_for_speed
	local drivers=()
	use video_cards_llvmpipe && drivers+=( llvmpipe )
	use video_cards_virgl && drivers+=( virgl )
	if use llvm; then
		export LLVM_CONFIG=${SYSROOT}/usr/lib/llvm/bin/llvm-config-host
	fi
	local gallium_drivers="${drivers[*]}"
	emesonargs+=(
		-Dgallium-drivers="${gallium_drivers// /,}"
		# R158's virtio GPU sandbox opens /usr/lib64/libgallium_dri.so.
		-Dunversion-libgallium=true
		-Dllvm-orcjit=true
		$(meson_feature llvm)
		-Dshared-llvm=disabled
		$(meson_feature egl)
		$(meson_feature gbm)
		$(meson_feature gles2)
		-Dgles1=disabled
		-Dglvnd=disabled
		-Dglx=disabled
		-Dplatforms=
		-Dgallium-va=disabled
		-Dgallium-vdpau=disabled
		-Dgallium-xa=disabled
		-Dvulkan-drivers=
		-Dexecmem=false
		-Dshader-cache-default=false
		-Dshared-glapi=enabled
		-Dzstd=disabled
	)
	meson_src_configure
}

src_install() {
	meson_src_install
	# The device SDK gets these headers from x11-drivers/opengles-headers.
	rm -f "${ED}"/usr/include/{EGL,GLES2,GLES3,KHR}/*.h || die
}
