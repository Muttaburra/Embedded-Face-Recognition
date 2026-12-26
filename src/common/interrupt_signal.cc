#include "common/interrupt_signal.h"

#include <string.h>

volatile sig_atomic_t InterruptSignal::requested_ = 0;

void InterruptSignal::Handle(int)
{
    requested_ = 1;
}

void InterruptSignal::Install()
{
    struct sigaction action;
    memset(&action, 0, sizeof(action));
    action.sa_handler = &InterruptSignal::Handle;
    sigemptyset(&action.sa_mask);
    sigaction(SIGINT, &action, NULL);
    sigaction(SIGTERM, &action, NULL);
    signal(SIGPIPE, SIG_IGN);
}

bool InterruptSignal::Requested()
{
    return requested_ != 0;
}

void InterruptSignal::Reset()
{
    requested_ = 0;
}
