#include "app/registration_app.h"

/// @brief 人脸注册程序入口
/// @param argc 命令行参数数量
/// @param argv 命令行参数数组
/// @return 程序退出码
int main(int argc, char** argv)
{
    return RegistrationApp::Run(argc, argv);
}
