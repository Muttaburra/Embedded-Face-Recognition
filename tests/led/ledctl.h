#ifndef ICN_LEDCTL_H
#define ICN_LEDCTL_H


#include <mutex>


#define DEV_LED_TRIGGER     "/sys/class/leds/work/trigger"
#define DEV_LED_BRIGHTNESS  "/sys/class/leds/work/brightness"


class CLed
{

public:
    enum E_LedState
    {
        LED_ON = 0,
        LED_OFF,
        LED_StateCounts,
    };

private:
    CLed();
    CLed(const CLed &obj) = delete;
    CLed(CLed &&obj) = delete;
    CLed & operator=(const CLed &obj) = delete;
    CLed & operator=(CLed &&obj) = delete;
    ~CLed() = default;


public:
    /// @brief 单例接口
    /// @return 
    static CLed *instance()
    {
        static CLed obj;
        return &obj;
    }

    /// @brief 设置状态
    /// @param on 
    /// @return 
    bool SetState(enum E_LedState state);


private:
    // std::mutex m_mutex;

};



#endif /* ICN_LEDCTL_H */
