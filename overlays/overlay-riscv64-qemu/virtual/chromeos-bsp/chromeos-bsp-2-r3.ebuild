EAPI=7
DESCRIPTION="Board support for the RISC-V QEMU virt machine"
SLOT="0"
LICENSE="metapackage"
KEYWORDS="-* riscv"
RDEPEND="
	chromeos-base/chromeos-config-bsp
	>=chromeos-base/chromeos-login-0.0.2-r6156
	chromeos-base/v4l2-codec-rules
	media-libs/libv4l[utils]
	>=media-libs/minigbm-0.0.1-r811
	media-video/ffmpeg[encode,libdrm,v4l,vaapi]
	media-video/libva-utils
	sys-kernel/pci-gpu-firmware
	x11-libs/libva-intel-media-driver[video_cards_iHD_g12]
"
