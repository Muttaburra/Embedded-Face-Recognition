#ifndef LUCKFOX_RKNN_APP_PATHS_H
#define LUCKFOX_RKNN_APP_PATHS_H

#include <cstddef>
#include <cstdint>
#include <string>

class AppPaths
{
public:
    /// @brief 获取当前可执行文件所在目录
    /// @return 可执行文件目录路径
    static std::string ExecutableDirectory();

    /// @brief 获取人脸数据库文件路径
    /// @return 数据库文件路径
    static std::string DatabasePath();

    /// @brief 查找模型文件
    /// @param filename 模型文件名
    /// @return 模型文件路径
    static std::string FindModel(const std::string& filename);

    /// @brief 查找音频文件
    /// @param filename 音频文件名
    /// @return 音频文件路径
    static std::string FindAudio(const std::string& filename);

    /// @brief 查找字体文件
    /// @param filename 字体文件名
    /// @return 字体文件路径
    static std::string FindFont(const std::string& filename);

    /// @brief 计算 MobileFaceNet 模型标识
    /// @param model_path 模型文件路径
    /// @return 基于模型内容生成的标识
    static std::string MobileFaceNetModelId(const std::string& model_path);

private:
    /// @brief 获取路径中的目录部分
    /// @param path 原始路径
    /// @return 目录路径
    static std::string DirectoryName(const std::string& path);

    /// @brief 判断文件是否可读
    /// @param path 文件路径
    /// @return 可读返回 true，否则返回 false
    static bool IsReadableFile(const std::string& path);

    /// @brief 在应用目录中查找文件
    /// @param directory 子目录名
    /// @param filename 文件名
    /// @return 找到的文件路径或默认候选路径
    static std::string FindInAppDirectories(
        const std::string& directory,
        const std::string& filename);

    /// @brief 计算 64 位 FNV-1a 哈希
    /// @param data 数据指针
    /// @param size 数据长度
    /// @return 64 位哈希值
    static uint64_t Fnv1a64(const uint8_t* data, size_t size);
};

#endif
