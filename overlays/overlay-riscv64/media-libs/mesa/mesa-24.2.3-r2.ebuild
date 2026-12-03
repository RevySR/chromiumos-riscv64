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

DESCRIPTION="Mesa EGL and Gallium drivers for RISC-V boards"
HOMEPAGE="https://mesa3d.org/"
LICENSE="MIT SGI-B-2.0"
SLOT="0"
KEYWORDS="-* riscv"
IUSE="egl gbm gles2 llvm vaapi video_cards_iris video_cards_llvmpipe video_cards_nouveau
	video_cards_r600 video_cards_radeonsi video_cards_virgl"
REQUIRED_USE="
	vaapi? ( || ( video_cards_nouveau video_cards_r600 video_cards_radeonsi video_cards_virgl ) )
	video_cards_llvmpipe? ( llvm )
	video_cards_r600? ( llvm )
	video_cards_radeonsi? ( llvm )
	|| ( video_cards_iris video_cards_llvmpipe video_cards_nouveau
		video_cards_r600 video_cards_radeonsi video_cards_virgl )
"

RDEPEND="
	dev-libs/expat
	sys-libs/zlib
	virtual/libudev:=
	>=x11-libs/libdrm-2.4.110
	vaapi? ( >=x11-libs/libva-2.0.0:= )
	video_cards_r600? ( x11-libs/libdrm[video_cards_radeon] )
	video_cards_radeonsi? (
		>=x11-libs/libdrm-2.4.121[video_cards_amdgpu,video_cards_radeon]
		virtual/libelf:=
	)
"
DEPEND="${RDEPEND}
	llvm? ( sys-devel/llvm:15= )
	video_cards_llvmpipe? ( sys-devel/llvm:15[llvm_targets_RISCV] )
	video_cards_r600? ( sys-devel/llvm:15[llvm_targets_AMDGPU] )
	video_cards_radeonsi? ( sys-devel/llvm:15[llvm_targets_AMDGPU] )
"
BDEPEND="
	sys-devel/bison
	sys-devel/flex
	virtual/pkgconfig
	video_cards_iris? ( dev-util/intel_clc:$(ver_cut 1-2) )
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

src_prepare() {
	default
	if use video_cards_iris; then
		# Use the SDK's host shader compiler for this Mesa major.minor.
		sed -i "s/find_program('intel_clc'/find_program('intel_clc-$(ver_cut 1-2)'/" \
			src/intel/compiler/meson.build || die
	fi
}

src_configure() {
	sanitizers-setup-env
	cros_optimize_package_for_speed
	local drivers=()
	use video_cards_iris && drivers+=( iris )
	use video_cards_llvmpipe && drivers+=( llvmpipe )
	use video_cards_nouveau && drivers+=( nouveau )
	use video_cards_r600 && drivers+=( r600 )
	use video_cards_radeonsi && drivers+=( radeonsi )
	use video_cards_virgl && drivers+=( virgl )
	if use vaapi; then
		# libva's ChromeOS DRM loader uses this directory.
		emesonargs+=( -Dva-libs-path="$(get_libdir)/va/drivers" -Dvideo-codecs=all )
	fi
	use video_cards_iris && emesonargs+=( -Dintel-clc=system )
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
		$(meson_feature vaapi gallium-va)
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
	# Chromium's AMD pre-sandbox hook opens the legacy DRI pathname.
	if use video_cards_radeonsi; then
		dosym ../libgallium_dri.so "/usr/$(get_libdir)/dri/radeonsi_dri.so"
	fi
	# The device SDK gets these headers from x11-drivers/opengles-headers.
	rm -f "${ED}"/usr/include/{EGL,GLES2,GLES3,KHR}/*.h || die
}
