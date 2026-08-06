#include "BzTracker.h"
#include "BzGpuAI.h"
#include "Hungarian.h"
#include "KalmanTracker.h"
#include <assert.h>
#include <ctime>
#include <set>
#include <vector>
namespace bzgpu {
static double compIou(BaseObjInfo bb_test, BaseObjInfo bb_gt) {
  float in_x1 = std::max(bb_test.x1, bb_gt.x1);
  float in_y1 = std::max(bb_test.y1, bb_gt.y1);
  float in_x2 = std::min(bb_test.x2, bb_gt.x2);
  float in_y2 = std::min(bb_test.y2, bb_gt.y2);
  int in_width = std::max(in_x2 - in_x1, 0.f);
  int in_height = std::max(in_y2 - in_y1, 0.f);
  float un_area = (bb_test.x2 - bb_test.x1) * (bb_test.y2 - bb_test.y1) +
                  (bb_gt.x2 - bb_gt.x1) * (bb_gt.y2 - bb_gt.y1) -
                  in_height * in_width;
  return (double)(in_height * in_width / un_area);
}

class BzMulTrackerImpl {
public:
  BzMulTrackerImpl(){};
  ~BzMulTrackerImpl(){};
  int run(std::vector<ObjInfo> &dets, std::vector<ObjInfo> &tracks);

public:
  int m_min_track_cout;
  int m_max_age = 5; //允许跟踪器多少帧丢失
  float m_iou_threshold = 0.2f;
  std::vector<KalmanTracker> m_trackers;
};

int BzMulTrackerImpl::run(std::vector<ObjInfo> &dets,
                          std::vector<ObjInfo> &tracks) {
  time_t current_timestamp;
  time(&current_timestamp);
  if (m_trackers.size() == 0) {
    // initialize kalman m_trackers using first detections.
    for (auto &obj : dets) {
      m_trackers.emplace_back(KalmanTracker(obj.base_info, current_timestamp));
    }
  }
  
  // get tracker output
  // 删除的跟踪目标需要记录最后一帧信息
  tracks.clear();
  std::vector<BaseObjInfo> pre_bboxes;
  for (auto it = m_trackers.begin(); it != m_trackers.end();) {
    BaseObjInfo pBox = (*it).predict();
    if (pBox.x1 >= 0 && pBox.y1 >= 0) {
      pre_bboxes.emplace_back(pBox);
      it++;
    } else {
      (*it).m_track_status = 3; //结束跟踪标志位设置
      ObjInfo res;
      res.base_info = (*it).get_state();
      res.base_info.track_id = (*it).m_id + 1;
      res.base_info.track_end_time = current_timestamp;
      tracks.emplace_back(res);
      it = m_trackers.erase(it);
    }
  }

  int trk_num = pre_bboxes.size();
  int det_num = dets.size();
  std::vector<std::vector<double>> iouMat;
  iouMat.resize(trk_num, vector<double>(det_num, 0));
  for (int i = 0; i < trk_num; ++i) {
    for (int j = 0; j < det_num; ++j) {
      iouMat[i][j] = 1 - compIou(pre_bboxes[i], dets[j].base_info);
    }
  }

  HungarianAlgorithm HungAlgo;
  std::vector<int> assignment;
  HungAlgo.Solve(iouMat, assignment);

  std::set<int> unmatched_det;
  std::set<int> unmatched_traject;
  std::set<int> all_items;
  std::set<int> matched_items;
  
  if (det_num > trk_num) {
    for (int n = 0; n < det_num; ++n) {
      all_items.insert(n);
    }

    for (int i = 0; i < trk_num; ++i) {
      matched_items.insert(assignment[i]);
    }

    set_difference(
        all_items.begin(), all_items.end(), matched_items.begin(),
        matched_items.end(),
        insert_iterator<set<int>>(unmatched_det, unmatched_det.begin()));
  } else if (det_num < trk_num) {
    for (int i = 0; i < trk_num; ++i) {
      if (assignment[i] == -1) {
        unmatched_traject.insert(i);
      }
    }
  } else
    ;

  std::vector<PointI> matched_pairs;
  for (int i = 0; i < trk_num; ++i) {
    if (assignment[i] == -1)
      continue;
    // filter low iou
    if (1 - iouMat[i][assignment[i]] < m_iou_threshold) {
      unmatched_traject.insert(i);
      unmatched_det.insert(assignment[i]);
    } else {
      matched_pairs.push_back(PointI(i, assignment[i]));
    }
  }
  // update tracker
  for (auto &pair : matched_pairs) {
    int trk_idx = pair.x;
    int det_idx = pair.y;
    m_trackers[trk_idx].update(dets[det_idx].base_info);
  }

  // create and initialise new m_trackers for unmatched detections
  for (auto &umd_idx : unmatched_det) {
    m_trackers.emplace_back(
        KalmanTracker(dets[umd_idx].base_info, current_timestamp));
  }

  for (auto it = m_trackers.begin(); it != m_trackers.end();) {
    if (((*it).m_time_since_update < 1) &&
        ((*it).m_hit_streak >= m_min_track_cout)) {
      //稳定跟踪第一帧是进入跟踪，后续状态为持续跟踪
      if ((*it).m_hit_streak > m_min_track_cout)
        (*it).m_track_status = 2;
      ObjInfo res;
      res.base_info = (*it).get_state();
      res.base_info.track_id = (*it).m_id + 1;
      tracks.emplace_back(res);
      it++;
    } else if (it != m_trackers.end() && (*it).m_time_since_update > m_max_age) {
      (*it).m_track_status = 3; //结束跟踪标志位设置
      ObjInfo res;
      res.base_info = (*it).get_state();
      res.base_info.track_id = (*it).m_id + 1;
      res.base_info.track_end_time = current_timestamp;
      tracks.emplace_back(res);
      it = m_trackers.erase(it);
    } else {
      it++;
    }
  }
  return 0;
}

BzMulTracker::BzMulTracker() {}

BzMulTracker::~BzMulTracker() {
  if (m_impl != nullptr) {
    delete m_impl;
  }
}

int BzMulTracker::init(int min_track_count, int frame_h, int frame_w,
                       int roi_id, std::vector<float> &roi) {
  if (m_impl == nullptr) {
    m_impl = new BzMulTrackerImpl();
  }
  m_impl->m_min_track_cout = min_track_count;
  m_roi_id = roi_id;
  
    //初始化roi区域
    for (size_t i = 0; i < roi.size();) {
        m_detectPolygon.emplace_back(roi[i], roi[i + 1]);
        i += 2;
    }
  return 0;
}

int BzMulTracker::run(FrameResult &input_det_objs,
                      FrameResult &out_track_objs) {
  auto &det_infos = input_det_objs.obj_infos;
  //设置所有的目标的roi id，只有与roi区域相交才能进入跟踪
  std::vector<ObjInfo> filter_dets;
  for(auto it = det_infos.begin(); it != det_infos.end();){
    // 通过判断目标中心点在区域内，则开始跟踪
    double centerX = ((*it).base_info.x1 + (*it).base_info.x2) / 2;
    double centerY = ((*it).base_info.y1 + (*it).base_info.y2) / 2;
    PointF centerPoint(centerX, centerY);
    if(InPolygon(centerPoint, m_detectPolygon)){
      (*it).base_info.roi_id = m_roi_id;
      filter_dets.emplace_back((*it));
      it=det_infos.erase(it);
    }else{
      it++;
    }
  }

  std::vector<ObjInfo> track_infos;
  m_impl->run(filter_dets, track_infos);
  out_track_objs.obj_infos = track_infos;
  return 0;
}
} // namespace bzgpu
