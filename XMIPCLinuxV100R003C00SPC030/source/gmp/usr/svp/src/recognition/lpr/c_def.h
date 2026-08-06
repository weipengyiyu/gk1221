
#ifndef _COMMON_TYPES_H_
#define _COMMON_TYPES_H_
#include "xmedia_video_common.h"
#include <stdint.h>
#include <vector>
#include <string>


#define PLATE_KPS                 4

#ifndef ALIGN_DOWN
#define ALIGN_DOWN(value, align) (((value)/(align))*(align))
#endif


typedef struct cv_point
{   
    float x; 
    float y;
}cv_point_t;

typedef struct cv_rect
{
    cv_rect(int x = 0, int y = 0, int width = 0, int height = 0)
    : x(x), y(y), width(width), height(height) {}

    int x;
    int y;
    int width;
    int height;
}cv_rect_t;

typedef struct cvRectF
{
    cvRectF(float x = 0, float y = 0, float width = 0, float height = 0)
    : x(x), y(y), width(width), height(height) {}
    
    float area()
    {
        return width * height;
    }

    float x;
    float y;
    float width;
    float height;
}cvRectF;

typedef enum {
    OBJ_UNKNOWN = 0,    //未知类型  目标短暂丢失时可能会出现这个type
    OBJ_HEAD,           //行人 头
    OBJ_PEOPLE,         //行人
    OBJ_DOG,            //狗
    OBJ_CAT,            //猫
    OBJ_VEHICLES,       //机动车
    OBJ_EBIKE,          //电瓶车
    OBJ_TRICYCLE        //三轮车
} ObjType;

typedef struct cv_pos
{
    cv_rect_t rect;
    float score;
    ObjType type;
}cv_pos_t;


typedef struct CaptureInfo
{
	time_t catchtime;  //撞线结束后时间
	int id;  //id 

	int input_output_flag;	//-1为一个方向，1为一个方向

	std::string logstring; //log日志

}CaptureInfo;


#define TRACK_STATUS_TRACKING   0
#define TRACK_STATUS_OK         1
#define TRACK_STATUS_FAILED     2
#define TRACK_STATUS_DROPED     3

typedef struct SENSOR_ATTR {
    //sensor图像宽
    int sensor_img_w;
    //sensor图像高
    int sensor_img_h;
    //sensor图像格式
    xmedia_video_pixel_format fmt;
} SENSOR_ATTR_T;

typedef struct C_IMAGE {
    //图像宽
    int img_w;
    //图像高 
    int img_h;
    //图像通道
    int img_c;
    //图像内容指针
    unsigned char* data;
} C_IMAGE_T;


typedef struct cv_obj_track_target{
    cv_pos_t obj_pos;
    int track_id;
    int t_count;
    bool is_detect;
}cv_obj_track_target_t;

typedef enum {
    VEHICLE_UNKNOWN                 = 0,    //未知类型
    VEHICLE_CAR                     = 1, 
    VEHICLE_TRUCK                   = 2,
    VEHICLE_BUS                     = 3
} VEHICLE_TYPE;

typedef struct cv_head_pos{
    cv_rect_t rect;
    bool is_helmat;
    float score; 
}cv_head_pos_t;

typedef struct cv_head_info{
    std::vector<cv_head_pos_t> head;    //人头结构化信息
    int his_average_count;              //从开始检测到当前帧,该id的统计平均人头数量
}cv_head_info_t;

typedef struct cv_traffic_track_target{
    cv_pos_t obj_pos;
    cv_head_info_t h_info;
    VEHICLE_TYPE v_type;
    int v_color;
    int v_brand;
    int track_id;
    int t_count;
    bool is_detect;
}cv_traffic_track_target_t;

typedef enum {
    // 1-蓝底白字
    PLATE_BLUE                    = 1,
    // 2-黄底黑字 
    PLATE_YELLOW                  = 2,
    // 3-绿底黑字 
    PLATE_GREEN                   = 3,
    // 4-白底黑字 
    PLATE_WHITE                   = 4,
    // 5-黑底白字 
    PLATE_BLACK                   = 5
} PLATE_COLOR;

typedef struct cv_plate_char
{
    // 字符索引
    int index;
    // 字符分数
    float char_score;
} cv_plate_char_t;

typedef struct cv_plate_res{
    cv_rect_t rect;
    cv_point_t key_points[PLATE_KPS];
    // 0=蓝 1=黑 2=黄 3=白 4=绿 5=大新
    int color;
    float color_score; // 颜色分数
    std::string license;
    float license_score;
    std::vector<cv_plate_char_t> char_info; // 每个字符的索引和分数信息
    int track_id;   //和传入分析的id相对应
}cv_plate_res_t;

typedef struct PointF{
    float x,y;
    PointF(float x=0,float y=0):x(x),y(y){}

    //向量+
    PointF operator +(const PointF &b)const
    {
        return PointF(x+b.x,y+b.y);
    }
    //向量-
    PointF operator -(const PointF &b)const
    {
        return PointF(x-b.x,y-b.y);
    }
    //点积
    float operator *(const PointF &b)const
    {
        return x*b.x + y*b.y;
    }
    //叉积
    //P^Q>0,P在Q的顺时针方向；<0，P在Q的逆时针方向；=0，P，Q共线，可能同向或反向
    float operator ^(const PointF &b)const
    {
        return x*b.y - b.x*y;
    }
}Pointf;

typedef struct PointI {
    PointI(int x = 0, int y = 0)
    :x(x), y(y) {}
    int x;
    int y;
}PointI;

typedef struct cvSizef {
    cvSizef(float width = 0, float height = 0)
    :width(width), height(height) {}
    float width;
    float height;
}cvSizef;

//判断点P在多边形内-射线法
bool InPolygon(const PointF &P, const std::vector<PointF> &polygon);

cvRectF GetRectIntersect(const cvRectF& rect1, const cvRectF& rect2);
cv_rect_t GetRectIntersect(const cv_rect_t& rect1, const cv_rect_t& rect2);


#endif
