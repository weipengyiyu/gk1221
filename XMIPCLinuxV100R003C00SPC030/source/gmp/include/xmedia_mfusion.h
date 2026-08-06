/*
 * Copyright (c); XMEDIA. All rights reserved.
 */

#ifndef __XMEDIA_MFUSION_H__
#define __XMEDIA_MFUSION_H__

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

#define XMEDIA_MFUSION_MAX_CHN_NUM  4 // 定义最大处理通道数
#define XMEDIA_MFUSION_AXIS_NUM     3 // 定义坐标轴数
#define XMEDIA_MFUSION_MATRIX_NUM   9 // 定义Motionfusion设备旋转矩阵的元素个数。

#define XMEDIA_MFUSION_MATRIX_TEMPERATURE_NUM   9  // 定义motionfusion设备的温飘系数矩阵的元素个数
#define XMEDIA_MFUSION_TEMPERATURE_LUT_SAMPLES  30 // 定义motionfusion设备的温飘查找表的采样个数。
#define XMEDIA_MFUSION_LUT_STATUS_NUM           2  // 定义温飘查找表状态数目。

// 定义温度计掩码
#define XMEDIA_MFUSION_TEMPERATURE_GYRO 0x1
#define XMEDIA_MFUSION_TEMPERATURE_ACC  0x2
#define XMEDIA_MFUSION_TEMPERATURE_MAGN 0x4
#define XMEDIA_MFUSION_TEMPERATURE_ALL  0x7

//定义设备掩码
#define XMEDIA_MFUSION_DEVICE_GYRO      0x1
#define XMEDIA_MFUSION_DEVICE_ACC       0x2
#define XMEDIA_MFUSION_DEVICE_MAGN      0x4
#define XMEDIA_MFUSION_DEVICE_ALL       0x7

#define XMEDIA_MFUSION_SIXSIDE_MATRIX_GRADINT        15
#define XMEDIA_MFUSION_ZERO_OFFSET_GRADINT           15
#define XMEDIA_MFUSION_TEMPERATURE_OFFSET_GRADINT    15

#define XMEDIA_MFUSION_COMMON_BUF_SIZE 128


typedef struct {
    /*
     *   静止状态时间阈值，单位为秒。连续检测到超
     *   过此配置时长的静止状态才启动在线温飘标定。
     *   范围: [0, (1<<16)-1]
     */
    xmedia_u32 steady_time_thr;

    /*
     *   GYRO零偏典型值（取绝对值，为正数），从数
     *   据手册中获取（Max value of Initial ZRO
     *   Tolerance）, 单位为dps (degree per second),
     *   精度同GYRO数据精度，即ADC WORD
     *   LENGTH -1。
     *   范围: [0, 100 * (1<<15)]
     *   缺省值：32768
     */
    xmedia_s32 gyro_offset;

    /*
     *   ACC零偏典型值（取绝对值，为正数），从数据
     *   手册中获取（Max value of Initial ZRO
     *   Tolerance），单位为g（一个重力加速度），
     *   精度同ACC数据精度，即ADC WORD LENGTH -1。
     *   范围: [0, 0.5 * (1<<15)]
     *   缺省值：3276
     */
    xmedia_s32 acc_offset;

    /*
     *   GYRO在当前低通滤波带宽下的RMS噪声典型
     *   值，可从数据手册中Rate Noise Spectral
     *   Density和当前配置低通滤波带宽计算得出。单
     *   位为dps-rms, 精度同GYRO数据精度，即ADC WORD LENGTH -1。
     *   范围: [0, 0.5 * (1<<15)]
     *   缺省值：1769
     */
    xmedia_s32 gyro_rms;

    /*
     *   ACC在当前低通滤波带宽下的RMS噪声典型
     *   值，可从数据手册中Rate Noise Spectral
     *   Density和当前配置低通滤波带宽计算得出。单
     *   位为g-rms, 精度同ACC数据精度，即ADC
     *   WORD LENGTH -1。
     *   范围: [0, 0.005 * (1<<15)]
     *   缺省值：44
     */
    xmedia_s32 acc_rms;

    /*
     *   静止判断使用gyro_offset的灵敏度（放大倍
     *   数），值越大，对运动越不敏感。精度为4bit
     *   范围：[0, 1000 * (1<<4)]
     *   缺省值：32
     */
    xmedia_s32 gyro_offset_factor;

    /*
     *   静止判断使用acc_offset的灵敏度（放大倍
     *   数），值越大，对运动越不敏感。精度为4bit
     *   范围：[0, 1000 * (1<<4)]
     *   缺省值：32
     */
    xmedia_s32 acc_offset_factor;

    /*
     *   静止判断使用gyro_rms的灵敏度（放大倍
     *   数），值越大，对运动越不敏感。精度为4bit
     *   范围：[0, 1000 * (1<<4)]
     *   缺省值：128（ 录像机 ）或 200（DV）
     */
    xmedia_s32 gyro_rms_factor;

    /*
     *   静止判断使用acc_rms的灵敏度（放大倍数），
     *   值越大，对运动越不敏感。精度为4bit
     *   范围：[0, 1000 * (1<<4)]
     *   缺省值：160（ 录像机 ）或1600（DV）
     */
    xmedia_s32 acc_rms_factor;
} xmedia_mfusion_steady_detect_attr;

