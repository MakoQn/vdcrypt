#pragma once

#include "vdcrypt/application/inspect_volume_use_case.hpp"
#include "vdcrypt/presentation/cli_command_module.hpp"
#include "vdcrypt/presentation/container_command.hpp"

namespace vdcrypt::presentation
{

/**
 * @brief Реализует интерфейс диагностики тома LUKS2 и системной интеграции.
 */
class DiagnosticsCliModule final : public CliCommandModule
{
  public:
    /**
     * @brief Связывает модуль с прикладным сценарием диагностики тома.
     * @param use_case Прикладной сценарий диагностики тома.
     * @param secret_provider Поставщик секретных данных.
     * @param audit_logger Порт записи событий в журнал аудита.
     */
    DiagnosticsCliModule(application::InspectVolumeUseCase &use_case,
                         domain::SecretProviderPort &secret_provider,
                         domain::AuditLoggerPort &audit_logger) noexcept;

    /**
     * @brief Регистрирует команды диагностики и формирования системной конфигурации.
     * @param application Приложение командной строки.
     * @throws CLI::Error Если зарегистрировать команды не удалось.
     */
    void register_commands(CLI::App &application) override;

  private:
    /**
     * @brief Проверяет наличие заголовка LUKS2.
     * @param command Параметры диагностической команды.
     * @throws CliExitException Если заголовок LUKS2 не обнаружен.
     * @throws domain::OperationException Если выполнить проверку не удалось.
     */
    void detect(const ContainerCommand &command);

    /**
     * @brief Выводит параметры тома и номера активных ключевых слотов.
     * @param command Параметры команды получения метаданных.
     * @throws domain::OperationException Если прочитать метаданные не удалось.
     */
    void inspect(const ContainerCommand &command);

    /**
     * @brief Проверяет фразу-пароль без активации маппера.
     * @param command Параметры команды проверки фразы-пароля.
     * @throws CliExitException Если фраза-пароль отклонена.
     * @throws domain::OperationException Если выполнить проверку не удалось.
     */
    void verify(const ContainerCommand &command);

    /**
     * @brief Формирует запись таблицы crypttab и файл службы systemd.
     * @param command Параметры команды системной интеграции.
     * @throws domain::ValidationException Если параметры конфигурации недопустимы.
     * @throws domain::OperationException Если получить метаданные не удалось.
     * @throws std::runtime_error Если записать файл службы не удалось.
     */
    void generate(const ContainerCommand &command);

    application::InspectVolumeUseCase &use_case_;
    domain::SecretProviderPort &secret_provider_;
    domain::AuditLoggerPort &audit_logger_;
};

}