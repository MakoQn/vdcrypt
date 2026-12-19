#pragma once

#include "vdcrypt/application/header_backup_use_case.hpp"
#include "vdcrypt/presentation/cli_command_module.hpp"
#include "vdcrypt/presentation/container_command.hpp"

namespace vdcrypt::presentation
{

/**
 * @brief Реализует интерфейс резервного копирования и восстановления заголовка LUKS2.
 */
class HeaderCliModule final : public CliCommandModule
{
  public:
    /**
     * @brief Связывает модуль с прикладным сценарием работы с заголовком LUKS2.
     * @param use_case Прикладной сценарий резервного копирования заголовка LUKS2.
     * @param audit_logger Порт записи событий в журнал аудита.
     */
    HeaderCliModule(application::HeaderBackupUseCase &use_case,
                    domain::AuditLoggerPort &audit_logger) noexcept;

    /**
     * @brief Регистрирует команды резервного копирования и восстановления заголовка.
     * @param application Приложение командной строки.
     * @throws CLI::Error Если зарегистрировать команды не удалось.
     */
    void register_commands(CLI::App &application) override;

  private:
    /**
     * @brief Создаёт резервную копию заголовка LUKS2 и выводит предупреждение.
     * @param command Параметры команды резервного копирования.
     * @throws domain::OperationException Если создать резервную копию не удалось.
     */
    void save_header(const ContainerCommand &command);

    /**
     * @brief Восстанавливает заголовок LUKS2 и выводит результат операции.
     * @param command Параметры команды восстановления заголовка.
     * @throws domain::OperationException Если восстановить заголовок не удалось.
     */
    void restore_header(const ContainerCommand &command);

    application::HeaderBackupUseCase &use_case_;
    domain::AuditLoggerPort &audit_logger_;
};

}