typedef struct {
    xmedia_u32 device_mask;  // 设备属性掩码。包括Gyro和ACC设备。
    xmedia_u32 temperature_mask; // 温度计掩码。包括陀螺仪温度计和ACC温度计。
    xmedia_mfusion_steady_detect_attr steady_detect_attr; // IMU噪声和静止检测灵敏度参数。
} xmedia_mfusion_attr;

typedef struct {
    xmedia_bool enable; // 零偏或在线零偏使能。
    xmedia_s32 drift[XMEDIA_MFUSION_AXIS_NUM]; // 零偏值。
} xmedia_mfusion_drift;

typedef struct {
    xmedia_bool enable; // 六面标定使能。
    xmedia_s32 matrix[XMEDIA_MFUSION_MATRIX_NUM]; // 六面标定值。
} xmedia_mfusion_six_side_calibration;

typedef enum {
    XMEDIA_IMU_TEMPERATURE_DRIFT_CURV = 0, // 温飘的多项式曲线模式。
    XMEDIA_IMU_TEMPERATURE_DRIFT_LUT,      // 温飘的查找表模式。
    XMEDIA_IMU_TEMPERATURE_DRIFT_MAX
} xmedia_mfusion_temperature_drift_mode;

typedef struct {
    /*
        设备的温飘查找表数组。每个采样点下记录x、y、z
        三个轴的温飘数据。
    */
    xmedia_s32 imu_lut[XMEDIA_MFUSION_TEMPERATURE_LUT_SAMPLES][XMEDIA_MFUSION_AXIS_NUM];
    xmedia_s32 gyro_lut_status[XMEDIA_MFUSION_TEMPERATURE_LUT_SAMPLES][XMEDIA_MFUSION_LUT_STATUS_NUM]; // 温飘查找表的状态信息。
    xmedia_s32 range_min; // 温飘查找表的最小温度值。
    xmedia_s32 range_max; // 温飘查找表的最大温度值。
    xmedia_u32 step; // 温度采样间隔。单位：1/1024℃。
} xmedia_mfusion_temperature_drift_lut;

typedef struct {
    xmedia_bool enable; // 温飘或在线温飘使能。
    xmedia_mfusion_temperature_drift_mode mode; // 温飘模式
    union {
        xmedia_s32 temperature_matrix[XMEDIA_MFUSION_MATRIX_TEMPERATURE_NUM]; // 多项式曲线模式的系数数组。
        xmedia_mfusion_temperature_drift_lut temperature_lut; // 查找表结构体类型。
    };
} xmedia_mfusion_temperature_drift;

/*
 *  函数功能：初始化mfusion模块
 *  函数参数：无
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 */
xmedia_s32 xmedia_mfusion_init(xmedia_void);

/*
 *  函数功能：去初始化mfusion模块
 *  函数参数：无
 *  返回值：无
 *
 */
xmedia_s32 xmedia_mfusion_exit(xmedia_void);

/*
 *  函数功能：设置mfusion属性
 *  函数参数：
 *      mfusion_id-  输入参数
 *      mfusion_attr-  输入参数
 *  返回值：无
 *     XMEDIA_SUCCESS - 函数执行成功
 *     XMEDIA_ERRCODE_INVALID_DEV_ID - 无效的fusion id
 *     XMEDIA_ERRCODE_NOT_READY - mfusion未准备好
 *     XMEDIA_ERRCODE_NULL_PTR - 空指针
 *     XMEDIA_ERRCODE_INVALID_PARAM - 输入参数非法
 */
