#pragma once

#include "vdcrypt/application/open_container_use_case.hpp"
#include "vdcrypt/presentation/cli_command_module.hpp"
#include "vdcrypt/presentation/container_command.hpp"

namespace vdcrypt::presentation
{

/**
 * @brief Реализует интерфейс командной строки для открытия контейнера LUKS2.
 */
class OpenCliModule final : public CliCommandModule
{
  public:
    /**
     * @brief Связывает модуль с прикладным сценарием открытия контейнера.
     * @param use_case Прикладной сценарий открытия контейнера.
     * @param secret_provider Поставщик секретных данных.
     * @param audit_logger Порт записи событий в журнал аудита.
     */
    OpenCliModule(application::OpenContainerUseCase &use_case,
                  domain::SecretProviderPort &secret_provider,
                  domain::AuditLoggerPort &audit_logger) noexcept;

    /**
     * @brief Регистрирует команду открытия и параметры монтирования контейнера.
     * @param application Приложение командной строки.
     * @throws CLI::Error Если зарегистрировать команду не удалось.
     */
    void register_commands(CLI::App &application) override;

  private:
    /**
     * @brief Открывает контейнер с помощью фразы-пароля или ключевого файла.
     * @param command Параметры команды открытия контейнера.
     * @throws domain::ValidationException Если параметры или права доступа недопустимы.
     * @throws domain::OperationException Если открыть контейнер не удалось.
     */
    void open(const ContainerCommand &command);

    application::OpenContainerUseCase &use_case_;
    domain::SecretProviderPort &secret_provider_;
    domain::AuditLoggerPort &audit_logger_;
};

}