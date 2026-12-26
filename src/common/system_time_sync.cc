#include "common/system_time_sync.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/vfs.h>
#include <time.h>
#include <unistd.h>

namespace
{
const long kNfsSuperMagic = 0x6969;
const struct timespec kMinimumValidTime = {1704067200, 0};
const struct timespec kMaximumValidTime = {2147483647L, 0};
}

bool SystemTimeSync::ConfigureChinaTimeZone(std::string& error)
{
    if (setenv("TZ", "CST-8", 1) != 0)
    {
        error = std::string("failed to set timezone: ") + strerror(errno);
        return false;
    }
    tzset();
    error.clear();
    return true;
}

bool SystemTimeSync::SynchronizeFromNfs(const std::string& directory,
                                        std::string& error)
{
    if (directory.empty() || directory.size() > PATH_MAX - 40)
    {
        error = "invalid executable directory for time synchronization";
        return false;
    }

    struct statfs filesystem;
    if (statfs(directory.c_str(), &filesystem) != 0)
    {
        error = std::string("statfs failed: ") + strerror(errno);
        return false;
    }
    if (filesystem.f_type != kNfsSuperMagic)
    {
        error = "executable directory is not on an NFS filesystem";
        return false;
    }

    char path[PATH_MAX];
    snprintf(path, sizeof(path), "%s/.face_time_sync_XXXXXX",
             directory.c_str());
    int fd = mkstemp(path);
    if (fd < 0)
    {
        error = std::string("failed to create NFS time probe: ") +
                strerror(errno);
        return false;
    }

    const char marker = '\n';
    ssize_t written = write(fd, &marker, 1);
    if (written != 1)
    {
        error = std::string("failed to write NFS time probe: ") +
                strerror(errno);
        close(fd);
        unlink(path);
        return false;
    }
    fsync(fd);
    close(fd);

    struct stat attributes;
    int stat_result = stat(path, &attributes);
    int stat_error = errno;
    unlink(path);
    if (stat_result != 0)
    {
        error = std::string("failed to read NFS time probe: ") +
                strerror(stat_error);
        return false;
    }

    struct timespec server_time = attributes.st_mtim;
    if (server_time.tv_sec < kMinimumValidTime.tv_sec ||
        server_time.tv_sec >= kMaximumValidTime.tv_sec)
    {
        error = "NFS server time is outside the valid range";
        return false;
    }
    if (clock_settime(CLOCK_REALTIME, &server_time) != 0)
    {
        error = std::string("clock_settime failed: ") + strerror(errno);
        return false;
    }

    error.clear();
    return true;
}
