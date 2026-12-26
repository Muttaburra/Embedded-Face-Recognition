#ifndef LUCKFOX_RKNN_RECOGNITION_AUDIO_POLICY_H
#define LUCKFOX_RKNN_RECOGNITION_AUDIO_POLICY_H

#include <chrono>
#include <string>

#include "face/face_types.h"

enum RecognitionAudioAction
{
    RECOGNITION_AUDIO_NONE = 0,
    RECOGNITION_AUDIO_ILLEGAL,
    RECOGNITION_AUDIO_GREETING_MORNING,
    RECOGNITION_AUDIO_GREETING_AFTERNOON,
    RECOGNITION_AUDIO_GREETING_EVENING
};

class RecognitionAudioPolicy
{
public:
    /// @brief 使用默认未注册确认时间创建策略
    /// @return 无
    RecognitionAudioPolicy();

    /// @brief 使用指定未注册确认时间创建策略
    /// @param unknown_confirm_ms 未注册确认时间，单位毫秒
    /// @return 无
    explicit RecognitionAudioPolicy(int unknown_confirm_ms);

    /// @brief 重置识别状态和未注册确认过程
    /// @return 无
    void Reset();

    /// @brief 根据最新识别状态计算音频动作
    /// @param state 当前识别状态
    /// @param name 已注册人员姓名
    /// @param now 当前单调时钟时间
    /// @param local_hour 当前本地小时
    /// @param recognition_event 当前是否有新的识别结果
    /// @return 应执行的音频动作
    RecognitionAudioAction Update(
        FaceIdentityState state,
        const std::string& name,
        std::chrono::steady_clock::time_point now,
        int local_hour,
        bool recognition_event);

    /// @brief 获取当前本地小时
    /// @return 有效小时为 0 到 23，失败返回 -1
    static int CurrentLocalHour();

private:
    /// @brief 清空未注册确认过程状态
    /// @return 无
    void ResetUnknownEpisode();

    /// @brief 根据本地小时选择问候音频动作
    /// @param local_hour 当前本地小时
    /// @return 对应的问候音频动作
    static RecognitionAudioAction GreetingForHour(int local_hour);

    int unknown_confirm_ms_;
    bool has_state_;
    FaceIdentityState last_state_;
    std::string last_name_;
    bool unknown_episode_active_;
    std::chrono::steady_clock::time_point unknown_started_;
    int unknown_confirmations_;
    bool illegal_played_;
};

#endif
