#include <stdio.h>

#include "audio/madplayer.h"

int main(int argc, char** argv)
{
    if(argc > 2)
    {
        printf("usage: %s [xxx.mp3]\n", argv[0]);
        return 1;
    }

    const char* mp3_path = (2 == argc) ? argv[1] : "test.mp3";
    return Madplayer::Instance()->Play(mp3_path) ? 0 : 1;
}
