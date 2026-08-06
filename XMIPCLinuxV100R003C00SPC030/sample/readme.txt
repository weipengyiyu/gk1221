各用例使用说明:
    sample_vio：
        功能描述：mpp框架串联
        命令格式：./sample_vio [index]
            0 vi在线vpss在线
            1 vi离线vpss离线
            2 vi离线vpss离线,wdr模式
            3 vi离线vpss离线, 防抖
            4 vi离线vpss离线,ldc+spread
            5 vi离线vpss离线,鱼眼
            6 vi离线vpss离线,拼接(os05a10)
            7 vi离线vpss离线,拼接(平面/柱面)(os05a10)
            8 vi离线vpss离线,融合(放射/投影)(os04c10)
            10 vi离线vpss离线,vo显示
            11 vi离线vpss离线,vi选择线性/wdr切换
            12 vi离线vpss离线,分辨率切换(8M/2M)
        注意： 1 双目拼接适配的sensor为os05a10 mcf适配的os04c10
    sample_ainr:
        功能描述：ai isp 功能使用
        命令格式：./sample_ainr [index]
           0  单路线性ainr 25fp
           1  单路线性ainr(pipe1压缩) 25fps
    sample_region:
        功能描述：region功能使用
        命令格式：./sample_region [index]
            1 vpss.overlayex
            2 vpss.cover
            3 vpss.mosaic
            4 vpss.mosaicex
            5 vpss.cornerex(指定区域画角框)
            6 vo.overlayex
            7 vo.coverex
            8 vo. cornerex
            9 venc.overlay
        注意： 1 部分功能需要准备相应的输入文件
               2 部分功能需要用到vo，此时需要配置显示的驱动，可参考vo下面的readme
    sample_ircut:
        功能描述：ircut功能使用
        命令格式：./sample_ircut [dev] [index]
            dev: use vi-dev num
            index:
                0  ir模式切换到normal模式
                1  normal模式切换到ir模式
        注：运行此程序,先确保图像采集程序运行比如sample_venc

    sample_ir:
        功能描述：红外功能
        命令格式：具体参考ir目录下的readme

    sample_venc：
        功能描述：采集编码用例
        命令格式：
        1)./sample_venc [index]
            0 卷绕/低延时 h265+h264编码 主码流+子码流+jpeg
            1 h265+h264编码 主码流+子码流
            2 h265+h264编码 qpmap
            3 h265+h264编码 roi
            4 jpeg/mjpeg编码
        2)./sample_venc [nv21 yuv file] + [width] + [height] + [target format]
            target format = h265, h264, jpeg, mjpeg

    sample_vdec：
        功能描述：解码用例
        命令格式：./sample_vdec vfile vtype -[options]
                vfile  input file
                vtype: h264/h265
                options:
                    -w       user set dec width
                    -h       user set dec height
                    -once    send stream one time only
                    -frame   send stream by frame
                    -lcd     display by lcd
                    -mipi    display by mipi
                    -fps     display fps
                    -usd     enable userdata decode
                    -bypass  decode only, not bind vpss vo
        注意： 1 部分功能需要准备相应的输入文件
               2 部分功能需要用到vo，此时需要配置显示的驱动，可参考vo下面的readme

    sample_vo：
        功能描述：vo用例
        命令格式：
            0 单si9024(hdmi) bt1120输出，可配置显示路数(1/4),以及区域模式
              ./sample_vo 0 [vo_chn_num] [screen0_TYPE] [vo_part_mode]
                vo_chn_num：             图像路数1~4
                screen0_TYPE：           0 lcd(800x480) 1 mipi(800x1280) 2 bt1120(1920x1080) 3 lvds(800x1280) 4 bt656(1280x720)
                vo_part_mode：           0 单区域模式 1 多区域模式
            1 mipi输出+bt1120输出
              ./sample_vo 1 [vo_chn_num] [screen0_TYPE] [screen1_TYPE] [vo_part_mode]
                vo_chn_num：             图像路数1~4
                screen0/1_TYPE：     显示接口 0 lcd(800x480) 1 mipi(800x1280) 2 bt1120(1920x1080) 3 lvds(800x1280) 4 bt656(1280x720)
                vo_part_mode：           0 单区域模式 1 多区域模式

            2 vdec->vpss->vo显示通路(1路)
             ./sample_vo 2 [vdec_config] [vdec_pts_increase] [vpss_mode] [vo_mode] [screen0_TYPE]
                vdec_config：            0~9 解码通道配置，具体可参考代码g_vo_vdec_param变量
                vdec_pts_increase：      帧间隔
                vpss_mode：          0 user  1 auto
                vo_mode：                0 单区域模式 1 多区域模式
                screen0_TYPE：           显示接口 0 lcd(800x480) 1 mipi(800x1280) 2 bt1120(1920x1080) 3 lvds(800x1280) 4 bt656(1280x720)

            3 vdec->vpss->vo显示通路(4路)
             ./sample_vo 3 [vdec_config] [vdec_pts_increase] [vpss_mode] [vo_mode] [screen0_TYPE]
                vdec_config：            0~9 解码通道配置，具体可参考代码g_vo_vdec_param变量
                vdec_pts_increase：      帧间隔
                vpss_mode：          0 user  1 auto
                vo_mode：                0 单区域模式 1 多区域模式
                screen0_TYPE：           显示接口
        注意： 1 需要准备相应的输入文件和输出文件的内存空间
               2 需要加载相应的驱动,各接口驱动配置具体参考vo目录下的readme

    sample_ive：
        功能描述：ive算子用例
        命令格式：./sample_ive [index]
            0 Sobel使用
            1 Edge使用
            2 Gmm2使用
            3 内存性能测试(ive dma搬运)
        注意： 需要准备相应的输入文件和输出文件的内存空间

    sample_lsadc：
        功能描述：adc功能 支持配置扫描模式和通道选择，可根据用例运行时的提示去做配置
        命令格式：./sample_lsadc

    sample_tde：
        功能描述：tde模块用例
        命令格式：./sample_tde
    sample_vgs：
        功能描述：vgs模块用例
        命令格式：./sample_vgs [index]
            1 cover+osd+luma+scale 对1帧yuv图像进行遮挡,叠osd，提取亮度 缩放操作
            2 旋转
    sample_fb：
        功能描述：图形层叠加功能
        命令格式：./sample_gfbg [test_mode] [screen0_TYPE] [sleep_ms]
                    test_mode ： 0 单图形层(G0)
                                 1 双图形层(G0 G1)
                                 2 G0+TDE
                                 3 (G0 G1)+TDE
                    screen0_TYPE: 0 lcd(800x480) 1 mipi(800x1280) 2 bt1120(1920x1080) 3 lvds(800x1280) 4 bt656(1280x720
                    sleep_ms: 帧间隔
        注意事项：此功能依赖vo才能查看效果，需要配置显示部分的相关驱动

    音频：
        sample_audio_ai:
            功能描述：audio ai功能使用
            命令格式：./sample_audio_ai [dev] [send_object] [binder_mode] [samplerate] [usr_samplerate] [channels] [workmode] [outfile/send_object_dev] [vqe_type/share_mode]
                dev:                    dev id
                send_object:            0:not send data and save ai file, 1:ai send data to aenc, 2:ai send data to ao
                binder_mode:            use binder mode( 0:no bind  1:aenc 2:ao)
                samplerate:             dev samplerate
                usr_samplerate:         ai user data samplerate
                channels:               dev chn cnt
                workmode:               mono:0, queue:1
                outfile/send_object_dev: ai out file or aenc encoder out file(.pcm/.g711a/.g711u/.g726/.aac/.mp3) or ao dev
                vqe_type/share_mode:    0: not open vqe, 1: open vqe v1, 2: open vqe v2, 3: open vqe v1 and bcd, 4: open bcd, 5: open vqev2 ssl, 6: open share mode, 7: open vqe v3
        sample_audio_ao:
            功能描述：audio ao功能使用
            命令格式：./sample_audio_ao [infile [dev] [dev_rate] [dev_chn] [frm_rate] [frm_chn mode] [pcm_sample] [vqe]
                        infile:     input file name,only support pcm file
                        dev:        (0/1)->(DAC0/I2S0)
                        dev_rate:   (8000/16000/32000/48000) -> dev attr chn
                        dev_chn:    (1/2)-> user data chn\n
                        frm_rate:   (8000/16000/32000/48000) -> user frame chn
                        frm_chn:    (1/2)-> user data chn
                        mode:       (0/1)->(mono/queue)
                        pcm_sample: frame_pcm_samples
                        vqe:        (0/1/2)-> vqe disable/enable v1/enable v2
        sample_audio_bcd:
            功能描述：audio bcd功能使用
            命令格式：./sample_audio_bcd [samplerate] [mode] [file]
                        samplerate: samplerate(only supoort 16000)
                        mode:       0: input from file 1: input from ai
                        file:       input file for mode 0 or output file for mode 1
        sample_audio_encoder:
            功能描述：audio 编码
            命令格式：./sample_audio_encoder [infile samplerate] [infile channels] [infile] [outfile]
                        infile samplerate:      input file samplerate
                        infile channels:        input file channels
                        infile:                 input file path for aenc
                        outfile:                .g711a/.g711u/.g726/.aac/.mp3
        sample_audio_decoder:
            功能描述：audio 解码
            命令格式：./sample_audio_decoder [mode] [infile samplerate] [infile]
                        mode :   0:save file 1:send ao 2:bind ao 3: drop
                        in_rate: input file samplerate
                        in_file: input file for adec(.g711a/.g711u/.g726/.aac/.mp3)
        sample_audio_doubletalk_v1/v2:
            功能描述：audio 语音双讲
            命令格式：./sample_audio_doubletalk_v1 [samplerate] [usr_samplerate] [channels] [binder_mode] [outfile] [infile] [infile samplerate] [bcd_open]
                        dev_rate:  dev samplerate(8000/16000/32000/48000)
                        usr_rate:  out file samplerate(8000/16000/32000/48000
                        dev_chn:   dev chn cnt(1/2/8)
                        mode:      binder mode(0/1)
                        out_file:  aenc encoder out file(.g711a/.g711u/.g726/.aac/.mp3/.pcm)
                        in_file:   input file for adec(.g711a/.g711u/.g726/.aac/.mp3/.pcm)
                        file_rate: input file samplerate for voice
                        bcd_open: 0: not open bcd, 1: open bcd(only support 16k)
        sample_audio_record_v1/v2:
            功能描述：audio 语音录制
            命令格式：./sample_audio_record_v1 [samplerate] [usr_samplerate] [channels] [binder_mode] [codec_input_vol] [outfile]
                        dev_rate:  dev samplerate(8000/16000/32000/48000)
                        usr_rate:  out file samplerate(8000/16000/32000/48000)
                        dev_chn:   dev chn cnt(1/2/8);
                        mode:      binder mode(0/1)
                        out_file:  aenc encoder out file(.g711a/.g711u/.g726/.aac/.mp3)
    sample_cipher用例：
        功能描述：加密接口使用流程演示
        命令格式：具体参考cipher目录下的readme.txt
    sample_npu用例：
        功能描述：npu算法调用流程演示
        命令格式：./sample_npu [index]
            0 人形检测
            1 人体关键点检测
            2 人脸检测
            3 宠物检测
        注意：需要准备相应的模型文件
    scene_auto：
        功能描述：sensor自适应
        命令格式：具体参考scene_auto目录下的readme.txt
    sample_fpn：
        功能描述：fpn标定示例
        命令格式：./sample_fpn [index]
            0 vi离线,fpn标定
        注意：需要搭配pqtool使用，先运行 ./sample_fpn 0 ，在开始标定前需要通过pqtool设置ae和blc参数，并用镜头盖盖上镜头
    sample_avm
        功能描述：车载周视演示，支持fb叠加、crop、屏场景切换演示
        命令格式：./sample_avm [work_mode] [link_mode]
        注意：具体类型和注意事项请参照vehicle里readme.txt。