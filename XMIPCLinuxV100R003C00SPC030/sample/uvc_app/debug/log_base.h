/*
 * Copyright (c) XMEDIA. All rights reserved.
 */
#ifndef __LOG_BASE_H__
#define __LOG_BASE_H__

#ifndef DEBUG_LEVEL
#define DEBUG_LEVEL 5
#endif

#define LOG_LEVEL_E 1
#define LOG_LEVEL_W 2
#define LOG_LEVEL_I 3
#define LOG_LEVEL_T 4
#define LOG_LEVEL_D 5

/**
 * RED    [error]
 * YELLOW [warn]
 * GREEN  [info]
 * GREEN  [trace]
 * BLUE   [debug]
 */

#ifdef PRINT_COLOR_ON
#define RED      "\033[1;31m"
#define YELLOW   "\033[1;33m"
#define GREEN    "\033[1;32m"
#define BLUE     "\033[1;34m"
#define NONE     "\033[m"
#else
#define RED      ""
#define YELLOW   ""
#define GREEN    ""
#define BLUE     ""
#define NONE     ""
#endif

#define TAG "LOG"

#define LOGE(fmt, args...) do { \
    if (DEBUG_LEVEL >= LOG_LEVEL_E) { \
        printf(RED "[%s E] <%s : %d> " fmt NONE, \
                TAG, __func__, __LINE__, ##args); \
    } \
} while (0)

#define LOGW(fmt, args...) do { \
    if (DEBUG_LEVEL >= LOG_LEVEL_W) { \
        printf(YELLOW "[%s W] <%s : %d> " fmt NONE, \
                TAG, __func__, __LINE__, ##args); \
    } \
} while (0)

#define LOGI(fmt, args...) do { \
    if (DEBUG_LEVEL >= LOG_LEVEL_I) { \
        printf(GREEN "[%s I] <%s : %d> " fmt NONE, \
                TAG, __func__, __LINE__, ##args); \
    } \
} while (0)

#define LOGT(fmt, args...) do { \
    if (DEBUG_LEVEL >= LOG_LEVEL_T) { \
        printf(GREEN fmt NONE, ##args); \
    } \
} while (0)

#define LOGD(fmt, args...) do { \
    if (DEBUG_LEVEL >= LOG_LEVEL_D) { \
        printf(NONE "[%s D] <%s : %d> " fmt NONE, \
                TAG, __func__, __LINE__, ##args); \
    } \
} while (0)

#endif
