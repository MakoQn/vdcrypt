#pragma once

#include <exception>

namespace CLI
{
class App;
}

namespace vdcrypt::presentation
{

/**
 * @brief Определяет интерфейс регистрации команд прикладного сценария.
 */
class CliCommandModule
{
  public:
    /**
     * @brief Обеспечивает корректное уничтожение реализации модуля команд.
     */
    virtual ~CliCommandModule() = default;

    /**
     * @brief Регистрирует команды и обработчики прикладного сценария.
     * @param application Приложение командной строки.
     * @throws CLI::Error Если зарегистрировать команды не удалось.
     */
    virtual void register_commands(CLI::App &application) = 0;
};

/**
 * @brief Обозначает штатный отрицательный результат диагностической проверки.
 */
class CliExitException final : public std::exception
{
  public:
    /**
     * @brief Возвращает код завершения отрицательной проверки.
     * @return Код завершения 1.
     */
    [[nodiscard]] int exit_code() const noexcept;
};

}