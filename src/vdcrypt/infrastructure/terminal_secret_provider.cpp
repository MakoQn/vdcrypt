#include "vdcrypt/infrastructure/terminal_secret_provider.hpp"

#include "vdcrypt/infrastructure/secure_buffer.hpp"
#include "vdcrypt/infrastructure/signal_handler.hpp"

#include <cerrno>
#include <cstdio>
#include <sys/stat.h>
#include <termios.h>
#include <unistd.h>

namespace vdcrypt::infrastructure
{

namespace
{

[[nodiscard]] bool apply_settings(const termios &settings) noexcept
{
    int result;
    do
    {
        result = ::tcsetattr(STDIN_FILENO, TCSANOW, &settings);
    } while (result == -1 && errno == EINTR);

    return result == 0;
}

class TerminalSettingsGuard final
{
  public:
    TerminalSettingsGuard()
    {
        if (::tcgetattr(STDIN_FILENO, &original_settings_) != 0)
        {
            throw domain::OperationException("Не удалось получить настройки терминала");
        }
    }

    ~TerminalSettingsGuard() noexcept
    {
        static_cast<void>(apply_settings(original_settings_));
        std::fputc('\n', stderr);
        std::fflush(stderr);
    }

    TerminalSettingsGuard(const TerminalSettingsGuard &) = delete;
    TerminalSettingsGuard &operator=(const TerminalSettingsGuard &) = delete;

    void disable_echo() const
    {
        constexpr tcflag_t echo_flags = ECHO | ECHONL;
        auto settings = original_settings_;
        settings.c_lflag &= ~echo_flags;

        if (!apply_settings(settings) || ::tcgetattr(STDIN_FILENO, &settings) != 0 ||
            (settings.c_lflag & echo_flags) != 0)
        {
            throw domain::OperationException("Не удалось отключить эхо терминала");
        }
    }

  private:
    termios original_settings_{};
};

[[nodiscard]] bool read_byte(std::byte &value)
{
    while (true)
    {
        SignalHandler::throw_if_interrupted();

        const auto count = ::read(STDIN_FILENO, &value, sizeof(value));
        const int error_number = errno;

        SignalHandler::throw_if_interrupted();

        if (count >= 0)
        {
            return count != 0;
        }

        if (error_number != EINTR)
        {
            throw domain::OperationException("Не удалось прочитать фразу-пароль");
        }
    }
}

[[nodiscard]] domain::SecretBytes read_line()
{
    SecureBuffer passphrase;
    while (true)
    {
        auto &value = passphrase.append_byte(std::byte{'\n'});
        if (!read_byte(value) || value == std::byte{'\n'})
        {
            break;
        }
    }

    SignalHandler::throw_if_interrupted();

    passphrase.trim_line_endings();
    return passphrase.into_secret_bytes();
}

}

domain::SecretBytes TerminalSecretProvider::read_passphrase(std::string_view prompt)
{
    SignalHandler::throw_if_interrupted();

    if (::isatty(STDIN_FILENO) != 1)
    {
        return read_line();
    }

    const TerminalSettingsGuard terminal;
    terminal.disable_echo();

    if (!prompt.empty() && std::fwrite(prompt.data(), 1, prompt.size(), stderr) != prompt.size())
    {
        throw domain::OperationException("Не удалось вывести приглашение к вводу");
    }

    if (std::fflush(stderr) != 0)
    {
        throw domain::OperationException("Не удалось сбросить буфер вывода");
    }

    return read_line();
}

void TerminalSecretProvider::validate_key_file_permissions(
    const domain::KeyFilePath &key_file) const
{
    struct stat status{};
    if (::stat(key_file.value().c_str(), &status) != 0)
    {
        throw domain::OperationException("Не удалось получить сведения о ключевом файле");
    }

    if (!S_ISREG(status.st_mode))
    {
        throw domain::ValidationException("Ключевой файл должен быть обычным файлом");
    }

    constexpr mode_t forbidden_permissions = S_IXUSR | S_ISUID | S_ISGID | S_ISVTX;
    if ((status.st_mode & 0077) != 0 || (status.st_mode & forbidden_permissions) != 0)
    {
        throw domain::ValidationException("Права на ключевой файл шире 0600");
    }

    const auto effective_user_identifier = ::geteuid();
    if (effective_user_identifier != 0 && status.st_uid != effective_user_identifier)
    {
        throw domain::ValidationException("Ключевой файл принадлежит другому пользователю");
    }
}

}