# 版本发布说明

## 版本基本信息

| **项目**                  | **内容**                                                     |
| ------------------------- | ------------------------------------------------------------ |
| **版本名称**              | FVAC-LD_V3.0.0_GK1221V105_SQ-ADAS_DEV_20260709_B001         |
| **版本阶段**              | DEV 开发版                                                   |
| **发布日期**              | 2026-07-09                                                   |
| **适配平台**              | GK1221V105                                                   |
| **适配项目/车型**         | SQ-ADAS                                                      |
| **提交人员**              | 刘志福                                                       |
| **算法-车道线Git Commit** | 8f003af5d2cc28e64e012e8c97763d7b0994ecc1----lane_train分支   |
| **代码Git Commit**        | 2de233a2ab70f652993ab685198e54afbb466b18----zhifu分支        |
| **构建号**                | B001                                                         |
| **基线版本**              | FVAC-LD_V2.0.0_GK1221V105_SQ-ADAS_DEV_20260624_B001          |

---

## 一、版本目的

本版本为算法开发验证版本，主要用于验证：

- 模型效果，车道线类型，车道线点是否准确

**重要提示**：本版本不作为正式交付版本使用。

---

## 二、主要变更内容

1. **模型**：修改了模型输出
2. **代码**: 修改模型输出逻辑 增加了跟踪逻辑 修改了画点方式

---

## 三、模型与配置变更

### 模型文件
- `gnn_laneline_detect_640x360_rgb888hwc_v0102_20250715.bin` → **已变更**

### 代码文件
- 更新到最新代码：2de233a2ab70f652993ab685198e54afbb466b18
  sample/npu/demo_ai/demo_npu.c
  source/gmp/include/xmedia_svp.h
  source/gmp/usr/svp/include/multi_task/adas_task.h
  source/gmp/usr/svp/include/multi_task/lane_kalman_tracker.h
  source/gmp/usr/svp/src/multi_task/adas_task.c
  source/gmp/usr/svp/src/multi_task/lane_kalman_tracker.c
---

## 四、验证情况

### 已完成验证
- [x] 在板端跑通整个流程
- [x] RTSP上能实时看到车道线和车道线类型

### 未完成验证
- [ ] 模型效果

---

## 五、使用限制

### 允许用途
- 算法组内部调试
- 指定数据集离线回放
- 台架环境初步验证

### 禁止用途
- 客户交付
- 正式项目发布
- 量产归档
- 未经评审的公开道路测试

---

## 六、回退版本

如当前版本出现异常，可回退至：

> **FVAC-LD_V2.0.0_GK1221V105_SQ-ADAS_DEV_20260624_B001**