xmedia_s32 xmedia_mfusion_set_attr(const xmedia_u32 mfusion_id, const xmedia_mfusion_attr *mfusion_attr);

/*
 *  函数功能：设置mfusion属性
 *  函数参数：
 *      mfusion_id-  输入参数
 *      mfusion_attr-  输出参数
 *  返回值：无
 *     XMEDIA_SUCCESS - 函数执行成功
 *     XMEDIA_ERRCODE_INVALID_DEV_ID - 无效的fusion id
 *     XMEDIA_ERRCODE_NOT_READY - mfusion未准备好
 *     XMEDIA_ERRCODE_NULL_PTR - 空指针
 *     XMEDIA_ERRCODE_INVALID_PARAM - 输入参数非法
 */
xmedia_s32 xmedia_mfusion_get_attr(const xmedia_u32 mfusion_id, xmedia_mfusion_attr *mfusion_attr);

/*
 *  函数功能：设置mfusion零偏
 *  函数参数：
 *      mfusion_id-  输入参数
 *      gyro_drift-  输入参数
 *  返回值：无
 *     XMEDIA_SUCCESS - 函数执行成功
 *     XMEDIA_ERRCODE_INVALID_DEV_ID - 无效的fusion id
 *     XMEDIA_ERRCODE_NOT_READY - mfusion未准备好
 *     XMEDIA_ERRCODE_NULL_PTR - 空指针
 *     XMEDIA_ERRCODE_INVALID_PARAM - 输入参数非法
 */
xmedia_s32 xmedia_mfusion_set_gyro_drift(const xmedia_u32 mfusion_id, const xmedia_mfusion_drift *drift);

/*
 *  函数功能：获取mfusion零偏
 *  函数参数：
 *      mfusion_id-  输入参数
 *      gyro_drift-  输出参数
 *  返回值：无
 *     XMEDIA_SUCCESS - 函数执行成功
 *     XMEDIA_ERRCODE_INVALID_DEV_ID - 无效的fusion id
 *     XMEDIA_ERRCODE_NOT_READY - mfusion未准备好
 *     XMEDIA_ERRCODE_NULL_PTR - 空指针
 *     XMEDIA_ERRCODE_INVALID_PARAM - 输入参数非法
 */
xmedia_s32 xmedia_mfusion_get_gyro_drift(const xmedia_u32 mfusion_id, xmedia_mfusion_drift *drift);

/*
 *  函数功能：设置mfusion六面标定
 *  函数参数：
 *      mfusion_id - 输入参数
 *      six_side_calibration - 输入参数
 *  返回值：无
 *     XMEDIA_SUCCESS - 函数执行成功
 *     XMEDIA_ERRCODE_INVALID_DEV_ID - 无效的fusion id
 *     XMEDIA_ERRCODE_NOT_READY - mfusion未准备好
 *     XMEDIA_ERRCODE_NULL_PTR - 空指针
 *     XMEDIA_ERRCODE_INVALID_PARAM - 输入参数非法
 */
xmedia_s32 xmedia_mfusion_set_gyro_six_side_calibration(const xmedia_u32 mfusion_id, const
    xmedia_mfusion_six_side_calibration *six_side_calibration);

/*
 *  函数功能：获取mfusion六面标定
 *  函数参数：
 *      mfusion_id-  输入参数
 *      six_side_calibration-  输出参数
 *  返回值：无
 *     XMEDIA_SUCCESS - 函数执行成功
 *     XMEDIA_ERRCODE_INVALID_DEV_ID - 无效的fusion id
 *     XMEDIA_ERRCODE_NOT_READY - mfusion未准备好
 *     XMEDIA_ERRCODE_NULL_PTR - 空指针
 *     XMEDIA_ERRCODE_INVALID_PARAM - 输入参数非法
 */

xmedia_s32 xmedia_mfusion_get_gyro_six_side_calibration (const xmedia_u32 mfusion_id,
    xmedia_mfusion_six_side_calibration *six_side_calibration);

