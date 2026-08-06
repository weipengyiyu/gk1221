///////////////////////////////////////////////////////////////////////////////
// KalmanTracker.cpp: KalmanTracker Class Implementation Declaration

#include "KalmanTracker.h"
#include "../../../alg/warp_affine/Eigen/Cholesky"
#include <iostream>
int KalmanTracker::kf_count = 0;
void KalmanTracker::init_kf(BaseObjInfo stateMat) {
  int ndim = 4;
  _motion_mat = Eigen::MatrixXf::Identity(8, 8);
  for (int i = 0; i < ndim; ++i) {
    _motion_mat(i, ndim + i) = 1.0f;
  }
  _update_mat = Eigen::MatrixXf::Identity(4, 8);

  _std_weight_position = 1. / 20;
  _std_weight_velocity = 1. / 160;

  float obj_width = stateMat.x2 - stateMat.x1;
  float obj_height = stateMat.y2 - stateMat.y1;

  float mean_pos[4];
  mean_pos[0] = (stateMat.x1 + stateMat.x2) / 2;
  mean_pos[1] = (stateMat.y1 + stateMat.y2) / 2;
  mean_pos[2] = obj_width / obj_height;
  mean_pos[3] = obj_height;
  float mean_vel[4] = {0.f, 0.f, 0.f, 0.f};

  KAL_MEAN mean;
  for (int i = 0; i < 8; ++i) {
    if (i < 4) {
      mean(i) = mean_pos[i];
    } else {
      mean(i) = mean_vel[i - 4];
    }
  }

  // init std
  KAL_MEAN std;
  std(0) = 2 * _std_weight_position * mean_pos[3];
  std(1) = 2 * _std_weight_position * mean_pos[3];
  std(2) = 1e-2;
  std(3) = 2 * _std_weight_position * mean_pos[3];
  std(4) = 10 * _std_weight_velocity * mean_pos[3];
  std(5) = 10 * _std_weight_velocity * mean_pos[3];
  std(6) = 1e-5;
  std(7) = 10 * _std_weight_velocity * mean_pos[3];

  KAL_MEAN tmp = std.array().square();
  KAL_COVA var = tmp.asDiagonal();
  m_mean = mean;
  m_cov = var;

  //other attribute
  m_conf_score = stateMat.conf_score;
  m_det_class = stateMat.det_class;
  m_sub_class = stateMat.sub_class;
  m_sub_cls_score = stateMat.sub_cls_score;
  m_roi_id = stateMat.roi_id;
}

// Predict the estimated bounding box.
BaseObjInfo KalmanTracker::predict() {
  // predict
  Eigen::Matrix<float, 1, 4, Eigen::RowMajor> std_pos;
  Eigen::Matrix<float, 1, 4, Eigen::RowMajor> std_vel;
  std_pos << _std_weight_position * m_mean(3), _std_weight_position * m_mean(3),
      1e-2, _std_weight_position * m_mean(3);
  std_vel << _std_weight_velocity * m_mean(3), _std_weight_velocity * m_mean(3),
      1e-5, _std_weight_velocity * m_mean(3);
  KAL_MEAN tmp;
  tmp.block<1, 4>(0, 0) = std_pos;
  tmp.block<1, 4>(0, 4) = std_vel;
  tmp = tmp.array().square();
  KAL_COVA motion_cov = tmp.asDiagonal();
  KAL_MEAN mean1 = _motion_mat * m_mean.transpose();
  KAL_COVA covariancel = _motion_mat * m_cov * (_motion_mat.transpose());
  covariancel += motion_cov;

  m_mean = mean1;
  m_cov = covariancel;

  m_age += 1;

  if (m_time_since_update > 0)
    m_hit_streak = 0;
  m_time_since_update += 1;

  BaseObjInfo predictBox =
      get_rect_xyrh(m_mean(0), m_mean(1), m_mean(2), m_mean(3));

  //m_history.push_back(predictBox);
  //return m_history.back();
  return predictBox;
}

// Update the state vector with observed bounding box.
void KalmanTracker::update(BaseObjInfo stateMat) {
  m_time_since_update = 0;
  //m_history.clear();
  m_hits += 1;
  m_hit_streak += 1;

  float obj_width = stateMat.x2 - stateMat.x1;
  float obj_height = stateMat.y2 - stateMat.y1;

  Eigen::Matrix<float, 1, 4, Eigen::RowMajor> mean_pos;
  mean_pos(0) = (stateMat.x1 + stateMat.x2) / 2;
  mean_pos(1) = (stateMat.y1 + stateMat.y2) / 2;
  mean_pos(2) = obj_width / obj_height;
  mean_pos(3) = obj_height;

  Eigen::Matrix<float, 1, 4, Eigen::RowMajor> std;
  std << _std_weight_position * m_mean(3), _std_weight_position * m_mean(3),
      1e-1, _std_weight_position * m_mean(3);
  KAL_HMEAN proj_mean = _update_mat * m_mean.transpose();
  KAL_HCOVA proj_covariance = _update_mat * m_cov * (_update_mat.transpose());
  Eigen::Matrix<float, 4, 4> diag = std.asDiagonal();
  diag = diag.array().square().matrix();
  proj_covariance += diag;

  Eigen::Matrix<float, 4, 8> B = (m_cov * _update_mat.transpose()).transpose();
  Eigen::Matrix<float, 8, 4> kalman_gain =
      (proj_covariance.llt().solve(B)).transpose();
  Eigen::Matrix<float, 1, 4> innovation = mean_pos - proj_mean;
  auto tmp = innovation * (kalman_gain.transpose());
  m_mean = (m_mean.array() + tmp.array()).matrix();
  m_cov = m_cov - kalman_gain * proj_covariance * (kalman_gain.transpose());
}

// Return the current state vector
BaseObjInfo KalmanTracker::get_state() {
  return get_rect_xyrh(m_mean(0), m_mean(1), m_mean(2), m_mean(3));
}

// Convert bounding box from [cx,cy,r, h] to [x,y,w,h] style.
BaseObjInfo KalmanTracker::get_rect_xyrh(float cx, float cy, float r, float h) {
  float w = h * r;
  float x1 = (cx - w / 2);
  float y1 = (cy - h / 2);
  float x2 = (cx + w / 2);
  float y2 = (cy + h / 2);
  
  if (x1 < 0 && cx > 0)
    x1 = 0;
  if (y1 < 0 && cy > 0)
    y1 = 0;
  
  BaseObjInfo return_obj;
  return_obj.x1 = x1;
  return_obj.x2 = x2;
  return_obj.y1 = y1;
  return_obj.y2 = y2;
  return_obj.det_class = m_det_class;
  return_obj.sub_class = m_sub_class;
  return_obj.conf_score = m_conf_score;
  return_obj.sub_cls_score = m_sub_cls_score;
  return_obj.track_count = m_age;
  return_obj.track_begin_time = m_track_begin_time;
  return_obj.track_status = m_track_status;
  return_obj.roi_id = m_roi_id;
  return return_obj;
}
