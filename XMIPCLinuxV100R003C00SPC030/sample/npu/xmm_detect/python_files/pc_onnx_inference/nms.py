# coding=utf-8
"""YOLOv5 NMS 后处理 —— 将 decode 输出转换为最终检测框.

参考 utils/general.py non_max_suppression() 的整体流程，
保持代码简洁，拆分为 xywh2xyxy / non_max_suppression / __call__.
"""

import numpy as np
import torch
import torchvision


def xywh2xyxy(x):
    """[cx, cy, w, h] → [x1, y1, x2, y2]."""
    y = x.clone() if isinstance(x, torch.Tensor) else torch.tensor(x).clone()
    y[..., 0] = x[..., 0] - x[..., 2] / 2
    y[..., 1] = x[..., 1] - x[..., 3] / 2
    y[..., 2] = x[..., 0] + x[..., 2] / 2
    y[..., 3] = x[..., 1] + x[..., 3] / 2
    return y


def non_max_suppression(prediction, conf_thres=0.25, iou_thres=0.45, max_det=300):
    """单张图片 NMS.

    Args:
        prediction: [N, 22] tensor (cx, cy, w, h, obj, cls_0..cls_16)
        conf_thres: confidence threshold
        iou_thres: NMS IoU threshold
        max_det: max detections to keep

    Returns:
        [M, 6] tensor (x1, y1, x2, y2, conf, class_id), or empty [0, 6]
    """
    nc = prediction.shape[1] - 5
    max_wh = 7680

    # 1. obj 预过滤
    xc = prediction[:, 4] > conf_thres
    x = prediction[xc]
    if not x.shape[0]:
        return torch.zeros((0, 6))

    # 2. conf = obj * max(cls_score)，取最佳类别
    x[:, 5:] *= x[:, 4:5]
    box = xywh2xyxy(x[:, :4])
    conf, j = x[:, 5:].max(1, keepdim=True)
    x = torch.cat((box, conf, j.float()), 1)
    x = x[x[:, 4] > conf_thres]
    if not x.shape[0]:
        return torch.zeros((0, 6))

    # 3. 按置信度排序，限制候选数
    x = x[x[:, 4].argsort(descending=True)]
    x = x[:30000]

    # 4. 类别感知 NMS（offset 技巧）
    c = x[:, 5:6] * max_wh
    boxes, scores = x[:, :4] + c, x[:, 4]
    keep = torchvision.ops.nms(boxes, scores, iou_thres)
    keep = keep[:max_det]

    return x[keep]


class YOLOv5NMS:
    """YOLOv5 NMS 后处理器."""

    def __init__(self, conf_thres=0.25, iou_thres=0.45, max_det=300):
        self.conf_thres = conf_thres
        self.iou_thres = iou_thres
        self.max_det = max_det

    def __call__(self, prediction):
        """对 decode 输出做 NMS.

        Args:
            prediction: numpy [1, 25200, 22] 或 [N, 22]

        Returns:
            list of numpy [M, 6] per image (x1, y1, x2, y2, conf, cls)
        """
        if isinstance(prediction, np.ndarray):
            prediction = torch.from_numpy(prediction)

        if prediction.dim() == 3:
            prediction = prediction[0]  # [1, 25200, 22] → [25200, 22]

        result = non_max_suppression(
            prediction,
            conf_thres=self.conf_thres,
            iou_thres=self.iou_thres,
            max_det=self.max_det,
        )
        return result.detach().cpu().numpy()
