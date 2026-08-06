/**
 * @file lv_demo_keypad_encoder.c
 *
 */

/*********************
 *      INCLUDES
 *********************/
#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>
#include <time.h>

#include "lvgl/lvgl.h"
#include "display/xcam_fbdev.h"
#include "sample_vehicle_gui.h"
#include "sample_vehicle_svp.h"
#include <pthread.h>
#include <stdio.h>
#include <signal.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

/*********************
 *      DEFINES
 *********************/
LV_FONT_DECLARE(lv_font_sourcehan_sc_heavy_14);
LV_FONT_DECLARE(lv_font_sourcehan_jp_heavy_14);
/**********************
 *      TYPEDEFS
 **********************/

#define GRID_COL_CNT (20 * 2)  //(16 * 3)
#define GRID_ROW_CNT (32 * 2)  //(9 * 3)
#define GRID_COL_SIZE 10
#define GRID_ROW_SIZE 10

typedef enum {
    E_GUI_HOME_MODE_PHOTOS = 0,
    E_GUI_HOME_MODE_INVALID,
} E_GUI_HOME_MODE;

typedef void (*gui_home_mode_photos_key_cb_t)(uint8_t key_val);

typedef void (*gui_menu_sd_format_cb_t)(void);

typedef struct {
    gui_home_mode_photos_key_cb_t photos_key_cb;
} gui_home_mode_t;

typedef struct {
    gui_menu_sd_format_cb_t sd_format;
} gui_menu_t;

typedef struct {
    gui_home_mode_t home_mode;
    gui_menu_t menu;
} gui_init_t;

typedef struct {
    lv_timer_t *timer_update_timestamp;
} home_page_photos_mode_obj_t;

typedef struct {
    lv_obj_t *main_obj;
    union {
        home_page_photos_mode_obj_t photos_obj;
    } sub_obj;
} home_page_obj_t;

typedef enum {
    E_GUI_LANGUAGE_ENGLISH = 0,
    E_GUI_LANGUAGE_SIMPLIFIED_CHINESE,
    E_GUI_LANGUAGE_JAPANESE,
    E_GUI_LANGUAGE_MAX,
} GUI_LANGUAGE_E;

typedef enum {
    E_GUI_LANGUAGE_DESC_SETUP = 0,
    E_GUI_LANGUAGE_DESC_OK,
    E_GUI_LANGUAGE_DESC_CANCEL,
    E_GUI_LANGUAGE_DESC_ON,
    E_GUI_LANGUAGE_DESC_OFF,
    E_GUI_LANGUAGE_DESC_FORMAT,
    E_GUI_LANGUAGE_DESC_DATE,
    E_GUI_LANGUAGE_DESC_LANGUAGE,
    E_GUI_LANGUAGE_DESC_AUTOPOWEROFF,
    E_GUI_LANGUAGE_DESC_LCDBRIGHTNESS,
    E_GUI_LANGUAGE_DESC_DATESTAMP,
    E_GUI_LANGUAGE_DESC_RESETDEFAULT,
    E_GUI_LANGUAGE_DESC_VERSION,
    E_GUI_LANGUAGE_DESC_MENU,
    E_GUI_LANGUAGE_DESC_1MIN,
    E_GUI_LANGUAGE_DESC_3MIN,
    E_GUI_LANGUAGE_DESC_5MIN,
    E_GUI_LANGUAGE_DESC_MAX,
} GUI_LANGUAGE_STR_DESCRIPTION_E;

typedef struct {
    GUI_LANGUAGE_E eLanguage;
    lv_font_t *pstFont;
} gui_language_mgr_t;

/**********************
 *  STATIC PROTOTYPES
 **********************/

/**********************
 *  STATIC VARIABLES
 **********************/
static const xmedia_char language_str_table[E_GUI_LANGUAGE_MAX][E_GUI_LANGUAGE_DESC_MAX][30] = {
    {"Setup", "Ok", "Cancel", "On", "Off", "Format", "Date", "Language", "Auto Power Off", "LCD Brightness", "Date Stamp", "Reset default", "Version", "Menu", "1 Minutes", "3 Minutes", "5 Minutes"},
    {"设置", "确认", "取消", "打开", "关闭", "格式化", "日期", "语言", "自动关机", "屏幕亮度", "时间戳", "恢复默认值", "版本", "菜单", "1 分钟", "3 分钟", "5 分钟"},
    {"設定", "確認", "キャンセル", "開く", "閉じる", "フォーマットする", "日付", "言語", "自動停止", "画面の明るさ", "タイムスタンプ", "デフォルトに戻す", "バージョン", "設定", "1 分", "3 分", "5 分"},
};

const lv_font_t *language_font_table[E_GUI_LANGUAGE_MAX] = {
    &lv_font_montserrat_14,
    &lv_font_sourcehan_sc_heavy_14,
    &lv_font_sourcehan_jp_heavy_14,
};

static lv_group_t *g;
static home_page_obj_t gstHomePageObj = {0};
static lv_obj_t *setup_obj = NULL;
static lv_obj_t *setup_sub_obj = NULL;
static gui_init_t *gpstGuiArgs = NULL;
static GUI_LANGUAGE_E geCurrentLanguage = E_GUI_LANGUAGE_SIMPLIFIED_CHINESE;

static xmedia_u32 g_width;
static xmedia_u32 g_heigh;

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

static xmedia_void set_group(lv_group_t *group)
{
    lv_group_set_default(group);
    lv_indev_t *cur_drv = NULL;
    for (;;) {
        cur_drv = lv_indev_get_next(cur_drv);
        if (!cur_drv) {
            break;
        }

        if (cur_drv->driver->type == LV_INDEV_TYPE_KEYPAD) {
            lv_indev_set_group(cur_drv, group);
        }

        if (cur_drv->driver->type == LV_INDEV_TYPE_ENCODER) {
            lv_indev_set_group(cur_drv, group);
        }
    }
}

static xmedia_void setup_sub_page_reset_group_before_destory(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_group_t *g_private = (lv_group_t *)lv_event_get_user_data(e);

    if (code == LV_EVENT_DELETE) {
        printf("[%s]Reset private group\n", __FUNCTION__);
        set_group(g);
        lv_group_focus_freeze(g, false);
        lv_group_focus_obj(lv_group_get_focused(g));

        lv_group_remove_all_objs(g_private);
        lv_group_del(g_private);
        printf("[%s]Reset private group ok\n", __FUNCTION__);
    }
}

static xmedia_void setup_sub_destory(xmedia_void)
{
    if (setup_sub_obj) {
        printf("Destory setup sub page\n");
        lv_obj_del(setup_sub_obj);
        setup_sub_obj = NULL;
    }
}

