// SPDX-License-Identifier: BSD-2-Clause
#include <errno.h>
#include <fcntl.h>
#include <linux/media.h>
#include <linux/videodev2.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

enum format_types {
	RAW = 1,
	CODED = 2,
};

// Some compressed pixel layouts belong to scalers or ISPs. Only codec
// bitstreams used by R158 and the opt-in FWHT test driver identify a codec.
static bool video_bitstream(uint32_t fourcc)
{
	switch (fourcc) {
	case V4L2_PIX_FMT_H264:
	case V4L2_PIX_FMT_H264_SLICE:
	case V4L2_PIX_FMT_HEVC:
	case V4L2_PIX_FMT_HEVC_SLICE:
	case V4L2_PIX_FMT_VP8:
	case V4L2_PIX_FMT_VP8_FRAME:
	case V4L2_PIX_FMT_VP9:
	case V4L2_PIX_FMT_VP9_FRAME:
	case v4l2_fourcc('A', 'V', '0', '1'):  // Stateful AV1 in R158.
	case V4L2_PIX_FMT_AV1_FRAME:
	case V4L2_PIX_FMT_FWHT:
	case V4L2_PIX_FMT_FWHT_STATELESS:
		return true;
	default:
		return false;
	}
}

static int queue_formats(int fd, enum v4l2_buf_type queue)
{
	struct v4l2_fmtdesc format = { .type = queue };
	int types = 0;

	while (ioctl(fd, VIDIOC_ENUM_FMT, &format) == 0) {
		if (video_bitstream(format.pixelformat))
			types |= CODED;
		else if (!(format.flags & V4L2_FMT_FLAG_COMPRESSED))
			types |= RAW;
		format.index++;
	}
	return errno == EINVAL ? types : 0;
}

static void identify_video(int fd)
{
	struct v4l2_capability cap = {};
	if (ioctl(fd, VIDIOC_QUERYCAP, &cap) < 0)
		return;
	uint32_t flags = cap.capabilities & V4L2_CAP_DEVICE_CAPS ?
			 cap.device_caps : cap.capabilities;
	// Chrome queues multiplanar memory-to-memory buffers. A capture device
	// can also report compressed formats, so checking formats alone would
	// expose a camera to the video codec sandbox.
	if (!(flags & V4L2_CAP_VIDEO_M2M_MPLANE) || !(flags & V4L2_CAP_STREAMING) ||
	    (flags & (V4L2_CAP_VIDEO_CAPTURE | V4L2_CAP_VIDEO_CAPTURE_MPLANE)))
		return;

	int input = queue_formats(fd, V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE);
	int output = queue_formats(fd, V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE);
	if ((input & CODED) && (output & RAW))
		puts("CROS_V4L2_DECODE=1");
	if ((input & RAW) && (output & CODED))
		puts("CROS_V4L2_ENCODE=1");
}

static void identify_media(int fd)
{
	struct media_v2_topology topology = {};
	if (ioctl(fd, MEDIA_IOC_G_TOPOLOGY, &topology) < 0 || !topology.num_entities)
		return;
	struct media_v2_entity *entities = calloc(topology.num_entities, sizeof(*entities));
	if (!entities)
		return;
	topology.ptr_entities = (uintptr_t)entities;
	if (ioctl(fd, MEDIA_IOC_G_TOPOLOGY, &topology) == 0) {
		bool decoder = false;
		for (unsigned int i = 0; i < topology.num_entities; i++) {
			switch (entities[i].function) {
			case MEDIA_ENT_F_PROC_VIDEO_DECODER:
				decoder = true;
				break;
			case MEDIA_ENT_F_PROC_VIDEO_ENCODER:
			case MEDIA_ENT_F_IO_V4L:
				break;
			default:
				// Do not expose a mixed camera or ISP graph.
				goto out;
			}
		}
		if (decoder)
			puts("MEDIA_DEVICE_TYPE=decoder");
	}
out:
	free(entities);
}

int main(int argc, char **argv)
{
	if (argc != 3)
		return EXIT_FAILURE;
	int fd = open(argv[2], O_RDONLY | O_NONBLOCK | O_CLOEXEC | O_NOFOLLOW);
	if (fd < 0)
		return EXIT_FAILURE;
	if (strcmp(argv[1], "video") == 0)
		identify_video(fd);
	else if (strcmp(argv[1], "media") == 0)
		identify_media(fd);
	close(fd);
	return EXIT_SUCCESS;
}
