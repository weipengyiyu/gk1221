# coding=utf-8
"""YOLOv5 图片预处理 —— letterbox + 归一化.

严格参考 YOLOv5 预处理逻辑：
  letterbox 等比例缩放 → padding → BGR→RGB → HWC→CHW → float32 → /255 → batch dim
"""

import cv2
import numpy as np


def letterbox(img, new_shape=(640, 640), color=(114, 114, 114), stride=32):
    """等比例缩放 + padding，返回 (img, ratio, (dw, dh))."""
    shape = img.shape[:2]  # [H, W]
    r = min(new_shape[0] / shape[0], new_shape[1] / shape[1])
    new_unpad = int(round(shape[1] * r)), int(round(shape[0] * r))
    dw = (new_shape[1] - new_unpad[0]) / 2
    dh = (new_shape[0] - new_unpad[1]) / 2

    if shape[::-1] != new_unpad:
        img = cv2.resize(img, new_unpad, interpolation=cv2.INTER_LINEAR)

    top, bottom = int(round(dh - 0.1)), int(round(dh + 0.1))
    left, right = int(round(dw - 0.1)), int(round(dw + 0.1))
    img = cv2.copyMakeBorder(img, top, bottom, left, right, cv2.BORDER_CONSTANT, value=color)
    return img, (r, r), (dw, dh)


def preprocess(src_img, img_size=(640, 640), pad_color=(114, 114, 114), stride=32):
    """完整预处理流水线.

    Args:
        src_img: BGR 原始图片 (H, W, 3)
        img_size: 模型输入尺寸 (W, H)
        pad_color: letterbox 填充色
        stride: 对齐步长

    Returns:
        tensor:  [1, 3, H, W] float32 归一化后的 tensor
        ratio:   缩放比例
        pad:     (dw, dh) padding 偏移量
    """
    img, ratio, pad = letterbox(src_img, img_size, pad_color, stride)

    # BGR → RGB, HWC → CHW
    img = img[:, :, ::-1].transpose(2, 0, 1)
    img = np.ascontiguousarray(img).astype(np.float32) / 255.0
    img = np.expand_dims(img, axis=0)

    return img, ratio, pad