static xmedia_void get_formatted_current_timestamp(xmedia_char *buffer, size_t buffer_size)
{
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    strftime(buffer, buffer_size, "%Y/%m/%d %H:%M:%S", tm_info);
}

static xmedia_void photos_mode_update_timestamp_timer_cb(lv_timer_t *timer)
{
    xmedia_char str[20] = {0};
    get_formatted_current_timestamp(str, sizeof(str));
    lv_label_set_text((lv_obj_t *)timer->user_data, str);
    lv_obj_invalidate(timer->user_data);
}
static xmedia_void format_btn_event_cb(lv_event_t *e)
{
    lv_obj_t *btn = lv_event_get_current_target(e);
    lv_obj_t *label = lv_obj_get_child(btn, 0);

    const xmedia_char *txt = lv_label_get_text(label);
    if (txt) {
        printf("[%s]btn clicked: %s\n", __FUNCTION__, txt);
        if (0 == strcmp(language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_OK], txt)) {
            if (gpstGuiArgs->menu.sd_format) {
                gpstGuiArgs->menu.sd_format();
            }
        }

        setup_sub_destory();
    }
}

static xmedia_void format_page_create(xmedia_void)
{
    lv_group_t *g_private = lv_group_create();
    set_group(g_private);

    lv_obj_t *cont = lv_obj_create(lv_scr_act());
    setup_sub_obj = cont;
    lv_obj_set_size(cont, (lv_disp_get_hor_res(NULL) - 140) / 2, (lv_disp_get_ver_res(NULL) - 100) / 2);
    lv_obj_set_style_radius(cont, 12, LV_PART_MAIN);
    lv_obj_set_layout(cont, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(cont, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_center(cont);

    lv_obj_t *label = NULL;
    lv_obj_t *btn = NULL;

    label = lv_label_create(cont);
    lv_label_set_text(label, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_FORMAT]);

    btn = lv_btn_create(cont);
    lv_obj_add_event_cb(btn, format_btn_event_cb, LV_EVENT_CLICKED, NULL);
    lv_group_focus_obj(btn);
    label = lv_label_create(btn);
    lv_label_set_text(label, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_CANCEL]);

    btn = lv_btn_create(cont);
    lv_obj_add_event_cb(btn, format_btn_event_cb, LV_EVENT_CLICKED, NULL);
    label = lv_label_create(btn);
    lv_label_set_text(label, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_OK]);

    /*设置删除事件回调*/
    lv_obj_add_event_cb(cont, setup_sub_page_reset_group_before_destory, LV_EVENT_DELETE, (xmedia_void *)g_private);
}

typedef struct {
    lv_obj_t *spinbox_year;
    lv_obj_t *spinbox_mon;
    lv_obj_t *spinbox_day;
    lv_obj_t *spinbox_hour;
    lv_obj_t *spinbox_min;
    lv_obj_t *spinbox_sec;
} date_spinbox_t;

date_spinbox_t gstDateSpinBox = {0};

static xmedia_void date_btn_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *btn = lv_event_get_current_target(e);
    lv_obj_t *label = lv_obj_get_child(btn, 0);
    date_spinbox_t *date_spinbox = lv_event_get_user_data(e);

    if (code == LV_EVENT_CLICKED) {
        const xmedia_char *txt = lv_label_get_text(label);
        if (txt) {
            printf("[%s]btn clicked: %s\n", __FUNCTION__, txt);
            if (0 == strcmp(language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_OK], txt)) {
                struct tm time = {0};

                if (date_spinbox->spinbox_year) {
                    time.tm_year = lv_spinbox_get_value(date_spinbox->spinbox_year);
                }
                if (date_spinbox->spinbox_mon) {
                    time.tm_mon = lv_spinbox_get_value(date_spinbox->spinbox_mon);
                }
                if (date_spinbox->spinbox_day) {
                    time.tm_mday = lv_spinbox_get_value(date_spinbox->spinbox_day);
                }
                if (date_spinbox->spinbox_hour) {
                    time.tm_hour = lv_spinbox_get_value(date_spinbox->spinbox_hour);
                }
                if (date_spinbox->spinbox_min) {
                    time.tm_min = lv_spinbox_get_value(date_spinbox->spinbox_min);
                }
                if (date_spinbox->spinbox_sec) {
                    time.tm_sec = lv_spinbox_get_value(date_spinbox->spinbox_sec);
                }

                printf("[%s]date set: %04d/%02d/%02d %02d:%02d:%02d\n", __FUNCTION__,
                       time.tm_year,
                       time.tm_mon,
                       time.tm_mday,
                       time.tm_hour,
                       time.tm_min,
                       time.tm_sec);

                time.tm_year -= 1900;
                time.tm_mon -= 1;

                struct timeval tv;
                tv.tv_sec = mktime(&time);
                tv.tv_usec = 0;

                if (settimeofday(&tv, NULL) == 0) {
                    printf("System time(%ld) set successfully.\n", tv.tv_sec);
                } else {
                    printf("Error setting system time(%ld)\n", tv.tv_sec);
                }
            }

            setup_sub_destory();
        }
    }
}

