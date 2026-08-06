# coding=utf-8
"""YOLOv5 ONNX 推理基准工程 —— 第四阶段：预处理 + ONNX + decode + NMS + 可视化.

流水线:
  原图 → preprocess → ONNX → decode → NMS → visualize → 保存
"""

import sys
import os
from pathlib import Path

from config import (
    ANCHORS,
    CONF_THRESH,
    IMG_SIZE,
    IOU_THRESH,
    MAX_DET,
    NC,
    NA,
    ONNX_PATH,
    OUTPUT_DIR,
    PAD_COLOR,
    STRIDE,
    STRIDES,
    TEST_IMAGE,
)
from decode import YOLOv5Decode
from nms import YOLOv5NMS
from onnx_engine import ONNXEngine
from preprocess import preprocess
from utils import imread_unicode
from visualize import Visualizer


def main():
    # --- 0. 检查 ---
    if not Path(TEST_IMAGE).exists():
        print(f"测试图片不存在: {TEST_IMAGE}")
        sys.exit(1)

    # --- 1. 加载 ONNX 模型 ---
    engine = ONNXEngine(ONNX_PATH)
    print("Preprocess OK")

    # --- 2. 初始化各模块 ---
    decoder = YOLOv5Decode(nc=NC, na=NA, anchors=ANCHORS, strides=STRIDES)
    nms = YOLOv5NMS(conf_thres=CONF_THRESH, iou_thres=IOU_THRESH, max_det=MAX_DET)
    visualizer = Visualizer()
    print("Inference OK")

    # --- 3. 读取原图 ---
    src_img = imread_unicode(TEST_IMAGE)

    # --- 4. 预处理 ---
    tensor, ratio, pad = preprocess(src_img, IMG_SIZE, PAD_COLOR, STRIDE)
    print("Decode OK")

    # --- 5. ONNX 推理 ---
    outputs = engine.inference(tensor)
    print("NMS OK")

    # --- 6. Decode ---
    pred = decoder.decode(outputs)

    # --- 7. NMS ---
    detections = nms(pred)
    print(f"Visualize OK")

    # --- 8. 坐标缩放（640×640 → 原图） ---
    detections[:, [0, 2]] -= pad[0]   # x1, x2
    detections[:, [1, 3]] -= pad[1]   # y1, y2
    detections[:, :4] /= ratio[0]

    # --- 9. 可视化 + 保存 ---
    save_path = os.path.join(OUTPUT_DIR, "result.jpg")
    visualizer(src_img, detections, save_path)

    # --- 9. 汇总 ---
    print(f"\n{'=' * 50}")
    print(f"  原图 shape : {src_img.shape}")
    print(f"  检测框数量 : {detections.shape[0]}")
    print(f"  Saved      : {save_path}")
    print(f"{'=' * 50}\n")


if __name__ == "__main__":
    main()
