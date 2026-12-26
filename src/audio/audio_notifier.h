#ifndef LUCKFOX_RKNN_AUDIO_NOTIFIER_H
#define LUCKFOX_RKNN_AUDIO_NOTIFIER_H

#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>

class AudioNotifier
{
public:
    /// @brief 创建异步音频通知器并启动工作线程
    /// @return 无
    AudioNotifier();

    /// @brief 停止工作线程并销毁通知器
    /// @return 无
    ~AudioNotifier();

    /// @brief 禁止拷贝构造
    /// @param other 被禁用的源对象
    /// @return 无
    AudioNotifier(const AudioNotifier&) = delete;

    /// @brief 禁止拷贝赋值
    /// @param other 被禁用的源对象
    /// @return 当前对象引用
    AudioNotifier& operator=(const AudioNotifier&) = delete;

    /// @brief 提交异步音频播放任务，忙碌时忽略新请求
    /// @param path MP3 文件路径
    /// @return 无
    void Notify(const std::string& path);

    /// @brief 停止异步音频播放线程
    /// @return 无
    void Shutdown();

private:
    /// @brief 工作线程循环函数
    /// @return 无
    void Loop();

    std::mutex mutex_;
    std::condition_variable condition_;
    bool stop_;
    bool busy_;
    bool has_pending_;
    std::string pending_path_;
    std::thread worker_;
};

#endif
