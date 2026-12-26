

#include <stdio.h>
#include <unistd.h>
#include <getopt.h>

#include "ledctl.h"


int main(int argc, char **argv)
{

    if( argc < 2 )
    {
print_usage:
       printf("<usage> : %s [--on / --off]\n", argv[0]);
        return 0;
    }

    while (1) 
    {
        static const int offset = 1000;
        static struct option long_options[] = 
        {
            // 数值 + 1000 为了避免返回值和 0 值冲突
            {"on",      no_argument,    0,  offset + CLed::LED_ON },
            {"off",     no_argument,    0,  offset + CLed::LED_OFF},
            {0,         0,              0,  0 }
        };

        int ret = getopt_long(argc, argv, "", long_options, NULL);
        if (ret == -1)
        {
            break;
        }

        if (ret == '?')
        {
            goto print_usage;
        }
        CLed::instance()->SetState( static_cast<CLed::E_LedState>(ret - offset));
    }

    return 0;
}