#include "face/face_tracker.h"

#include <algorithm>
#include <cmath>
#include <cstring>

float SingleFaceTracker::IntersectionOverUnion(const FaceBox& a,
                                               const FaceBox& b)
{
    int x1 = std::max(a.left, b.left);
    int y1 = std::max(a.top, b.top);
    int x2 = std::min(a.right, b.right);
    int y2 = std::min(a.bottom, b.bottom);
    int inter_w = std::max(0, x2 - x1);
    int inter_h = std::max(0, y2 - y1);
    float inter = (float)inter_w * (float)inter_h;
    float area_a = (float)std::max(0, a.right - a.left) *
                   (float)std::max(0, a.bottom - a.top);
    float area_b = (float)std::max(0, b.right - b.left) *
                   (float)std::max(0, b.bottom - b.top);
    float uni = area_a + area_b - inter;
    return uni > 0.f ? inter / uni : 0.f;
}

SingleFaceTracker::SingleFaceTracker()
    : has_face_(false),
      state_(FACE_IDENTITY_PENDING),
      missed_frames_(0),
      frames_since_recognition_(0),
      recognition_requested_(false)
{
    memset(&face_, 0, sizeof(face_));
}

void SingleFaceTracker::Update(const FaceBox& face)
{
    if (!has_face_ || !IsSameTarget(face))
    {
        has_face_ = true;
        face_ = face;
        state_ = FACE_IDENTITY_PENDING;
        name_.clear();
        missed_frames_ = 0;
        frames_since_recognition_ = 0;
        recognition_requested_ = true;
        return;
    }

    face_ = face;
    missed_frames_ = 0;
    ++frames_since_recognition_;
    if (frames_since_recognition_ >= 10)
    {
        frames_since_recognition_ = 0;
        recognition_requested_ = true;
    }
}

void SingleFaceTracker::MarkMissing()
{
    if (!has_face_)
        return;
    ++missed_frames_;
    if (missed_frames_ >= 4)
    {
        has_face_ = false;
        state_ = FACE_IDENTITY_PENDING;
        name_.clear();
        missed_frames_ = 0;
        frames_since_recognition_ = 0;
        recognition_requested_ = false;
    }
}

bool SingleFaceTracker::ConsumeRecognitionRequest()
{
    if (!recognition_requested_)
        return false;
    recognition_requested_ = false;
    return true;
}

void SingleFaceTracker::ApplyRecognition(bool known,
                                         const std::string& name)
{
    state_ = known ? FACE_IDENTITY_KNOWN : FACE_IDENTITY_UNKNOWN;
    name_ = known ? name : std::string();
}

void SingleFaceTracker::RecognitionFailed()
{
    // Keep the previous color/name, or remain yellow if no result exists.
}

bool SingleFaceTracker::IsSameTarget(const FaceBox& face) const
{
    if (!has_face_)
        return false;
    if (IntersectionOverUnion(face_, face) > 0.3f)
        return true;

    float cx0 = ((float)face_.left + face_.right) * 0.5f;
    float cy0 = ((float)face_.top + face_.bottom) * 0.5f;
    float cx1 = ((float)face.left + face.right) * 0.5f;
    float cy1 = ((float)face.top + face.bottom) * 0.5f;
    float distance = std::sqrt((cx1 - cx0) * (cx1 - cx0) +
                               (cy1 - cy0) * (cy1 - cy0));
    float scale = (float)std::max(face_.right - face_.left,
                                  face_.bottom - face_.top);
    return distance < scale * 0.6f;
}
