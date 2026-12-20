#include "vdcrypt/infrastructure/signal_handler.hpp"

#include "vdcrypt/domain/exceptions.hpp"

#include <csignal>
#include <cstdlib>

namespace vdcrypt::infrastructure
{

namespace
{

volatile std::sig_atomic_t interrupted = 0;

void record_interruption(int) noexcept
{
    interrupted = 1;
}

}

SignalHandler::SignalHandler() : previous_action_{}
{
    struct sigaction action{};
    action.sa_handler = record_interruption;
    action.sa_flags = 0;

    interrupted = 0;

    if (::sigemptyset(&action.sa_mask) != 0 || ::sigaction(SIGINT, &action, &previous_action_) != 0)
    {
        throw domain::OperationException("Не удалось установить обработчик сигнала SIGINT");
    }
}

SignalHandler::~SignalHandler() noexcept
{
    static_cast<void>(::sigaction(SIGINT, &previous_action_, nullptr));
}

bool SignalHandler::is_interrupted() noexcept
{
    return interrupted != 0;
}

void SignalHandler::throw_if_interrupted()
{
    if (is_interrupted())
    {
        throw domain::OperationException("Операция прервана сигналом SIGINT");
    }
}

void SignalHandler::reraise_if_interrupted() noexcept
{
    if (!is_interrupted())
    {
        return;
    }

    struct sigaction action{};
    action.sa_handler = SIG_DFL;
    action.sa_flags = 0;

    if (::sigemptyset(&action.sa_mask) == 0 && ::sigaction(SIGINT, &action, nullptr) == 0)
    {
        static_cast<void>(std::raise(SIGINT));
    }

    std::_Exit(128 + SIGINT);
}

}