static xmedia_void date_page_create(xmedia_void)
{
    time_t cur_time = time(NULL);
    struct tm *local_time = localtime(&cur_time);

    xmedia_s32 year = local_time->tm_year + 1900;
    xmedia_s32 mon = local_time->tm_mon + 1;
    xmedia_s32 day = local_time->tm_mday;
    xmedia_s32 hour = local_time->tm_hour;
    xmedia_s32 min = local_time->tm_min;
    xmedia_s32 sec = local_time->tm_sec;
    printf("date now: %04d/%02d/%02d %02d:%02d:%02d\n", year, mon, day, hour, min, sec);

    lv_group_t *g_private = lv_group_create();
    set_group(g_private);

    lv_obj_t *cont = lv_obj_create(lv_scr_act());
    setup_sub_obj = cont;
    lv_obj_set_size(cont, (lv_disp_get_hor_res(NULL) - 40) / 2, (lv_disp_get_ver_res(NULL) - 60) / 2);
    lv_obj_set_style_radius(cont, 12, LV_PART_MAIN);
    lv_obj_set_layout(cont, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(cont, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_center(cont);

    lv_obj_t *spinbox = NULL;
    lv_obj_t *label = NULL;
    lv_obj_t *btn = NULL;

    label = lv_label_create(cont);
    lv_label_set_text(label, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_DATE]);

    // 年
    spinbox = lv_spinbox_create(cont);
    gstDateSpinBox.spinbox_year = spinbox;
    lv_obj_add_flag(spinbox, LV_OBJ_FLAG_FLEX_IN_NEW_TRACK);
    lv_spinbox_set_range(spinbox, 2024, 2024 + 30);
    lv_spinbox_set_digit_format(spinbox, 4, 0);
    lv_spinbox_set_rollover(spinbox, true);
    lv_obj_set_width(spinbox, 60);
    lv_spinbox_set_value(spinbox, year);

    label = lv_label_create(cont);
    lv_label_set_text(label, "/");

    // 月
    spinbox = lv_spinbox_create(cont);
    gstDateSpinBox.spinbox_mon = spinbox;
    lv_spinbox_set_range(spinbox, 1, 12);
    lv_spinbox_set_digit_format(spinbox, 2, 0);
    lv_spinbox_set_rollover(spinbox, true);
    lv_obj_set_width(spinbox, 40);
    lv_spinbox_set_value(spinbox, mon);

    label = lv_label_create(cont);
    lv_label_set_text(label, "/");

    // 日
    spinbox = lv_spinbox_create(cont);
    gstDateSpinBox.spinbox_day = spinbox;
    lv_spinbox_set_range(spinbox, 1, 31);
    lv_spinbox_set_digit_format(spinbox, 2, 0);
    lv_spinbox_set_rollover(spinbox, true);
    lv_obj_set_width(spinbox, 40);
    lv_spinbox_set_value(spinbox, day);

    // 时
    spinbox = lv_spinbox_create(cont);
    gstDateSpinBox.spinbox_hour = spinbox;
    lv_obj_add_flag(spinbox, LV_OBJ_FLAG_FLEX_IN_NEW_TRACK);
    lv_spinbox_set_range(spinbox, 0, 23);
    lv_spinbox_set_digit_format(spinbox, 2, 0);
    lv_spinbox_set_rollover(spinbox, true);
    lv_obj_set_width(spinbox, 40);
    lv_spinbox_set_value(spinbox, hour);

    label = lv_label_create(cont);
    lv_label_set_text(label, ":");

    // 分
    spinbox = lv_spinbox_create(cont);
    gstDateSpinBox.spinbox_min = spinbox;
    lv_spinbox_set_range(spinbox, 0, 23);
    lv_spinbox_set_digit_format(spinbox, 2, 0);
    lv_spinbox_set_rollover(spinbox, true);
    lv_obj_set_width(spinbox, 40);
    lv_spinbox_set_value(spinbox, min);

    label = lv_label_create(cont);
    lv_label_set_text(label, ":");

    // 秒
    spinbox = lv_spinbox_create(cont);
    gstDateSpinBox.spinbox_sec = spinbox;
    lv_spinbox_set_range(spinbox, 0, 59);
    lv_spinbox_set_digit_format(spinbox, 2, 0);
    lv_spinbox_set_rollover(spinbox, true);
    lv_obj_set_width(spinbox, 40);
    lv_spinbox_set_value(spinbox, sec);

    // 按键
    btn = lv_btn_create(cont);
    lv_obj_add_flag(btn, LV_OBJ_FLAG_FLEX_IN_NEW_TRACK);
    lv_obj_set_style_bg_color(btn, lv_color_white(), LV_PART_MAIN);
    lv_obj_set_style_text_color(btn, lv_color_black(), LV_PART_MAIN);
    label = lv_label_create(btn);
    lv_label_set_text(label, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_OK]);
    lv_obj_add_event_cb(btn, date_btn_event_cb, LV_EVENT_CLICKED, &gstDateSpinBox);

    btn = lv_btn_create(cont);
    lv_obj_set_style_bg_color(btn, lv_color_white(), LV_PART_MAIN);
    lv_obj_set_style_text_color(btn, lv_color_black(), LV_PART_MAIN);
    label = lv_label_create(btn);
    lv_label_set_text(label, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_CANCEL]);
    lv_obj_add_event_cb(btn, date_btn_event_cb, LV_EVENT_CLICKED, &gstDateSpinBox);

    /*设置删除事件回调*/
    lv_obj_add_event_cb(cont, setup_sub_page_reset_group_before_destory, LV_EVENT_DELETE, (xmedia_void *)g_private);
}

lv_group_t *g_private;
extern xmedia_void gui_call_menu(xmedia_void);

static xmedia_void language_list_btn_event_cb(lv_event_t *e)
{
    uint32_t code = lv_event_get_key(e);
    lv_obj_t *obj = lv_event_get_current_target(e);
    lv_obj_t *list = lv_obj_get_parent(obj);
    GUI_LANGUAGE_E eCurrentLanguage = geCurrentLanguage;

    if (code == LV_KEY_DOWN) {
        eCurrentLanguage++;
        if (eCurrentLanguage == E_GUI_LANGUAGE_MAX) {
             eCurrentLanguage = E_GUI_LANGUAGE_ENGLISH;
        }
        lv_group_focus_next(g_private);
    }

    if (code == LV_KEY_UP) {
        eCurrentLanguage--;
        if (eCurrentLanguage < E_GUI_LANGUAGE_ENGLISH) {
             eCurrentLanguage = E_GUI_LANGUAGE_JAPANESE;
        }
        lv_group_focus_prev(g_private);
    }

    if (code == LV_KEY_LEFT) {
        const xmedia_char *txt = lv_list_get_btn_text(list, obj);
        printf("[%s]btn clicked: %s\n", __FUNCTION__, txt);

        if (txt) {
            if (0 == strcmp(txt, "English")) {
                geCurrentLanguage = E_GUI_LANGUAGE_ENGLISH;
            } else if (0 == strcmp(txt, "简体中文")) {
                geCurrentLanguage = E_GUI_LANGUAGE_SIMPLIFIED_CHINESE;
            } else if (0 == strcmp(txt, "日本語")) {
                geCurrentLanguage = E_GUI_LANGUAGE_JAPANESE;
            }
            lv_obj_set_style_text_font(lv_scr_act(), language_font_table[geCurrentLanguage], LV_PART_MAIN);

            if (eCurrentLanguage != geCurrentLanguage) {
                gui_call_menu();
            } else {
                setup_sub_destory();
            }
        }
    } else if (code == LV_EVENT_FOCUSED) {
        const xmedia_char *txt = lv_list_get_btn_text(lv_obj_get_parent(obj), obj);
        printf("[%s]btn foucsed: %s\n", __FUNCTION__, txt);
    } else if (code == LV_EVENT_DEFOCUSED) {
        const xmedia_char *txt = lv_list_get_btn_text(lv_obj_get_parent(obj), obj);
        printf("[%s]btn defoucsed: %s\n", __FUNCTION__, txt);
    }
}

