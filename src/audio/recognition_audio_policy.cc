#include "audio/recognition_audio_policy.h"

#include <time.h>

#include <algorithm>

namespace
{
const int kDefaultUnknownConfirmMs = 1000;
const int kMinimumValidYear = 2024;
}

RecognitionAudioPolicy::RecognitionAudioPolicy()
    : RecognitionAudioPolicy(kDefaultUnknownConfirmMs)
{
}

RecognitionAudioPolicy::RecognitionAudioPolicy(int unknown_confirm_ms)
    : unknown_confirm_ms_(std::max(0, unknown_confirm_ms)),
      has_state_(false),
      last_state_(FACE_IDENTITY_PENDING),
      unknown_episode_active_(false),
      unknown_confirmations_(0),
      illegal_played_(false)
{
}

void RecognitionAudioPolicy::Reset()
{
    has_state_ = false;
    last_state_ = FACE_IDENTITY_PENDING;
    last_name_.clear();
    ResetUnknownEpisode();
}

RecognitionAudioAction RecognitionAudioPolicy::Update(
    FaceIdentityState state,
    const std::string& name,
    std::chrono::steady_clock::time_point now,
    int local_hour,
    bool recognition_event)
{
    RecognitionAudioAction action = RECOGNITION_AUDIO_NONE;

    if (state == FACE_IDENTITY_PENDING)
    {
        ResetUnknownEpisode();
    }
    else if (state == FACE_IDENTITY_KNOWN)
    {
        bool changed =
            !has_state_ || last_state_ != FACE_IDENTITY_KNOWN ||
            last_name_ != name;
        ResetUnknownEpisode();
        if (changed)
            action = GreetingForHour(local_hour);
    }
    else
    {
        bool new_episode =
            !has_state_ || last_state_ != FACE_IDENTITY_UNKNOWN ||
            !unknown_episode_active_;
        if (new_episode)
        {
            unknown_episode_active_ = true;
            unknown_started_ = now;
            unknown_confirmations_ = recognition_event ? 1 : 0;
            illegal_played_ = false;
        }
        else if (recognition_event)
        {
            ++unknown_confirmations_;
        }

        long long elapsed_ms =
            std::chrono::duration_cast<std::chrono::milliseconds>(
                now - unknown_started_).count();
        if (!illegal_played_ &&
            unknown_confirmations_ >= 2 &&
            elapsed_ms >= unknown_confirm_ms_)
        {
            illegal_played_ = true;
            action = RECOGNITION_AUDIO_ILLEGAL;
        }
    }

    has_state_ = true;
    last_state_ = state;
    last_name_ = state == FACE_IDENTITY_KNOWN
                     ? name
                     : std::string();
    return action;
}

int RecognitionAudioPolicy::CurrentLocalHour()
{
    time_t current = time(NULL);
    struct tm local_time;
    if (current == (time_t)-1 ||
        localtime_r(&current, &local_time) == NULL)
    {
        return -1;
    }
    if (local_time.tm_year + 1900 < kMinimumValidYear)
        return -1;
    return local_time.tm_hour;
}

void RecognitionAudioPolicy::ResetUnknownEpisode()
{
    unknown_episode_active_ = false;
    unknown_started_ = std::chrono::steady_clock::time_point();
    unknown_confirmations_ = 0;
    illegal_played_ = false;
}

RecognitionAudioAction RecognitionAudioPolicy::GreetingForHour(
    int local_hour)
{
    if (local_hour >= 5 && local_hour < 12)
        return RECOGNITION_AUDIO_GREETING_MORNING;
    if (local_hour >= 12 && local_hour < 18)
        return RECOGNITION_AUDIO_GREETING_AFTERNOON;
    if (local_hour >= 18 || (local_hour >= 0 && local_hour < 5))
        return RECOGNITION_AUDIO_GREETING_EVENING;
    return RECOGNITION_AUDIO_NONE;
}
