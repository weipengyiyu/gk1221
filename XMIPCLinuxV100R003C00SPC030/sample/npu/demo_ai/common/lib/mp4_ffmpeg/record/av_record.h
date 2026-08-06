#ifndef _SM_AV_RECORD1_H_ 
#define _SM_AV_RECORD1_H_

#include "storage_management/storage_management.h"

#ifdef __cplusplus
extern "C"{
#endif

int JM_AVRecord_init(JM_AV_FORMAT_E format);

int JM_AVRecord_deinit();

long long JM_AVRecord_getRrcordSize();

float JM_AVRecord_getRrcordSchedule();

#ifdef __cplusplus
}
#endif

#endif
