// #ifndef _SM_AV_RECORD_H_ 
// #define _SM_AV_RECORD_H_
// #endif


#ifndef _SM_AV_RECORD_H_
#define _SM_AV_RECORD_H_

#include "xmedia_debug.h"
#include "sample_comm.h"
#include "sample_comm_sys.h"
#include "sample_comm_venc.h"
#include "sample_comm_isp.h"

#ifdef __cplusplus
extern "C" {
#endif

// 配置：存储目录（可运行时修改）
extern char g_record_dir[256];

// 配置：每段时长（秒），默认 180 = 3分钟
extern int g_segment_duration_sec;

// 初始化录制模块（建议程序启动时调用一次）
int recorder_init(void);

// 写入一帧 H.265 数据（由 VENC 线程调用）
// @param data: H.265 码流指针
// @param len:  码流长度（字节）
// @return: 0=成功, -1=错误
int recorder_write_stream(const xmedia_venc_stream* pstStream);

// 强制切换到新文件（可选，如手动分段）
int recorder_switch_file(void);

// 关闭当前文件（程序退出前调用）
void recorder_close(void);

#ifdef __cplusplus
}
#endif

#endif // _SM_AV_RECORD_H_