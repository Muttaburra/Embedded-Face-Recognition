#ifndef LUCKFOX_RKNN_SYSTEM_TIME_SYNC_H
#define LUCKFOX_RKNN_SYSTEM_TIME_SYNC_H

#include <string>

class SystemTimeSync
{
public:
    /// @brief 配置中国时区
    /// @param error 失败时写入错误信息
    /// @return 配置成功返回 true，失败返回 false
    static bool ConfigureChinaTimeZone(std::string& error);

    /// @brief 从 NFS 目录同步系统时间
    /// @param directory NFS 目录路径
    /// @param error 失败时写入错误信息
    /// @return 同步成功返回 true，失败返回 false
    static bool SynchronizeFromNfs(const std::string& directory,
                                   std::string& error);
};

#endif