static xmedia_void language_page_create(xmedia_void)
{
    printf("Create language page\n");

    lv_obj_t *cont = lv_obj_create(lv_scr_act());
    setup_sub_obj = cont;
    lv_obj_set_size(cont, (lv_disp_get_hor_res(NULL) - 40) / 2, (lv_disp_get_ver_res(NULL) - 100) / 2);
    lv_obj_set_style_radius(cont, 12, LV_PART_MAIN);
    lv_obj_set_layout(cont, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(cont, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_center(cont);
    lv_obj_set_scrollbar_mode(cont, LV_SCROLLBAR_MODE_ACTIVE);

    lv_obj_t *btn = NULL;
    lv_obj_t *label = NULL;

    label = lv_label_create(cont);
    lv_label_set_text(label, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_LANGUAGE]);

    lv_obj_update_layout(cont);

    lv_obj_t *list = lv_list_create(cont);
    lv_obj_set_width(list, lv_obj_get_width(cont));
    lv_obj_set_height(list, lv_obj_get_content_height(cont) - lv_obj_get_content_height(label));

    const xmedia_char *btn_name[] = {
        "English",
        "简体中文",
        "日本語",
    };

    g_private = lv_group_create();
    set_group(g_private);

    for (xmedia_s32 i = 0; i < sizeof(btn_name) / sizeof(btn_name[0]); i++) {
        btn = lv_list_add_btn(list, NULL, btn_name[i]);
        if (i == E_GUI_LANGUAGE_ENGLISH) {
            lv_obj_set_style_text_font(btn, &lv_font_montserrat_20, LV_PART_MAIN);
        } else if (i == E_GUI_LANGUAGE_SIMPLIFIED_CHINESE) {
            lv_obj_set_style_text_font(btn, &lv_font_sourcehan_sc_heavy_14, LV_PART_MAIN);
        } else if (i == E_GUI_LANGUAGE_JAPANESE) {
            lv_obj_set_style_text_font(btn, &lv_font_sourcehan_jp_heavy_14, LV_PART_MAIN);
        }
        lv_obj_add_event_cb(btn, language_list_btn_event_cb, LV_EVENT_KEY, NULL);
    }

    lv_group_focus_obj(lv_obj_get_child(list, geCurrentLanguage));

    /*设置删除事件回调*/
    lv_obj_add_event_cb(cont, setup_sub_page_reset_group_before_destory, LV_EVENT_DELETE, (xmedia_void *)g_private);
}

static xmedia_void autopoweroff_list_btn_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *obj = lv_event_get_current_target(e);
    lv_obj_t *list = lv_obj_get_parent(obj);

    if (code == LV_EVENT_CLICKED) {
        const xmedia_char *txt = lv_list_get_btn_text(list, obj);
        printf("[%s]btn clicked: %s\n", __FUNCTION__, txt);

        if (txt) {
            if (0 == strcmp(txt, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_1MIN])) {
                // TODO YOUR CODE
            } else if (0 == strcmp(txt, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_3MIN])) {
            } else if (0 == strcmp(txt, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_5MIN])) {
            } else if (0 == strcmp(txt, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_OFF])) {
            }

            setup_sub_destory();
        }
    }
}

static xmedia_void autopoweroff_page_create(xmedia_void)
{
    printf("Create auto power off page\n");

    lv_obj_t *cont = lv_obj_create(lv_scr_act());
    setup_sub_obj = cont;
    lv_obj_set_size(cont, (lv_disp_get_hor_res(NULL) - 140) / 2, (lv_disp_get_ver_res(NULL) - 45) / 2);
    lv_obj_set_style_radius(cont, 12, LV_PART_MAIN);
    lv_obj_set_layout(cont, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(cont, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_center(cont);
    lv_obj_set_scrollbar_mode(cont, LV_SCROLLBAR_MODE_ACTIVE);

    lv_obj_t *btn = NULL;
    lv_obj_t *label = NULL;

    label = lv_label_create(cont);
    lv_label_set_text(label, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_AUTOPOWEROFF]);

    lv_obj_update_layout(cont);

    lv_obj_t *list = lv_list_create(cont);
    lv_obj_set_width(list, lv_obj_get_width(cont));
    lv_obj_set_height(list, lv_obj_get_content_height(cont) - lv_obj_get_content_height(label));

    const xmedia_char *btn_name[] = {
        language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_1MIN],
        language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_3MIN],
        language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_5MIN],
        language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_OFF],
    };

    lv_group_t *g_private = lv_group_create();
    set_group(g_private);

    for (xmedia_s32 i = 0; i < sizeof(btn_name) / sizeof(btn_name[0]); i++) {
        btn = lv_list_add_btn(list, NULL, btn_name[i]);
        lv_obj_add_event_cb(btn, autopoweroff_list_btn_event_cb, LV_EVENT_CLICKED, NULL);
    }

    lv_group_focus_obj(lv_obj_get_child(list, 0));

    /*设置删除事件回调*/
    lv_obj_add_event_cb(cont, setup_sub_page_reset_group_before_destory, LV_EVENT_DELETE, (xmedia_void *)g_private);
}

static xmedia_s32 gs32LcdBrightness = 50;

static xmedia_void brightness_slider_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *slider = lv_event_get_target(e);
    lv_obj_t *label = lv_event_get_user_data(e);

    if (code == LV_EVENT_VALUE_CHANGED) {
        gs32LcdBrightness = (xmedia_s32)lv_slider_get_value(slider);
        xmedia_char buf[8];
        lv_snprintf(buf, sizeof(buf), "%d%%", gs32LcdBrightness);
        lv_label_set_text(label, buf);
    } else if (code == LV_EVENT_CLICKED) {
        setup_sub_destory();
    }
}

static xmedia_void brightness_page_create(xmedia_void)
{
    lv_group_t *g_private = lv_group_create();
    set_group(g_private);

    lv_obj_t *cont = lv_obj_create(lv_scr_act());
    setup_sub_obj = cont;
    lv_obj_set_size(cont, (lv_disp_get_hor_res(NULL) - 40) / 2, (lv_disp_get_ver_res(NULL) - 60) / 2);
    lv_obj_set_style_radius(cont, 12, LV_PART_MAIN);
    lv_obj_set_layout(cont, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(cont, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_center(cont);

    lv_obj_t *label = NULL;
    lv_obj_t *slider = NULL;

    label = lv_label_create(cont);
    lv_label_set_text(label, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_LCDBRIGHTNESS]);

    slider = lv_slider_create(cont);
    lv_obj_set_width(slider, (lv_disp_get_hor_res(NULL) - 80) / 2);
    lv_slider_set_range(slider, 0, 100);
    lv_slider_set_value(slider, gs32LcdBrightness, LV_ANIM_ON);
    lv_obj_add_event_cb(slider, brightness_slider_event_cb, LV_EVENT_CLICKED, NULL);
    label = lv_label_create(cont);
    xmedia_char buf[8];
    lv_snprintf(buf, sizeof(buf), "%d%%", gs32LcdBrightness);
    lv_label_set_text(label, buf);
    lv_obj_add_event_cb(slider, brightness_slider_event_cb, LV_EVENT_VALUE_CHANGED, label);

    /*设置删除事件回调*/
    lv_obj_add_event_cb(cont, setup_sub_page_reset_group_before_destory, LV_EVENT_DELETE, (xmedia_void *)g_private);
}

static xmedia_void datestamp_list_btn_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *obj = lv_event_get_current_target(e);
    lv_obj_t *list = lv_obj_get_parent(obj);

    if (code == LV_EVENT_CLICKED) {
        const xmedia_char *txt = lv_list_get_btn_text(list, obj);
        printf("[%s]btn clicked: %s\n", __FUNCTION__, txt);

        if (txt) {
            if (0 == strcmp(txt, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_ON])) {
                // TODO YOUR CODE
            } else if (0 == strcmp(txt, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_OFF])) {
            }

            setup_sub_destory();
        }
    }
}

