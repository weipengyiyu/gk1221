# coding=utf-8
"""ONNX 模型加载与原始推理 —— 不做 decode / sigmoid / NMS."""

import numpy as np
import onnxruntime


class ONNXEngine:
    """ONNX 推理引擎封装.

    职责：加载模型 → 接收预处理好的 tensor → 输出原始 ONNX outputs.
    不做后处理（decode / sigmoid / NMS 等）。
    """

    def __init__(self, onnx_path):
        self.onnx_path = onnx_path
        self.session = onnxruntime.InferenceSession(onnx_path)

        self.input_names = [node.name for node in self.session.get_inputs()]
        self.output_names = [node.name for node in self.session.get_outputs()]

        self.input_shape = self.session.get_inputs()[0].shape
        self.outputs_meta = [
            {"name": out.name, "shape": out.shape}
            for out in self.session.get_outputs()
        ]

    def print_model_info(self):
        """打印模型输入输出信息."""
        print("=" * 50)
        print("ONNX Model Info")
        print("=" * 50)
        print(f"Model path: {self.onnx_path}")
        print()
        print("Input:")
        for name in self.input_names:
            shape = self.session.get_inputs()[0].shape
            print(f"  name : {name}")
            print(f"  shape: {list(shape)}")
        print()
        print("Outputs:")
        for i, meta in enumerate(self.outputs_meta):
            print(f"  output{i}:")
            print(f"    name : {meta['name']}")
            print(f"    shape: {list(meta['shape'])}")
        print("=" * 50)

    def inference(self, image_tensor):
        """执行推理.

        Args:
            image_tensor: [1, 3, H, W] float32 numpy array

        Returns:
            onnx_outputs: 原始 ONNX 输出列表
        """
        input_feed = {self.input_names[0]: image_tensor}
        return self.session.run(None, input_feed)
