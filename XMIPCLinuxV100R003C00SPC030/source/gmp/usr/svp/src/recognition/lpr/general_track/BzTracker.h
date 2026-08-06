#ifndef BZ_TRACKER_H_
#define BZ_TRACKER_H_
#include <vector>
#include "c_def.h"
namespace bzgpu{
    struct FrameResult;
    class BzMulTrackerImpl;
    class BzMulTracker{
        public:
        BzMulTracker();
        ~BzMulTracker();
        int init(int min_track_count, int frame_h, int frame_w, int roi_id, std::vector<float> &roi);
        int run(FrameResult &input_det_objs, FrameResult &out_track_objs);
        private:
            BzMulTrackerImpl * m_impl= nullptr;
            int m_roi_id;
            const float m_roi_ratio = 4.0f;
            float m_roi_iou_thresh = 0.1f;
            std::vector<PointF> m_detectPolygon;
    };
}
#endif
