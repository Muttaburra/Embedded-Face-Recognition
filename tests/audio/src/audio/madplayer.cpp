#include "audio/madplayer.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

Madplayer* Madplayer::Instance()
{
    static Madplayer instance;
    return &instance;
}

Madplayer::Madplayer()
{
}

Madplayer::~Madplayer()
{
}

bool Madplayer::Play(const char* mp3_path)
{
    if(nullptr == mp3_path || '\0' == mp3_path[0])
    {
        fprintf(stderr, "empty MP3 path\n");
        return false;
    }

    return Play(std::string(mp3_path));
}

bool Madplayer::Play(const std::string& mp3_path)
{
    if(0 != access(mp3_path.c_str(), R_OK))
    {
        fprintf(stderr, "MP3 file is not readable: %s\n", mp3_path.c_str());
        return false;
    }

    const pid_t pid = fork();
    if(pid < 0)
    {
        fprintf(stderr, "fork failed: %s\n", strerror(errno));
        return false;
    }

    if(0 == pid)
    {
        execl("/usr/bin/madplay", "madplay", mp3_path.c_str(), (char*)NULL);
        fprintf(stderr, "failed to start /usr/bin/madplay: %s\n", strerror(errno));
        _exit(127);
    }

    int status = 0;
    pid_t result = 0;
    do
    {
        result = waitpid(pid, &status, 0);
    } 
    while(result < 0 && EINTR == errno);

    if(result < 0)
    {
        fprintf(stderr, "waitpid failed: %s\n", strerror(errno));
        return false;
    }

    if(!WIFEXITED(status) || 0 != WEXITSTATUS(status))
    {
        fprintf(stderr, "madplay failed for: %s\n", mp3_path.c_str());
        return false;
    }

    return true;
}
