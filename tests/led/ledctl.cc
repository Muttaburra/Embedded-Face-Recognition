

#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>

#include <iostream>
#include <thread>

#include "ledctl.h"


static std::mutex g_mutex;


static bool write_sysfile(const char *path, const char *data)
{
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        int fd = open(path, O_WRONLY);
        if(-1 == fd)
        {
            perror("open");
            return false;
        }
        ssize_t writelen = write(fd, data, strlen(data));
        if(-1 == writelen)
        {
            perror("write");
            return false;
        }
        close(fd);
        return true;
    }
}



CLed::CLed()
{
    // Led触发方式设置为 none
    write_sysfile(DEV_LED_TRIGGER, "none\n");
}


bool CLed::SetState(enum E_LedState state)
{
    // 对 brightness 文件写高点电平数据即可
    switch (state)
    {
        case LED_ON  : 
        {
            return write_sysfile(DEV_LED_BRIGHTNESS, "1\n");
        }
        case LED_OFF : 
        {
            return write_sysfile(DEV_LED_BRIGHTNESS, "0\n");
        }
        default:
        {
            std::cout << "Invalid ledctl arguments." << std::endl;
            return false;
        }
    }
}
