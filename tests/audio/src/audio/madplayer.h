#ifndef AUDIO_TEST_MADPLAYER_H
#define AUDIO_TEST_MADPLAYER_H

#include <string>

class Madplayer
{
public:
    /// @brief 获取全局唯一播放器实例
    /// @return 指向播放器实例的指针
    static Madplayer* Instance();

    /// @brief 通过 /usr/bin/madplay 阻塞播放 MP3 文件
    /// @param mp3_path MP3 文件路径
    /// @return 播放成功返回 true，失败返回 false
    bool Play(const char* mp3_path);

    /// @brief 通过 /usr/bin/madplay 阻塞播放 MP3 文件
    /// @param mp3_path MP3 文件路径
    /// @return 播放成功返回 true，失败返回 false
    bool Play(const std::string& mp3_path);

private:
    Madplayer();
    ~Madplayer();

    Madplayer(const Madplayer&) = delete;
    Madplayer& operator=(const Madplayer&) = delete;
};

#endif