static xmedia_void datestamp_page_create(xmedia_void)
{
    printf("Create date stamp page\n");

    lv_obj_t *cont = lv_obj_create(lv_scr_act());
    setup_sub_obj = cont;
    lv_obj_set_size(cont, (lv_disp_get_hor_res(NULL) - 140) / 2, (lv_disp_get_ver_res(NULL) - 110) / 2);
    lv_obj_set_style_radius(cont, 12, LV_PART_MAIN);
    lv_obj_set_layout(cont, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(cont, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_center(cont);
    lv_obj_set_scrollbar_mode(cont, LV_SCROLLBAR_MODE_ACTIVE);

    lv_obj_t *btn = NULL;
    lv_obj_t *label = NULL;

    label = lv_label_create(cont);
    lv_label_set_text(label, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_DATESTAMP]);

    lv_obj_update_layout(cont);

    lv_obj_t *list = lv_list_create(cont);
    lv_obj_set_width(list, lv_obj_get_width(cont));
    lv_obj_set_height(list, lv_obj_get_content_height(cont) - lv_obj_get_content_height(label));

    const xmedia_char *btn_name[] = {
        language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_ON],
        language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_OFF],
    };

    lv_group_t *g_private = lv_group_create();
    set_group(g_private);

    for (xmedia_s32 i = 0; i < sizeof(btn_name) / sizeof(btn_name[0]); i++) {
        btn = lv_list_add_btn(list, NULL, btn_name[i]);
        lv_obj_add_event_cb(btn, datestamp_list_btn_event_cb, LV_EVENT_CLICKED, NULL);
    }

    lv_group_focus_obj(lv_obj_get_child(list, 0));

    /*设置删除事件回调*/
    lv_obj_add_event_cb(cont, setup_sub_page_reset_group_before_destory, LV_EVENT_DELETE, (xmedia_void *)g_private);
}

static xmedia_void reset_default_btn_event_cb(lv_event_t *e)
{
    lv_obj_t *btn = lv_event_get_current_target(e);
    lv_obj_t *label = lv_obj_get_child(btn, 0);

    const xmedia_char *txt = lv_label_get_text(label);
    if (txt) {
        printf("[%s]btn clicked: %s\n", __FUNCTION__, txt);
        if (0 == strcmp(language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_OK], txt)) {
            // TODO YOUR CODE
        }

        setup_sub_destory();
    }
}

static xmedia_void reset_default_page_create(xmedia_void)
{
    lv_group_t *g_private = lv_group_create();
    set_group(g_private);

    lv_obj_t *cont = lv_obj_create(lv_scr_act());
    setup_sub_obj = cont;
    lv_obj_set_size(cont, (lv_disp_get_hor_res(NULL) - 40) / 2, (lv_disp_get_ver_res(NULL) - 100) / 2);
    lv_obj_set_style_radius(cont, 12, LV_PART_MAIN);
    lv_obj_set_layout(cont, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(cont, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_center(cont);

    lv_obj_t *label = NULL;
    lv_obj_t *btn = NULL;

    label = lv_label_create(cont);
    xmedia_char text[50] = {0};
    snprintf(text, sizeof(text), "%s %s?", language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_MENU], language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_RESETDEFAULT]);
    lv_label_set_text(label, text);

    btn = lv_btn_create(cont);
    lv_obj_add_event_cb(btn, reset_default_btn_event_cb, LV_EVENT_CLICKED, NULL);
    lv_group_focus_obj(btn);
    label = lv_label_create(btn);
    lv_label_set_text(label, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_CANCEL]);

    btn = lv_btn_create(cont);
    lv_obj_add_event_cb(btn, reset_default_btn_event_cb, LV_EVENT_CLICKED, NULL);
    label = lv_label_create(btn);
    lv_label_set_text(label, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_OK]);

    /*设置删除事件回调*/
    lv_obj_add_event_cb(cont, setup_sub_page_reset_group_before_destory, LV_EVENT_DELETE, (xmedia_void *)g_private);
}

static xmedia_void version_msgbox_create(xmedia_void)
{
    lv_obj_t *mbox = lv_msgbox_create(lv_scr_act(), language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_VERSION], NULL, NULL, true);
    setup_sub_obj = mbox;
    lv_obj_set_width(mbox, (lv_disp_get_hor_res(NULL) - 140) / 2);
    lv_obj_set_style_pad_left(lv_msgbox_get_title(mbox), 0, LV_PART_MAIN);
    /*固定焦点到关闭按钮*/
    lv_group_focus_obj(lv_msgbox_get_close_btn(mbox));
    lv_obj_add_state(lv_msgbox_get_close_btn(mbox), LV_STATE_FOCUS_KEY);
    lv_group_focus_freeze(g, true);
    /*设置对象居中*/
    lv_obj_align(mbox, LV_ALIGN_CENTER, 0, 0);

    lv_obj_t *label = lv_label_create(lv_msgbox_get_content(mbox));
    lv_label_set_text(label, "V1.0.0");
    lv_obj_center(label);
}

xmedia_s32 g_list_cnt;

