'''
Author: weipeng weipeng@awarevision.cn
Date: 2026-07-29 14:12:22
LastEditors: weipeng weipeng@awarevision.cn
LastEditTime: 2026-07-31 10:22:58
FilePath: /YOLOv5-master/pc_onnx_inference/config.py
Description: 这是默认设置,请设置`customMade`, 打开koroFileHeader查看配置 进行设置: https://github.com/OBKoro1/koro1FileHeader/wiki/%E9%85%8D%E7%BD%AE
'''
# coding=utf-8
"""YOLOv5 ONNX inference benchmark — configuration."""

# ONNX model path
ONNX_PATH = "../best.onnx"

# Input image size (width, height)
IMG_SIZE = (640, 640)

# Letterbox padding color (BGR)
PAD_COLOR = (114, 114, 114)

# Stride for auto-padding
STRIDE = 32

# Test image path
TEST_IMAGE = "../../data/20260729-172059.jpg"

# ── Decode 参数 ──────────────────────────────────────────────
NC = 17                              # 类别数
NA = 3                               # anchors 数量（每个检测层）
STRIDES = [8, 16, 32]                # 下采样倍率
ANCHORS = [                          # stride-normalized anchors（从 exp12/best.pt 提取）
    [0.42993, 1.13281, 0.97754, 0.89893, 0.87354, 2.02344],
    [0.93164, 0.76709, 1.08008, 1.88867, 1.65332, 1.24414],
    [1.31348, 1.02539, 2.40234, 1.77148, 4.73828, 4.16016],
]
# ─────────────────────────────────────────────────────────────

# ── NMS 参数 ─────────────────────────────────────────────────
CONF_THRESH = 0.25                   # 置信度阈值
IOU_THRESH = 0.45                    # NMS IoU 阈值
MAX_DET = 300                        # 最大检测数
# ─────────────────────────────────────────────────────────────

# ── 可视化参数 ───────────────────────────────────────────────
OUTPUT_DIR = "outputs"               # 输出图片保存目录
CLASS_NAMES = [
    "person", "car", "light-trunk", "heavy-trunk", "bus",
    "motorcycle", "water-barriers", "traffic-cones", "warning-posts",
    "crash-barriers", "triangular-warning-signs", "road-construction-signs",
    "minimum-speed-limit-sign", "speed-limit-sign", "vehicle-type",
    "weight-limit-sign", "width-limit-sign",
]
# ─────────────────────────────────────────────────────────────
