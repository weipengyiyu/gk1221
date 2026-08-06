/*
 * Copyright (c) XMEDIA. All rights reserved.
 */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <signal.h>
#include <pthread.h>

#ifdef UAC_COMPILE
#include "usb_audio.h"
#endif

#ifdef UVC_COMPILE
#include "usb_video.h"
#endif

#ifdef UAC_COMPILE
static int g_audio_exit = 0;
#endif

#ifdef UVC_COMPILE
static pthread_t g_thread_video;
static int g_video_exit = 0;
static int g_video_fd = -1;
#define VIDEO_FILE "video_stream.bin"
#define VBUFFER_SIZE (0x500000)

static void save_stream(char* data, int size)
{
	if (g_video_fd > 0) {
		//write(g_video_fd, data, size);
	}
}

static void* video_data_process(void* args)
{
	int dump_size = 0;
	char *buff = NULL;
	
	printf("USB Camera video start.\n");

	buff = malloc(VBUFFER_SIZE);
	if (buff == NULL) {
		printf("malloc fail.\n");
		goto EXIT;
	}

	g_video_fd = open(VIDEO_FILE, O_RDWR | O_TRUNC | O_CREAT, 0644);
	if (g_video_fd < 0) {
		printf("open %s fail.\n", VIDEO_FILE);
	}

	while (!g_video_exit) {
		dump_size = usb_video_dump(buff, VBUFFER_SIZE);
		if (dump_size > 0) {
			save_stream(buff, dump_size);
		}
	}

EXIT:
	if (buff != NULL) {
		free(buff);
		buff = NULL;
	}

	if (g_video_fd > 0) {
		close(g_video_fd);
		g_video_fd = -1;
	}

	printf("USB Camera video exit.\n");

	return NULL;
}
#endif

static void usb_camera_init(void)
{
#ifdef UAC_COMPILE
	usb_audio_init();
#endif
#ifdef UVC_COMPILE
	usb_video_init();
#endif
}

static void usb_camera_deinit(void)
{
#ifdef UAC_COMPILE
	usb_audio_deinit();
#endif
#ifdef UVC_COMPILE
	usb_video_deinit();
#endif
}

static void usb_camera_start(void)
{
#ifdef UAC_COMPILE
	usb_audio_start();
#endif
#ifdef UVC_COMPILE
	usb_video_open();
	usb_video_start();
	pthread_create(&g_thread_video, NULL, &video_data_process, NULL);
#endif
}

static void usb_camera_stop(void)
{
#ifdef UAC_COMPILE
	while (!g_audio_exit) {
		sleep(1);
	}
	usb_audio_stop();
#endif
#ifdef UVC_COMPILE
	pthread_join(g_thread_video, NULL);
	usb_video_stop();
	usb_video_close();
#endif
}

static void sample_handle_signal(int signo)
{
	signal(SIGINT, SIG_IGN);
	signal(SIGTERM, SIG_IGN);

	if (signo == SIGINT || signo == SIGTERM) {
#ifdef UAC_COMPILE
		g_audio_exit = 1;
#endif
#ifdef UVC_COMPILE
		g_video_exit = 1;
#endif
	}
}

int main(int argc, char* argv[])
{
	signal(SIGINT, sample_handle_signal);
	signal(SIGTERM, sample_handle_signal);

	usb_camera_init();

	usb_camera_start();

	usb_camera_stop();

	usb_camera_deinit();

	return 0;
}