static xmedia_void setup_menu_list_btn_event_cb(lv_event_t *e)
{
    uint32_t code = lv_event_get_key(e);
    lv_obj_t *obj = lv_event_get_current_target(e);

    if (code == LV_KEY_DOWN) {
        g_list_cnt++;
        if (g_list_cnt == 8) {
             g_list_cnt = 0;
        }
        lv_group_focus_next(g);
    }

    if (code == LV_KEY_UP) {
        g_list_cnt--;
        if (g_list_cnt < 0) {
             g_list_cnt = 8;
        }
        lv_group_focus_prev(g);
    }

    if (code == LV_KEY_LEFT) {
        const xmedia_char *txt = lv_list_get_btn_text(lv_obj_get_parent(obj), obj);
        printf("[%s]btn clicked: %s\n", __FUNCTION__, txt);

        if (txt) {
            if (0 == strcmp(txt, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_FORMAT])) {
                format_page_create();
            } else if (0 == strcmp(txt, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_DATE])) {
                date_page_create();
            } else if (0 == strcmp(txt, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_LANGUAGE])) {
                language_page_create();
            } else if (0 == strcmp(txt, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_AUTOPOWEROFF])) {
                autopoweroff_page_create();
            } else if (0 == strcmp(txt, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_LCDBRIGHTNESS])) {
                brightness_page_create();
            } else if (0 == strcmp(txt, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_DATESTAMP])) {
                datestamp_page_create();
            } else if (0 == strcmp(txt, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_RESETDEFAULT])) {
                reset_default_page_create();
            } else if (0 == strcmp(txt, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_VERSION])) {
                version_msgbox_create();
            }
        }
    } else if (code == LV_EVENT_FOCUSED) {
        const xmedia_char *txt = lv_list_get_btn_text(lv_obj_get_parent(obj), obj);
        printf("[%s]btn foucsed: %s\n", __FUNCTION__, txt);
    } else if (code == LV_EVENT_DEFOCUSED) {
        const xmedia_char *txt = lv_list_get_btn_text(lv_obj_get_parent(obj), obj);
        printf("[%s]btn defoucsed: %s\n", __FUNCTION__, txt);
    }
}

static xmedia_void setup_menu_destory(xmedia_void)
{
    setup_sub_destory();

    if (setup_obj) {
        printf("Destory menu setup\n");

        lv_obj_t *obj = setup_obj;

        lv_obj_del(obj);
        setup_obj = NULL;
    }
}

static xmedia_void setup_menu_create(xmedia_void)
{
    if (!setup_obj) {
        printf("Create menu setup\n");
        lv_obj_t *cont = lv_obj_create(lv_scr_act());
        setup_obj = cont;
        /*设置对象大小*/
        lv_obj_set_size(cont, lv_disp_get_hor_res(NULL) / 4, lv_disp_get_ver_res(NULL) * 3 / 4);
        /*设置圆角*/
        //lv_obj_set_style_radius(cont, 16, LV_PART_MAIN);
        /*设置弹性布局*/
        lv_obj_set_layout(cont, LV_LAYOUT_FLEX);
        /*设置弹性布局的跟随规则*/
        lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_COLUMN);
        /*设置弹性布局的对其规则*/
        lv_obj_set_flex_align(cont, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        /*设置居中*/
        lv_obj_center(cont);
        /*设置滚动条模式：需要时*/
        lv_obj_set_scrollbar_mode(cont, LV_SCROLLBAR_MODE_ACTIVE);

        static lv_style_t style_transp;
        lv_style_init(&style_transp);
        lv_style_set_bg_opa(&style_transp, LV_OPA_TRANSP); //背景透明
        lv_style_set_border_width(&style_transp, 0);  //没有边框
        lv_obj_add_style(cont, &style_transp, 0);

        lv_obj_t *btn = NULL;
        lv_obj_t *label = NULL;

        label = lv_label_create(cont);
        lv_label_set_text(label, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_SETUP]);
        lv_obj_add_style(label, &style_transp, 0);
        lv_obj_set_style_text_color(label, lv_color_white(), LV_PART_MAIN);

        lv_obj_update_layout(cont);

        lv_obj_t *list = lv_list_create(cont);
        lv_obj_set_width(list, lv_obj_get_width(cont));
        lv_obj_set_height(list, lv_obj_get_content_height(cont) - lv_obj_get_content_height(label));
        lv_obj_set_style_border_width(list, 0, LV_PART_MAIN);
        lv_obj_set_style_text_color(list, lv_color_white(), LV_PART_MAIN);

        lv_obj_add_style(list, &style_transp, 0);

        btn = lv_list_add_btn(list, LV_SYMBOL_SD_CARD, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_FORMAT]);
        lv_obj_add_event_cb(btn, setup_menu_list_btn_event_cb, LV_EVENT_KEY, NULL);
        lv_obj_add_style(btn, &style_transp, 0);
        lv_obj_set_style_text_color(btn, lv_color_white(), LV_PART_MAIN);

        btn = lv_list_add_btn(list, LV_SYMBOL_SETTINGS, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_DATE]);
        lv_obj_add_event_cb(btn, setup_menu_list_btn_event_cb, LV_EVENT_KEY, NULL);
        lv_obj_add_style(btn, &style_transp, 0);
        lv_obj_set_style_text_color(btn, lv_color_white(), LV_PART_MAIN);

        btn = lv_list_add_btn(list, LV_SYMBOL_SETTINGS, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_LANGUAGE]);
        lv_obj_add_event_cb(btn, setup_menu_list_btn_event_cb, LV_EVENT_KEY, NULL);
        lv_obj_add_style(btn, &style_transp, 0);
        lv_obj_set_style_text_color(btn, lv_color_white(), LV_PART_MAIN);

        btn = lv_list_add_btn(list, LV_SYMBOL_SETTINGS, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_AUTOPOWEROFF]);
        lv_obj_add_event_cb(btn, setup_menu_list_btn_event_cb, LV_EVENT_KEY, NULL);
        lv_obj_add_style(btn, &style_transp, 0);
        lv_obj_set_style_text_color(btn, lv_color_white(), LV_PART_MAIN);

        btn = lv_list_add_btn(list, LV_SYMBOL_SETTINGS, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_LCDBRIGHTNESS]);
        lv_obj_add_event_cb(btn, setup_menu_list_btn_event_cb, LV_EVENT_KEY, NULL);
        lv_obj_add_style(btn, &style_transp, 0);
        lv_obj_set_style_text_color(btn, lv_color_white(), LV_PART_MAIN);

        btn = lv_list_add_btn(list, LV_SYMBOL_SETTINGS, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_DATESTAMP]);
        lv_obj_add_event_cb(btn, setup_menu_list_btn_event_cb, LV_EVENT_KEY, NULL);
        lv_obj_add_style(btn, &style_transp, 0);
        lv_obj_set_style_text_color(btn, lv_color_white(), LV_PART_MAIN);

        btn = lv_list_add_btn(list, LV_SYMBOL_SETTINGS, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_RESETDEFAULT]);
        lv_obj_add_event_cb(btn, setup_menu_list_btn_event_cb, LV_EVENT_KEY, NULL);
        lv_obj_add_style(btn, &style_transp, 0);
        lv_obj_set_style_text_color(btn, lv_color_white(), LV_PART_MAIN);

        btn = lv_list_add_btn(list, LV_SYMBOL_SETTINGS, language_str_table[geCurrentLanguage][E_GUI_LANGUAGE_DESC_VERSION]);
        lv_obj_add_event_cb(btn, setup_menu_list_btn_event_cb, LV_EVENT_KEY, NULL);
        lv_obj_add_style(btn, &style_transp, 0);
        lv_obj_set_style_text_color(btn, lv_color_white(), LV_PART_MAIN);
    }
}

