#ifndef LUCKFOX_RKNN_FACE_TRACKER_H
#define LUCKFOX_RKNN_FACE_TRACKER_H

#include <string>

#include "face/face_types.h"

class SingleFaceTracker
{
public:
    /// @brief 创建单目标人脸跟踪器
    /// @return 无
    SingleFaceTracker();

    /// @brief 使用新检测框更新跟踪状态
    /// @param face 当前帧最大人脸框
    /// @return 无
    void Update(const FaceBox& face);

    /// @brief 标记当前帧未检测到人脸
    /// @return 无
    void MarkMissing();

    /// @brief 查询并清除本次识别请求标志
    /// @return 需要识别返回 true，否则返回 false
    bool ConsumeRecognitionRequest();

    /// @brief 应用一次人脸识别结果
    /// @param known 是否匹配到已注册人员
    /// @param name 匹配到的人员姓名
    /// @return 无
    void ApplyRecognition(bool known, const std::string& name);

    /// @brief 识别失败时保留当前身份显示状态
    /// @return 无
    void RecognitionFailed();

    /// @brief 判断当前是否存在跟踪目标
    /// @return 存在目标返回 true，否则返回 false
    bool HasFace() const { return has_face_; }

    /// @brief 获取当前跟踪的人脸框
    /// @return 人脸框引用
    const FaceBox& Face() const { return face_; }

    /// @brief 获取当前身份状态
    /// @return 身份状态
    FaceIdentityState State() const { return state_; }

    /// @brief 获取已匹配人员姓名
    /// @return 人员姓名引用
    const std::string& Name() const { return name_; }

private:
    /// @brief 计算两个人脸框的交并比
    /// @param a 第一个人脸框
    /// @param b 第二个人脸框
    /// @return 交并比
    static float IntersectionOverUnion(const FaceBox& a,
                                       const FaceBox& b);

    /// @brief 判断新检测框是否属于当前跟踪目标
    /// @param face 新检测框
    /// @return 属于同一目标返回 true，否则返回 false
    bool IsSameTarget(const FaceBox& face) const;

    bool has_face_;
    FaceBox face_;
    FaceIdentityState state_;
    std::string name_;
    int missed_frames_;
    int frames_since_recognition_;
    bool recognition_requested_;
};

#endif
