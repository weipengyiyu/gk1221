#include "c_def.h"
#include <cmath>

bool InPolygon(const PointF &P, const std::vector<PointF> &polygon)
{
    // 交点个数
    int nCross = 0;
    int nCount = polygon.size();
    for (int i = 0; i < nCount; i++)
    {
        PointF p1 = polygon[i];
        PointF p2 = polygon[(i + 1) % nCount]; // 点P1与P2形成连线
 
        if (p1.y == p2.y)
            continue;
        if (P.y < std::min(p1.y, p2.y))
            continue;
        if (P.y >= std::max(p1.y, p2.y))
            continue;
        // 求交点的x坐标（由直线两点式方程转化而来）
 
        double x0 = (double)(P.y - p1.y) * (double)(p2.x - p1.x) / (double)(p2.y - p1.y) + p1.x;
 
        // 只统计p1p2与p向右射线的交点
        if (x0 > P.x)
        {
            nCross++;
        }
    }
    // 交点为偶数，点在多边形之外
    // 交点为奇数，点在多边形之内
    if ((nCross % 2) == 1)
    {
        //g_proj_log.ShowInfo("点在区域内");
        return true;
    }
    else
    {
        //g_proj_log.ShowInfo("点在区域外");
        return false;
    }
}

cvRectF GetRectIntersect(const cvRectF& rect1, const cvRectF& rect2)
{
    float intersectX = std::max(rect1.x, rect2.x);
    float intersectY = std::max(rect1.y, rect2.y);
    float intersectWidth = std::min(rect1.x + rect1.width, rect2.x + rect2.width) - intersectX;
    float intersectHeight = std::min(rect1.y + rect1.height, rect2.y + rect2.height) - intersectY;

    // 如果交集区域的宽度和高度都大于0，则返回交集矩形
    if (intersectWidth > 0 && intersectHeight > 0) {
        return cvRectF(intersectX, intersectY, intersectWidth, intersectHeight);
    }

    return cvRectF();
}

cv_rect_t GetRectIntersect(const cv_rect_t& rect1, const cv_rect_t& rect2)
{
    int intersectX = std::max(rect1.x, rect2.x);
    int intersectY = std::max(rect1.y, rect2.y);
    int intersectWidth = std::min(rect1.x + rect1.width, rect2.x + rect2.width) - intersectX;
    int intersectHeight = std::min(rect1.y + rect1.height, rect2.y + rect2.height) - intersectY;

    // 如果交集区域的宽度和高度都大于0，则返回交集矩形
    if (intersectWidth > 0 && intersectHeight > 0) {
        return cv_rect_t(intersectX, intersectY, intersectWidth, intersectHeight);
    }

    return cv_rect_t();
}