typedef struct {
    uint8_t col;
    uint8_t row;
    xmedia_char *txt;
} home_page_grid_obj_t;

static E_GUI_HOME_MODE geHomePageMode = E_GUI_HOME_MODE_PHOTOS;

static lv_obj_t *home_page_grid_text_create(lv_obj_t *parent, home_page_grid_obj_t *obj)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_grid_cell(label,
                         LV_GRID_ALIGN_START, obj->col, 1,
                         LV_GRID_ALIGN_CENTER, obj->row, 1);
    lv_obj_center(label);
    lv_label_set_text(label, obj->txt);

    return label;
}

static xmedia_void home_page_key_event_cb(lv_event_t *e)
{
    uint32_t k = lv_event_get_key(e);

    if (k == LV_KEY_LEFT || k == LV_KEY_RIGHT || k == LV_KEY_ENTER) {
        if (k == LV_KEY_LEFT) {
            printf("[%s] left\n", __FUNCTION__);
        } else if (k == LV_KEY_RIGHT) {
            printf("[%s] right\n", __FUNCTION__);
        } else if (k == LV_KEY_ENTER) {
            printf("[%s] enter\n", __FUNCTION__);
        }
    }
}

static xmedia_void home_destory(xmedia_void)
{
    if (gstHomePageObj.main_obj) {
        printf("Destory home\n");
        if (geHomePageMode == E_GUI_HOME_MODE_PHOTOS) {
            if (gstHomePageObj.sub_obj.photos_obj.timer_update_timestamp) {
                printf("Stop photos update timestamp timer\n");
                lv_timer_del(gstHomePageObj.sub_obj.photos_obj.timer_update_timestamp);
            }
        }
        lv_obj_del(gstHomePageObj.main_obj);
        memset(&gstHomePageObj, 0, sizeof(gstHomePageObj));
    }
}

static xmedia_void home_create(xmedia_void)
{
    if (!gstHomePageObj.main_obj) {
        printf("Create home, Mode = %d\n", geHomePageMode);
        lv_obj_t *cont = lv_obj_create(lv_scr_act());
        gstHomePageObj.main_obj = cont;

        static lv_coord_t col_dsc[GRID_COL_CNT + 1] = {0};
        for (xmedia_s32 i = 0; i < GRID_COL_CNT; i++) {
            col_dsc[i] = GRID_COL_SIZE;
        }
        col_dsc[GRID_COL_CNT] = LV_GRID_TEMPLATE_LAST;

        static lv_coord_t row_dsc[GRID_ROW_CNT + 1] = {0};
        for (xmedia_s32 i = 0; i < GRID_ROW_CNT; i++) {
            row_dsc[i] = GRID_ROW_SIZE;
        }
        row_dsc[GRID_ROW_CNT] = LV_GRID_TEMPLATE_LAST;

        /*设置对象大小*/
        lv_obj_set_size(cont, lv_disp_get_hor_res(NULL), lv_disp_get_ver_res(NULL));
        /*设置居中*/
        lv_obj_center(cont);
        /*关闭滚动条*/
        lv_obj_set_scrollbar_mode(cont, LV_SCROLLBAR_MODE_OFF);
        /*设置背景透明度*/
        lv_obj_set_style_bg_opa(cont, LV_OPA_TRANSP, LV_PART_MAIN);
        /*设置边框宽度*/
        lv_obj_set_style_border_width(cont, 0, LV_PART_MAIN);
        /*设置字体白色*/
        lv_obj_set_style_text_color(cont, lv_color_white(), LV_PART_MAIN);
        /*设置字体透明度*/
        lv_obj_set_style_text_opa(cont, 252, LV_PART_MAIN);
        /*设置边距*/
        lv_obj_set_style_pad_all(cont, 0, LV_PART_MAIN);
        /*设置圆角*/
        lv_obj_set_style_radius(cont, 0, LV_PART_MAIN);

        /*创建上容器*/
        lv_obj_t *top_cont = lv_obj_create(cont);
        lv_obj_set_size(top_cont, lv_disp_get_hor_res(NULL), 30);
        lv_obj_set_align(top_cont, LV_ALIGN_TOP_LEFT);
        /*设置网格横向描述*/
        lv_obj_set_style_grid_column_dsc_array(top_cont, col_dsc, 0);
        /*设置网格纵向描述*/
        lv_obj_set_style_grid_row_dsc_array(top_cont, row_dsc, 0);
        /*设置网格布局*/
        lv_obj_set_layout(top_cont, LV_LAYOUT_GRID);
        lv_obj_set_scrollbar_mode(top_cont, LV_SCROLLBAR_MODE_OFF);
        lv_obj_set_style_bg_opa(top_cont, LV_OPA_TRANSP, LV_PART_MAIN);
        lv_obj_set_style_border_width(top_cont, 0, LV_PART_MAIN);
        lv_obj_set_style_text_color(top_cont, lv_color_white(), LV_PART_MAIN);
        lv_obj_set_style_pad_top(top_cont, 1, LV_PART_MAIN);
        lv_obj_set_style_pad_left(top_cont, 6, LV_PART_MAIN);
        lv_obj_set_style_radius(top_cont, 0, LV_PART_MAIN);
        lv_obj_update_layout(top_cont);

        lv_obj_t *label;

        xmedia_char time_str[20] = {0};
        get_formatted_current_timestamp(time_str, sizeof(time_str));
        home_page_grid_obj_t stBottomGridObjText[] = {
            {0, 0, time_str},
        };
        label = home_page_grid_text_create(top_cont, &stBottomGridObjText[0]);
        gstHomePageObj.sub_obj.photos_obj.timer_update_timestamp = lv_timer_create(photos_mode_update_timestamp_timer_cb, 1000, label);

        lv_group_add_obj(g, cont);
        lv_obj_add_event_cb(cont, home_page_key_event_cb, LV_EVENT_KEY, NULL);
    }
}

xmedia_void gui_call_menu(xmedia_void)
{
    if (setup_obj) {
        printf("[%s]Leave setup(%p), goto home\n", __FUNCTION__, setup_obj);
        setup_menu_destory();
        home_create();
    } else {
        printf("[%s]Leave home, goto setup\n", __FUNCTION__);
        home_destory();
        setup_menu_create();
    }
}