/*
 *  函数功能：设置mfusion温漂
 *  函数参数：
 *      mfusion_id-  输入参数
 *      temperature_drift-  输入参数
 *  返回值：无
 *     XMEDIA_SUCCESS - 函数执行成功
 *     XMEDIA_ERRCODE_INVALID_DEV_ID - 无效的fusion id
 *     XMEDIA_ERRCODE_NOT_READY - mfusion未准备好
 *     XMEDIA_ERRCODE_NULL_PTR - 空指针
 *     XMEDIA_ERRCODE_INVALID_PARAM - 输入参数非法
 */
 xmedia_s32 xmedia_mfusion_set_gyro_temperature_drift (const xmedia_u32 mfusion_id,
    const xmedia_mfusion_temperature_drift *temperature_drift);

/*
 *  函数功能：获取mfusion温漂
 *  函数参数：
 *      mfusion_id-  输入参数
 *      temperature_drift-  输出参数
 *  返回值：无
 *     XMEDIA_SUCCESS - 函数执行成功
 *     XMEDIA_ERRCODE_INVALID_DEV_ID - 无效的fusion id
 *     XMEDIA_ERRCODE_NOT_READY - mfusion未准备好
 *     XMEDIA_ERRCODE_NULL_PTR - 空指针
 *     XMEDIA_ERRCODE_INVALID_PARAM - 输入参数非法
 */
xmedia_s32 xmedia_mfusion_get_gyro_temperature_drift (const xmedia_u32 mfusion_id,
    xmedia_mfusion_temperature_drift *temperature_drift);

/*
 *  函数功能：设置mfusion在线温漂标定
 *  函数参数：
 *      mfusion_id - 输入参数
 *      temperature_drift - 输入参数
 *  返回值：无
 *     XMEDIA_SUCCESS - 函数执行成功
 *     XMEDIA_ERRCODE_INVALID_DEV_ID - 无效的fusion id
 *     XMEDIA_ERRCODE_NOT_READY - mfusion未准备好
 *     XMEDIA_ERRCODE_NULL_PTR - 空指针
 *     XMEDIA_ERRCODE_INVALID_PARAM - 输入参数非法
 */
xmedia_s32 xmedia_mfusion_set_gyro_online_temperature_drift(const xmedia_u32 mfusion_id,
    const xmedia_mfusion_temperature_drift *temperature_drift);

/*
 *  函数功能：获取mfusion在线温漂标定
 *  函数参数：
 *      mfusion_id - 输入参数
 *      temperature_drift - 输出参数
 *  返回值：无
 *     XMEDIA_SUCCESS - 函数执行成功
 *     XMEDIA_ERRCODE_INVALID_DEV_ID - 无效的fusion id
 *     XMEDIA_ERRCODE_NOT_READY - mfusion未准备好
 *     XMEDIA_ERRCODE_NULL_PTR - 空指针
 *     XMEDIA_ERRCODE_INVALID_PARAM - 输入参数非法
 */
xmedia_s32 xmedia_mfusion_get_gyro_online_temperature_drift(const xmedia_u32 mfusion_id,
    xmedia_mfusion_temperature_drift *temperature_drift);

/*
 *  函数功能：获取mfusion在线零偏
 *  函数参数：
 *      mfusion_id - 输入参数
 *      online_drift - 输入参数
 *  返回值：无
 *     XMEDIA_SUCCESS - 函数执行成功
 *     XMEDIA_ERRCODE_INVALID_DEV_ID - 无效的fusion id
 *     XMEDIA_ERRCODE_NOT_READY - mfusion未准备好
 *     XMEDIA_ERRCODE_NULL_PTR - 空指针
 *     XMEDIA_ERRCODE_INVALID_PARAM - 输入参数非法
 */
xmedia_s32 xmedia_mfusion_set_gyro_online_drift(const xmedia_u32 mfusion_id,
    const xmedia_mfusion_drift *online_drift);

/*
 *  函数功能：获取mfusion在线零偏
 *  函数参数：
 *      mfusion_id - 输入参数
 *      online_drift - 输出参数
 *  返回值：无
 *     XMEDIA_SUCCESS - 函数执行成功
 *     XMEDIA_ERRCODE_INVALID_DEV_ID - 无效的fusion id
 *     XMEDIA_ERRCODE_NOT_READY - mfusion未准备好
 *     XMEDIA_ERRCODE_NULL_PTR - 空指针
 *     XMEDIA_ERRCODE_INVALID_PARAM - 输入参数非法
 */
xmedia_s32 xmedia_mfusion_get_gyro_online_drift(const xmedia_u32 mfusion_id,
    xmedia_mfusion_drift *online_drift);

#ifdef __cplusplus
}
#endif /* __cplusplus */
#endif

