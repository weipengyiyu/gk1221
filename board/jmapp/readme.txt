ffplay -f rawvideo -pixel_format nv21 -video_size 3840x2160 -framerate 24 vpss_och0_3840x2160_nv21_493_365_seg000.yuv



ffplay -f rawvideo -pixel_format nv21 -video_size 1920x1080 -framerate 24 vpss_och2_1920x1080_nv21_521_365_seg000.yuv


ffplay -v verbose -rtsp_transport tcp rtsp://admin:admin123@192.168.1.123/livestream/0

ffplay -f rawvideo -pixel_format nv21 -video_size 1920x1080 -framerate 30 vpss_och2_1920x1080_nv21_xxx_seg000.yuv