xmedia_void gui_init(gui_init_t *init_args)
{
    gpstGuiArgs = (gui_init_t *)malloc(sizeof(gui_init_t));
    memcpy(gpstGuiArgs, init_args, sizeof(gui_init_t));

    g = lv_group_create();
    lv_group_set_default(g);

    lv_indev_t *cur_drv = NULL;
    for (;;) {
        cur_drv = lv_indev_get_next(cur_drv);
        if (!cur_drv) {
            break;
        }

        if (cur_drv->driver->type == LV_INDEV_TYPE_KEYPAD) {
            lv_indev_set_group(cur_drv, g);
        }

        if (cur_drv->driver->type == LV_INDEV_TYPE_ENCODER) {
            lv_indev_set_group(cur_drv, g);
        }
    }

    printf("scr width  = %d\n", lv_obj_get_width(lv_scr_act()));
    printf("scr height = %d\n", lv_obj_get_height(lv_scr_act()));
    /*设置背景透明*/
    lv_obj_set_style_bg_opa(lv_scr_act(), LV_OPA_TRANSP, LV_PART_MAIN);
    /*设置全局字体*/
    lv_obj_set_style_text_font(lv_scr_act(), language_font_table[geCurrentLanguage], LV_PART_MAIN);

    home_create();

    return;
}

xmedia_void gui_deinit(xmedia_void)
{
    setup_menu_destory();

    home_destory();

    lv_group_del(g);

    free(gpstGuiArgs);

    return;
}

static xmedia_void rounder_cb(struct _lv_disp_drv_t *disp_drv, lv_area_t *area)
{
    if (area->x2 % 2 == 0 && area->x2 > 0) {
        area->x2++;
    }

    if (area->x1 % 2 != 0 && area->x1 > 0) {
        area->x1--;
    }
}

/*Get the currently being pressed key.  0 if no key is pressed*/
static xmedia_u32 keypad_get_key(xmedia_void)
{
    //xmedia_char c = 0;
    xmedia_char s[10] = {0};
    fd_set fds;
    struct timeval tv;
    xmedia_s32 retval;

    // init fds
    FD_ZERO(&fds);
    FD_SET(STDIN_FILENO, &fds);

    // set timeout
    tv.tv_sec = 0;
    tv.tv_usec = 10 * 1000;

    retval = select(STDIN_FILENO + 1, &fds, NULL, NULL, &tv);

    if (retval == -1) {
        perror("select");
        return 0;
    } else if (retval) {
        memset(s, 0, sizeof(s));
        fgets(s, sizeof(s), stdin);
        s[strcspn(s, "\n")] = '\0';

        printf("##GETKEY:%s\n", s);
        for (xmedia_s32 i = 0; i < sizeof(s); i++) {
            if (s[i] != 0) {
                printf("%#x ", s[i]);
            }
        }
        printf("\n");

        if (s[0] == 0x1b && s[1] == 0x5b && s[2] == 0x44) {
            printf("Enter \"Left\"\n");
            return LV_KEY_LEFT;
        } else if (s[0] == 0x1b && s[1] == 0x5b && s[2] == 0x43) {
            printf("Enter \"Right\"\n");
            return LV_KEY_RIGHT;
        } else if (s[0] == 0x1b && s[1] == 0x5b && s[2] == 0x41) {
            printf("Enter \"Up\"\n");
            return LV_KEY_UP;
        } else if (s[0] == 0x1b && s[1] == 0x5b && s[2] == 0x42) {
            printf("Enter \"Down\"\n");
            return LV_KEY_DOWN;
        } else if (s[0] == 0x1b && s[1] == 0x5b && s[2] == 0x35 && s[3] == 0x7e) {
            printf("Enter \"Prev\"\n");
            return LV_KEY_PREV;
        } else if (s[0] == 0x1b && s[1] == 0x5b && s[2] == 0x36 && s[3] == 0x7e) {
            printf("Enter \"Next\"\n");
            return LV_KEY_NEXT;
        } else if (s[0] == ' ' && s[1] == '\0') {
            printf("Enter \"Enter\"\n");
            return LV_KEY_ENTER;
        } else if (s[0] == 'm' && s[1] == '\0') {
            gui_call_menu();
            return 0;
        }

        return 0;
    } else {
        return 0;
    }
}

static xmedia_void keypad_read(lv_indev_drv_t *indev_drv, lv_indev_data_t *data)
{
    static xmedia_u32 last_key = 0;

    /*Get whether the a key is pressed and save the pressed key*/
    xmedia_u32 act_key = keypad_get_key();
    if (act_key != 0) {
        data->state = LV_INDEV_STATE_PR;
        last_key = act_key;
    } else {
        data->state = LV_INDEV_STATE_REL;
    }

    data->key = last_key;
}

xmedia_s32 ui_init(xmedia_u32 width, xmedia_u32 heigh)
{
    /*LittlevGL init*/
    lv_init();

    g_width = width;
    g_heigh = heigh;

    /*Linux frame buffer device init*/
    xcam_fbdev_init(0, width, heigh);

    /*Initialize a descriptor for the buffer*/
    static lv_disp_draw_buf_t disp_buf;
    if (xcam_fbdev_get_disp_buf1(0) != NULL) {
        lv_disp_draw_buf_init(&disp_buf, (lv_color_t *)xcam_fbdev_get_disp_buf1(0), (lv_color_t *)xcam_fbdev_get_disp_buf2(0), xcam_fbdev_get_disp_buf_size(0));
    } else {
        return -1;
    }

    /*Initialize and register a display driver*/
    static lv_disp_drv_t disp_drv;
    lv_disp_drv_init(&disp_drv);
    disp_drv.draw_buf = &disp_buf;
    disp_drv.flush_cb = xcam_fbdev_flush_fb0;
    disp_drv.rounder_cb = rounder_cb;
    disp_drv.hor_res = width;
    disp_drv.ver_res = heigh;
    disp_drv.full_refresh = 1;
    disp_drv.screen_transp = 1;
    lv_disp_drv_register(&disp_drv);

    /*Input the input device driver*/
    /*Register a keypad input device*/
    static lv_indev_drv_t indev_drv;
    lv_indev_drv_init(&indev_drv);
    indev_drv.type = LV_INDEV_TYPE_KEYPAD;
    indev_drv.read_cb = keypad_read;
    lv_indev_drv_register(&indev_drv);

    // ui
    gui_init_t gui_args = {0};
    gui_init(&gui_args);

    start_loop_lvgl_timer_handler();

    LV_LOG("\ninit successfully!\n");
    return 0;
}

xmedia_void ui_exit(xmedia_void)
{
    gui_deinit();

    // /*Linux frame buffer device exit*/
    xcam_fbdev_exit(0);

    // /*LittlevGL deinit*/
    lv_deinit();
}
