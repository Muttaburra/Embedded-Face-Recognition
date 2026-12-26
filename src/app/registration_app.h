#ifndef LUCKFOX_RKNN_REGISTRATION_APP_H
#define LUCKFOX_RKNN_REGISTRATION_APP_H

class RegistrationApp
{
public:
    /// @brief 运行人脸注册应用
    /// @param argc 命令行参数数量
    /// @param argv 命令行参数数组
    /// @return 程序退出码
    static int Run(int argc, char** argv);
};

#endif
