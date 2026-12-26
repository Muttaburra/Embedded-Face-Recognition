#ifndef LUCKFOX_RKNN_INTERRUPT_SIGNAL_H
#define LUCKFOX_RKNN_INTERRUPT_SIGNAL_H

#include <signal.h>

class InterruptSignal
{
public:
    /// @brief 安装中断信号处理器
    /// @return 无
    static void Install();

    /// @brief 判断是否收到退出信号
    /// @return 收到退出信号返回 true，否则返回 false
    static bool Requested();

    /// @brief 重置退出信号状态
    /// @return 无
    static void Reset();

private:
    /// @brief 信号处理回调
    /// @param signal_number 收到的信号编号
    /// @return 无
    static void Handle(int signal_number);
    static volatile sig_atomic_t requested_;
};

#endif
