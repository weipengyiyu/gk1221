///////////////////////////////////////////////////////////////////////////////
// KalmanTracker.h: KalmanTracker Class Declaration

#ifndef KALMAN_H_
#define KALMAN_H_

#include "BzGpuAI.h"
#include <ctime>
#include <iostream>
#include <utility>
#include <ctime>
#include "../../../alg/warp_affine/Eigen/Core"
#include "../../../alg/warp_affine/Eigen/Dense"

using namespace std;
using namespace bzgpu;


typedef Eigen::Matrix<float, 1, 8, Eigen::RowMajor> KAL_MEAN;
typedef Eigen::Matrix<float, 8, 8, Eigen::RowMajor> KAL_COVA;
typedef Eigen::Matrix<float, 1, 4, Eigen::RowMajor> KAL_HMEAN;
typedef Eigen::Matrix<float, 4, 4, Eigen::RowMajor> KAL_HCOVA;

// This class represents the internel state of individual tracked objects observed as bounding box.
class KalmanTracker
{
public:
	KalmanTracker()
	{
		BaseObjInfo zero_obj;
		zero_obj.x1 = 0;
		zero_obj.y1 = 0;
		zero_obj.x2 = 0;
		zero_obj.y2 = 0;

		init_kf(zero_obj);
		m_time_since_update = 0;
		m_hits = 0;
		m_hit_streak = 0;
		m_age = 0;
		m_id = kf_count;
		m_track_status = 1;
	}
	KalmanTracker(BaseObjInfo initRect, const time_t& begin_time)
	{
		init_kf(initRect);
		m_time_since_update = 0;
		m_hits = 0;
		m_hit_streak = 0;
		m_age = 0;
		m_id = kf_count;
		m_track_begin_time = begin_time;
		m_track_end_time = -1;
		kf_count++;
		//防止tracker id溢出超过一定值后即可归零
		if(kf_count > 100000000){
			kf_count = 0;
		}
		m_track_status = 1;
	}

	~KalmanTracker()
	{
		m_history.clear();
	}

	BaseObjInfo predict();
	void update(BaseObjInfo stateMat);
	
	BaseObjInfo get_state();
	BaseObjInfo get_rect_xyrh(float cx, float cy, float r, float h);

	static int kf_count;

	int m_time_since_update;
	int m_hits;
	int m_hit_streak;
	int m_age;
	int m_id;
	int m_track_status=0;
	int m_roi_id = -1;
private:
	void init_kf(BaseObjInfo stateMat);

	std::vector<BaseObjInfo> m_history;

	Eigen::Matrix<float, 8, 8, Eigen::RowMajor> _motion_mat;
	Eigen::Matrix<float, 4, 8, Eigen::RowMajor> _update_mat;
    float _std_weight_position;	// 位置权重
    float _std_weight_velocity; // 速度权重
	KAL_MEAN m_mean;
	KAL_COVA m_cov;

	OBJ_CLASS m_det_class;
	OBJ_CLASS m_sub_class;
	float m_conf_score;
	float m_sub_cls_score;
	time_t m_track_begin_time; //开始跟踪时间
	time_t m_track_end_time;   //结束跟踪时间
};




#endif