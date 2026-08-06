# sample使用指南
    760XXX npu sample使用指南

# 驱动依赖
    在out/xm760XXX/ko目录中，根据不同的sns，例如sns gc4663
    使用命令加载ko
    例如：./load xm7606v13 -i -sensor gc4663 -board demo -yuv0 0

# 目录结构描述
├── common
├── data_base
│   └── SQLite
├── demo_ai                                                     // 可执行文件
├── demo_main.c
├── ffmpeg
├── font
├── Makefile
├── model                                                       // 模型文件夹
│   ├── ai_config.json                                          // config配置文件
│   ├── face_feature_data.txt
│   ├── face.json
│   ├── gnn_car_detect_640x360_rgb888hwc_v0101_20241205.bin     // 模型文件，机动车检测
│   ├── gnn_face_age_rgb888hwc_v0101_20241205.bin               // 模型文件，人脸年龄分类
│   └── ....
│   └── ....
├── off_duty.json                                               // 离岗检测配置文件
├── pass_flow.json                                              // 客流统计配置文件
├── person_name_id                                              // 人脸识别相关文件
└── region_config.json                                          // 人车周界配置文件

# 使用说明
    1.SDK包整编、sample整编、npu sample位置：XMIPCLinuxV100R003C00SPCXXXX/sample/npu/demo_ai
    2.如修改sample仅需demo_ai目录下编译，在demo_ai文件夹中找到可执行文件
    3.运行demo，./demo_video <index>名称 ,例如：./demo_ai 0
    4.<index>为下列功能列表对应功能，选择对应数字即为启动对应功能
    5.运行程序后输入字母q退出程序

# 功能介绍
| AI功能 | 描述 | 涉及模型 |
0) person detect | 人形检测 | (yolov5)gnn_person_detect_640x360_rgb888hwc_v0101_20241124.bin
1) person keypoint detect | 人体关键点 | (yolov8)gnn_person_detect_keypoint_640x360_rgb888hwc_v0101_20241205.bin
2) face detect | 人脸检测 | (yolov5)gnn_face_detect_640x360_rgb888hwc_v0101_20241205.bin
3) pet detect | 宠物检测 | (yolov5)gnn_face_detect_640x360_rgb888hwc_v0101_20241205.bin
4) face recognitio | 人脸识别 | (yolov5)gnn_face_detect_640x360_rgb888hwc_v0101_20241205.bin、(moiblenetv2)gnn_face_keypoint_rgb888hwc_v0101_20241205.bin、(moiblenetv2)gnn_face_recognition_rgb888hwc_v0101_20241205.bin
5) car detect | 机动车检测 | (yolov5)gnn_car_detect_640x360_rgb888hwc_v0101_20241205.bin
6) non motorized vehicle detect | 机动车检测 | (yolov5)gnn_non_motorized_vehicle_detect_640x360_rgb888hwc_v0101_202401205.bin
7) face age classification | 年龄分类 |  (yolov5)gnn_face_detect_640x360_rgb888hwc_v0101_20241205.bin、(moiblenetv2)gnn_face_keypoint_rgb888hwc_v0101_20241205.bin、(mobilenetface backbone)gnn_face_age_rgb888hwc_v0101_20241205.bin
8) face mask classification | 口罩分类 |  (yolov5)gnn_face_detect_640x360_rgb888hwc_v0101_20241205.bin、(moiblenetv2)gnn_face_keypoint_rgb888hwc_v0101_20241205.bin、(mobilenetface backbone)gnn_face_mask_rgb888hwc_v0101_20241205.bin
9) face glasses classification | 眼镜分类 |  (yolov5)gnn_face_detect_640x360_rgb888hwc_v0101_20241205.bin、(moiblenetv2)gnn_face_keypoint_rgb888hwc_v0101_20241205.bin、(mobilenetface backbone)gnn_face_glass_rgb888hwc_v0101_20241205.bin
10) face gender classification | 性别分类 |  (yolov5)gnn_face_detect_640x360_rgb888hwc_v0101_20241205.bin、(moiblenetv2)gnn_face_keypoint_rgb888hwc_v0101_20241205.bin、(mobilenetface backbone)gnn_face_gender_rgb888hwc_v0101_20241205.bin
11) face attribute | 人脸属性包括年龄、口罩、眼镜、性别 | 同上
12) license plate recognition | 车牌识别 |  (yolov5)gnn_vehicle_detect_rgb888hwc_v101_20241210.bin、(yolov8)gnn_license_plate_detection_rgb888hwc_v0101_20241205.bin、gnn_license_plate_recognition_rgb888hwc_v0101_20241205.bin、gnn_license_plate_color_rgb888hwc_v0101_20241205.bin
13) vehicle recognition | 车辆识别 |  gnn_vehicle_detect_rgb888hwc_v101_20241210.bin、gnn_vehicle_type_rgb888hwc_v101_20250115.bin
14) head detect | 头肩检测 |  (yolov5)gnn_head_detect_640x360_rgb888hwc_v0101_20241205.bin
15) passenger flow statistics | 客流统计 |  (yolov5)gnn_head_detect_640x360_rgb888hwc_v0101_20241205.bin
16) off duty detect | 离岗检测 |  (yolov5)gnn_head_detect_640x360_rgb888hwc_v0101_20241205.bin
17) boundary detect | 周界检测 | (yolov5)gnn_person_detect_640x360_rgb888hwc_v0101_20241124.bin
|--------|------|----------|

# ai_config.json介绍

    "input":                                // 输入类型，sensor、video、jpg、yuv只能选一种
    [
        {
            "type":"sensor"                 // 示例，只能选一种
        },
        {
            "type":"yuv",                   // 示例，只能选一种
            "path_dir":"/face/yuv",         // 存放路径
            "prefix":"output",              // 图片名称前缀
            "start_num":1,                  // 文件开始编号
            "end_num":0001,                 // 文件结束编号
            "pad_width":4,                  // 补零位数
            "image_w":"1920",
            "image_h":"1080"
        },
        {
            "type":"video",                 // 示例，只能选一种
            "path_dir":"/face/video"
        },
        {
            "type":"jpg",                   // 示例，只能选一种
            "path_dir":"/face/jpg",         // 存放路径
            "prefix":"output",              // 图片名称前缀
            "start_num":1,                  // 文件开始编号
            "end_num":8888,                 // 文件结束编号
            "pad_width":4                   // 补零位数
        }
    ],
    "output":                               // 输出类型，rtsp\jpg 可以同时
    [
        {
            "type":"rtsp"                   // rtsp推流
        },
        {
            "type":"jpg",                   // 抓拍存储jpg
            "path_dir":"output"             // 保存路径
        }
    ],
    "is_enable": true,                      // 是否启用config配置文件
    ..........................              // 其余内容为检测相关参数，根据工勘需要调整


需要参考ainr_imx728_2_2_1.patch修改对应的sensor，然后添加所需的model
在sample/ainr/model/4M_uncompress获取

./demo_ai 34 0：单路线性 AINR
./demo_ai 34 1：单路线性 AINR（pipe1 压缩）
./demo_ai 34 2：双路线性 AINR
./demo_ai 34 3：双路线性 AINR（pipe1 压缩）



