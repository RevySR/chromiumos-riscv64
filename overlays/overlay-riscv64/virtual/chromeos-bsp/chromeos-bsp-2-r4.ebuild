EAPI=7
DESCRIPTION="Board support for generic RV64 UEFI systems"
SLOT="0"
LICENSE="metapackage"
KEYWORDS="-* riscv"
RDEPEND="
	>=chromeos-base/chromeos-config-bsp-0.0.2-r1
	>=chromeos-base/chromeos-login-0.0.2-r6157
	chromeos-base/libchromeos-use-flags[gpu_sandbox_start_early,-gpu_sandbox_failures_not_fatal]
	chromeos-base/v4l2-codec-rules
	media-libs/libv4l[utils]
	>=media-libs/minigbm-0.0.1-r811
	media-video/ffmpeg[encode,libdrm,v4l,vaapi]
	media-video/libva-utils
	sys-kernel/pci-gpu-firmware
	x11-libs/libva-intel-media-driver[video_cards_iHD_g12]
"
