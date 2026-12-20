#pragma once

#include "vdcrypt/application/create_container_use_case.hpp"
#include "vdcrypt/presentation/cli_command_module.hpp"
#include "vdcrypt/presentation/container_command.hpp"

namespace vdcrypt::presentation
{

/**
 * @brief Реализует интерфейс командной строки для создания контейнера LUKS2.
 */
class CreateCliModule final : public CliCommandModule
{
  public:
    /**
     * @brief Связывает модуль с прикладным сценарием создания контейнера.
     * @param use_case Прикладной сценарий создания контейнера.
     * @param secret_provider Поставщик секретных данных.
     * @param audit_logger Порт записи событий в журнал аудита.
     */
    CreateCliModule(application::CreateContainerUseCase &use_case,
                    domain::SecretProviderPort &secret_provider,
                    domain::AuditLoggerPort &audit_logger) noexcept;

    /**
     * @brief Регистрирует команду создания контейнера и параметры форматирования.
     * @param application Приложение командной строки.
     * @throws CLI::Error Если зарегистрировать команду не удалось.
     */
    void register_commands(CLI::App &application) override;

  private:
    /**
     * @brief Создаёт контейнер с указанными параметрами и первоначальной фразой-паролем.
     * @param command Параметры команды создания контейнера.
     * @throws CLI::ParseError Если передано некорректное значение параметра.
     * @throws domain::ValidationException Если параметры контейнера недопустимы.
     * @throws domain::OperationException Если создать контейнер не удалось.
     */
    void create(const ContainerCommand &command);

    application::CreateContainerUseCase &use_case_;
    domain::SecretProviderPort &secret_provider_;
    domain::AuditLoggerPort &audit_logger_;
};

}