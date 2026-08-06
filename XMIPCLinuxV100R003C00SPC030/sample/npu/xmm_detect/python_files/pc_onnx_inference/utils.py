# coding=utf-8
"""通用工具函数."""

import numpy as np


def imread_unicode(path):
    """cv2.imread 替代，支持非 ASCII 路径."""
    data = np.fromfile(path, np.uint8)
    import cv2
    img = cv2.imdecode(data, cv2.IMREAD_COLOR)
    if img is None:
        raise FileNotFoundError(f"Cannot read image: {path}")
    return img
