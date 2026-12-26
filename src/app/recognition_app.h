#ifndef LUCKFOX_RKNN_RECOGNITION_APP_H
#define LUCKFOX_RKNN_RECOGNITION_APP_H

class RecognitionApp
{
public:
    /// @brief 运行人脸识别应用
    /// @param argc 命令行参数数量
    /// @param argv 命令行参数数组
    /// @return 程序退出码
    static int Run(int argc, char** argv);
};

#endif
