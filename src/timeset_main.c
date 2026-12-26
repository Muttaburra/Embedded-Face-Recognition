#define _XOPEN_SOURCE 700

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/// @brief 打印命令行用法
/// @param program_name 当前程序名称
/// @return 无
static void print_usage(const char* program_name);

/// @brief 解析指定格式的本地时间
/// @param text 时间字符串
/// @param local_time 输出的时间结构
/// @return 解析成功返回 1，失败返回 0
static int32_t parse_local_time(const char* text, struct tm* local_time);

/// @brief 设置开发板系统时间
/// @param text 时间字符串
/// @return 设置成功返回 0，失败返回 1
static int32_t set_system_time(const char* text);

/// @brief 设置开发板系统时间程序入口
/// @param argc 命令行参数数量
/// @param argv 命令行参数数组
/// @return 设置成功返回 0，失败返回 1
int main(int argc, char** argv)
{
    if(2 != argc)
    {
        print_usage(argv[0]);
        return 1;
    }

    return set_system_time(argv[1]);
}

static void print_usage(const char* program_name)
{
    printf("usage: %s \"YYYY/MM/DD-HH:MM:SS\"\n", program_name);
}

static int32_t parse_local_time(const char* text, struct tm* local_time)
{
    memset(local_time, 0, sizeof(*local_time));
    char* end = strptime(text, "%Y/%m/%d-%H:%M:%S", local_time);
    if(NULL == end || '\0' != *end)
    {
        return 0;
    }

    const int32_t year = local_time->tm_year + 1900;
    if(year < 1970 || year > 2099)
    {
        return 0;
    }

    local_time->tm_isdst = -1;
    return 1;
}

static int32_t set_system_time(const char* text)
{
    struct tm local_time;
    if(!parse_local_time(text, &local_time))
    {
        fprintf(stderr, "invalid time: %s\n", text);
        return 1;
    }

    if(0 != setenv("TZ", "CST-8", 1))
    {
        fprintf(stderr, "set timezone failed: %s\n", strerror(errno));
        return 1;
    }
    tzset();

    const struct tm expected = local_time;
    const time_t timestamp = mktime(&local_time);
    if((time_t)-1 == timestamp)
    {
        fprintf(stderr, "time conversion failed: %s\n", text);
        return 1;
    }

    struct tm verified;
    if(NULL == localtime_r(&timestamp, &verified) ||
       expected.tm_year != verified.tm_year ||
       expected.tm_mon != verified.tm_mon ||
       expected.tm_mday != verified.tm_mday ||
       expected.tm_hour != verified.tm_hour ||
       expected.tm_min != verified.tm_min ||
       expected.tm_sec != verified.tm_sec)
    {
        fprintf(stderr, "invalid calendar time: %s\n", text);
        return 1;
    }

    const struct timespec system_time = {timestamp, 0};
    if(0 != clock_settime(CLOCK_REALTIME, &system_time))
    {
        fprintf(stderr, "clock_settime failed: %s\n", strerror(errno));
        return 1;
    }

    printf("System time set to: %s\n", text);
    return 0;
}
