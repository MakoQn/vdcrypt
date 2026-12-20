#pragma once

#include "vdcrypt/domain/ports.hpp"
#include "vdcrypt/presentation/cli_command_module.hpp"

#include <memory>
#include <vector>

namespace vdcrypt::presentation
{

/**
 * @brief Управляет регистрацией команд и обработкой ошибок приложения.
 */
class CliRouter final
{
  public:
    /**
     * @brief Принимает во владение модули командной строки.
     * @param modules Набор модулей прикладных сценариев.
     * @param audit_logger Порт записи событий в журнал аудита.
     */
    CliRouter(std::vector<std::unique_ptr<CliCommandModule>> modules,
              domain::AuditLoggerPort &audit_logger) noexcept;

    /**
     * @brief Выполняет выбранную команду и преобразует исключения в коды завершения.
     * @param argument_count Количество аргументов командной строки.
     * @param argument_values Массив аргументов командной строки.
     * @return Код завершения выбранной команды или обработки ошибки.
     */
    [[nodiscard]] int run(int argument_count, char **argument_values);

  private:
    /**
     * @brief Регистрирует модули и разбирает аргументы командной строки.
     * @param argument_count Количество аргументов командной строки.
     * @param argument_values Массив аргументов командной строки.
     * @return Нулевой код при успехе либо код завершения библиотеки CLI11.
     * @throws CliExitException При отрицательном результате проверки.
     * @throws domain::DomainException Если прикладной сценарий завершился ошибкой.
     * @throws std::exception Если произошла непредвиденная ошибка.
     */
    [[nodiscard]] int parse(int argument_count, char **argument_values);

    std::vector<std::unique_ptr<CliCommandModule>> modules_;
    domain::AuditLoggerPort &audit_logger_;
};

}