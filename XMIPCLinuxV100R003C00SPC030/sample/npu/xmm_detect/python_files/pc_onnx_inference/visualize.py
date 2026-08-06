# coding=utf-8
"""检测结果可视化 —— 在原图上画框 + 保存。

职责单一：接收原图 + NMS 输出 → 画框 → 保存图片。
不做坐标变换、不做 resize、不做 decode/NMS。
"""

import os

import cv2

from config import CLASS_NAMES, OUTPUT_DIR


class Visualizer:
    """检测框绘制器."""

    def __init__(self, class_names=None):
        self.class_names = class_names or CLASS_NAMES

    def draw_boxes(self, image, detections):
        """在原图上绘制检测框.

        Args:
            image: BGR numpy array (H, W, 3)
            detections: numpy [N, 6] (x1, y1, x2, y2, conf, cls)

        Returns:
            BGR image with boxes drawn
        """
        result = image.copy()
        h, w = result.shape[:2]

        for det in detections:
            x1, y1, x2, y2, conf, cls_id = det
            x1, y1, x2, y2 = int(x1), int(y1), int(x2), int(y2)
            cls_id = int(cls_id)

            # 画矩形框（绿色，厚度 2）
            cv2.rectangle(result, (x1, y1), (x2, y2), (0, 255, 0), 2)

            # 标签文字
            label = f"{self.class_names[cls_id]} {conf:.2f}"

            # 文字位置：优先放在框左上角上方，超边界则放到框内
            font = cv2.FONT_HERSHEY_SIMPLEX
            font_scale = 0.5
            thickness = 1
            (tw, th), baseline = cv2.getTextSize(label, font, font_scale, thickness)

            text_x = x1
            text_y = y1 - 5
            if text_y - th < 0:
                text_y = y1 + th + 5

            # 文字背景
            cv2.rectangle(result, (text_x, text_y - th - baseline),
                          (text_x + tw, text_y + baseline), (0, 255, 0), -1)
            cv2.putText(result, label, (text_x, text_y), font, font_scale,
                        (0, 0, 0), thickness)

        return result

    def save(self, image, save_path):
        """保存图片，自动创建目录."""
        save_dir = os.path.dirname(save_path)
        if save_dir:
            os.makedirs(save_dir, exist_ok=True)
        cv2.imwrite(save_path, image)
        print(f"Saved result: {save_path}")

    def __call__(self, image, detections, save_path=None):
        """画框 + 保存.

        Args:
            image: BGR numpy array (H, W, 3)
            detections: numpy [N, 6]
            save_path: 保存路径，默认 OUTPUT_DIR/result.jpg
        """
        if save_path is None:
            save_path = os.path.join(OUTPUT_DIR, "result.jpg")

        drawn = self.draw_boxes(image, detections)
        self.save(drawn, save_path)
        return drawn
