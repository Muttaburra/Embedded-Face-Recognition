#include "audio/audio_notifier.h"

#include "audio/madplayer.h"

AudioNotifier::AudioNotifier()
    : stop_(false),
      busy_(false),
      has_pending_(false),
      worker_(&AudioNotifier::Loop, this)
{
}

AudioNotifier::~AudioNotifier()
{
    Shutdown();
}

void AudioNotifier::Notify(const std::string& path)
{
    if (path.empty())
        return;
    std::lock_guard<std::mutex> lock(mutex_);
    if (stop_ || busy_ || has_pending_)
        return;
    pending_path_ = path;
    has_pending_ = true;
    condition_.notify_one();
}

void AudioNotifier::Shutdown()
{
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stop_ = true;
        has_pending_ = false;
        condition_.notify_all();
    }
    if (worker_.joinable())
        worker_.join();
}

void AudioNotifier::Loop()
{
    while (true)
    {
        std::string path;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            condition_.wait(lock, [this] {
                return stop_ || has_pending_;
            });
            if (stop_)
                break;
            path = pending_path_;
            pending_path_.clear();
            has_pending_ = false;
            busy_ = true;
        }

        Madplayer::Instance()->Play(path.c_str());

        {
            std::lock_guard<std::mutex> lock(mutex_);
            busy_ = false;
        }
    }
}
