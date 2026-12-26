#ifndef LUCKFOX_RKNN_MADPLAYER_H
#define LUCKFOX_RKNN_MADPLAYER_H

#include <string>

class Madplayer
{
public:
    /// @brief 获取全局唯一播放器实例
    /// @return 播放器实例指针
    static Madplayer* Instance();

    // Blocking playback through /usr/bin/madplay.
    /// @brief 阻塞播放指定 MP3 文件
    /// @param mp3_path MP3 文件路径
    /// @return 播放成功返回 true，失败返回 false
    bool Play(const char* mp3_path);

    /// @brief 阻塞播放指定 MP3 文件
    /// @param mp3_path MP3 文件路径
    /// @return 播放成功返回 true，失败返回 false
    bool Play(const std::string& mp3_path);

private:
    /// @brief 构造单例播放器
    /// @return 无
    Madplayer();

    /// @brief 销毁单例播放器
    /// @return 无
    ~Madplayer();

    /// @brief 禁止拷贝构造
    /// @param other 被禁用的源对象
    /// @return 无
    Madplayer(const Madplayer&) = delete;

    /// @brief 禁止拷贝赋值
    /// @param other 被禁用的源对象
    /// @return 当前对象引用
    Madplayer& operator=(const Madplayer&) = delete;
};

#endif
