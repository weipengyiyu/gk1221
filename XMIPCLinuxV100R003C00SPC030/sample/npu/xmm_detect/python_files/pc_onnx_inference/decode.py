# coding=utf-8
"""YOLOv5 Decode —— 将 ONNX 原始输出解码为 [cx, cy, w, h, obj, cls_scores...] 格式.

严格复现 YOLOv5 Detect.forward() 的 decode 逻辑：
  xy = (sigmoid(xy) * 2 + grid) * stride
  wh = (sigmoid(wh) * 2)^2 * anchor_grid
  conf = sigmoid(conf)

参考：models/yolo.py Detect._make_grid() 和 Detect.forward().
"""

import numpy as np


class YOLOv5Decode:
    """YOLOv5 检测头解码器.

    输入 3 个 ONNX raw output [1, 66, ny, nx]，
    输出 concatenated prediction [1, N, 22]。
    """

    def __init__(self, nc=17, na=3, anchors=None, strides=None):
        self.nc = nc
        self.no = nc + 5
        self.na = na
        self.nl = len(strides)
        self.strides = np.array(strides, dtype=np.float32).reshape(self.nl, 1, 1, 1, 1)
        self.anchors = np.array(anchors, dtype=np.float32).reshape(self.nl, self.na, 2)

        # 预计算 grid / anchor_grid —— 首次 decode 时按特征图尺寸懒加载
        self._grids = []
        self._anchor_grids = []

    def _make_grid(self, nx, ny, i):
        """生成 grid 和 anchor_grid，与 Detect._make_grid() 一致."""
        yv, xv = np.meshgrid(np.arange(ny), np.arange(nx), indexing="ij")
        grid = np.stack((xv, yv), axis=2).astype(np.float32)  # [ny, nx, 2]
        grid = grid.reshape(1, 1, ny, nx, 2) - 0.5           # [1, 1, ny, nx, 2]

        anchor_grid = (self.anchors[i] * self.strides[i]).reshape(1, self.na, 1, 1, 2)
        print(f"anchor_grid: {anchor_grid}")

        self._grids.append(grid)
        self._anchor_grids.append(anchor_grid)
        return grid, anchor_grid

    def decode(self, outputs):
        """解码 ONNX 原始输出.

        Args:
            outputs: list of 3 numpy arrays, each [1, 66, ny, nx]

        Returns:
            pred: [1, 25200, 22] numpy array (cx, cy, w, h, obj, cls_0...cls_16)
        """
        z = []
        for i, out in enumerate(outputs):
            bs, _, ny, nx = out.shape

            # [1, 66, ny, nx] → [1, 3, 22, ny, nx] → [1, 3, ny, nx, 22]
            out = out.reshape(bs, self.na, self.no, ny, nx).transpose(0, 1, 3, 4, 2)

            # sigmoid —— 与 Detect.forward 中 x[i].sigmoid() 一致
            out = 1.0 / (1.0 + np.exp(-out))

            # 获取或预计算 grid / anchor_grid
            if i < len(self._grids):
                grid, anchor_grid = self._grids[i], self._anchor_grids[i]
            else:
                grid, anchor_grid = self._make_grid(nx, ny, i)

            # 拆分 → decode → 拼接
            # 与 Detect.forward: xy, wh, conf = x[i].sigmoid().split((2, 2, self.nc + 1), 4)
            xy = out[..., 0:2]
            wh = out[..., 2:4]
            conf = out[..., 4:]

            xy = (xy * 2 + grid) * self.strides[i]       # xy * 2 - 0.5 + stride(...)
            wh = (wh * 2) ** 2 * anchor_grid              # (wh * 2)^2 * anchor_grid

            y = np.concatenate((xy, wh, conf), axis=-1)
            z.append(y.reshape(bs, self.na * nx * ny, self.no))

        return np.concatenate(z, axis=1)
