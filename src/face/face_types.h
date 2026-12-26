#ifndef LUCKFOX_RKNN_FACE_TYPES_H
#define LUCKFOX_RKNN_FACE_TYPES_H

#include <chrono>

enum FaceIdentityState
{
    FACE_IDENTITY_PENDING = 0,
    FACE_IDENTITY_KNOWN,
    FACE_IDENTITY_UNKNOWN
};

struct FaceBox
{
    int left;
    int top;
    int right;
    int bottom;
    float score;
    float landmarks[10];
};

struct FaceResult
{
    FaceBox face;
    bool has_face;
    int frame_width;
    int frame_height;
    float inference_fps;
    std::chrono::steady_clock::time_point updated_at;
    bool valid;
};

#endif
