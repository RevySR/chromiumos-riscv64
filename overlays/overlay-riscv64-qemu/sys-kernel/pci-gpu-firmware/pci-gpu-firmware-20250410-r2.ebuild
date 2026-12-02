# Distributed under the terms of the GNU General Public License v2

EAPI=7

inherit unpacker

DESCRIPTION="Firmware for AMD, Intel and Nouveau DRM drivers"
HOMEPAGE="https://packages.debian.org/source/trixie/firmware-nonfree"
pool="https://deb.debian.org/debian/pool/non-free-firmware/f/firmware-nonfree"
SRC_URI="
	${pool}/firmware-amd-graphics_${PV}-2_all.deb
	${pool}/firmware-intel-graphics_${PV}-2_all.deb
	${pool}/firmware-nvidia-graphics_${PV}-2_all.deb
"
S="${WORKDIR}"
LICENSE="LICENSE.amdgpu LICENSE.radeon LICENSE.i915 LICENCE.nvidia"
SLOT="0"
KEYWORDS="-* riscv"
RESTRICT="binchecks strip"
RDEPEND="sys-kernel/linux-firmware[-video_cards_amdgpu,-video_cards_radeon]"

src_install() {
	dodir /lib/firmware
	(
		cd usr/lib/firmware || die
		local blob blobs=( amdgpu )
		for blob in radeon/*.bin; do
			case ${blob##*/} in
				R[0-9]*|RV[0-9]*|RS[0-9]*) continue ;;
			esac
			blobs+=( "${blob}" )
		done
		# The Xe display and microcontroller firmware uses both directories.
		blobs+=( i915/{dg1_dmc_ver2_02,dg2_dmc_ver2_08,bmg_dmc}.bin
			i915/{dg1_guc_70,dg1_huc,dg2_guc_70}.bin xe/{bmg_guc_70,bmg_huc}.bin )
		# Turing and later reuse four boot files from earlier GPU families.
		blobs+=( nvidia/{tu*,ga*,ad*} nvidia/gp102/acr/{bl,unload_bl}.bin
			nvidia/gp107/gr/gpccs_bl.bin nvidia/gv100/gr/fecs_bl.bin )
		cp -a --parents --no-preserve=ownership "${blobs[@]}" "${ED}/lib/firmware/" || die
	) || die
	local dangling
	dangling=$(find "${ED}/lib/firmware" -xtype l -print -quit) || die
	[[ -z ${dangling} ]] || die "Dangling firmware link: ${dangling}"

	# All three Debian packages carry the same copyright file. Keep it in
	# the device image, whose install mask excludes /usr/share/doc.
	insinto "/usr/share/licenses/${PN}"
	doins usr/share/doc/firmware-amd-graphics/copyright
}
