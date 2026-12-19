#pragma once

#include "vdcrypt/application/close_container_use_case.hpp"
#include "vdcrypt/presentation/cli_command_module.hpp"
#include "vdcrypt/presentation/container_command.hpp"

namespace vdcrypt::presentation
{

/**
 * @brief Реализует интерфейс командной строки для закрытия контейнера LUKS2.
 */
class CloseCliModule final : public CliCommandModule
{
  public:
    /**
     * @brief Связывает модуль с прикладным сценарием закрытия контейнера.
     * @param use_case Прикладной сценарий закрытия контейнера.
     * @param audit_logger Порт записи событий в журнал аудита.
     */
    CloseCliModule(application::CloseContainerUseCase &use_case,
                   domain::AuditLoggerPort &audit_logger) noexcept;

    /**
     * @brief Регистрирует команду закрытия контейнера.
     * @param application Приложение командной строки.
     * @throws CLI::Error Если зарегистрировать команду не удалось.
     */
    void register_commands(CLI::App &application) override;

  private:
    /**
     * @brief Закрывает маппер и освобождает связанное loop-устройство.
     * @param command Параметры команды закрытия контейнера.
     * @throws domain::ValidationException Если параметры контейнера недопустимы.
     * @throws domain::OperationException Если освободить ресурсы не удалось.
     */
    void close(const ContainerCommand &command);

    application::CloseContainerUseCase &use_case_;
    domain::AuditLoggerPort &audit_logger_;
};

}