#pragma once

#include "vdcrypt/application/manage_key_slots_use_case.hpp"
#include "vdcrypt/presentation/cli_command_module.hpp"
#include "vdcrypt/presentation/container_command.hpp"

#include <cstddef>

namespace vdcrypt::presentation
{

/**
 * @brief Реализует интерфейс командной строки для управления ключевыми слотами.
 */
class KeyCliModule final : public CliCommandModule
{
  public:
    /**
     * @brief Связывает модуль с прикладным сценарием управления ключевыми слотами.
     * @param use_case Прикладной сценарий управления ключевыми слотами.
     * @param secret_provider Поставщик секретных данных.
     * @param audit_logger Порт записи событий в журнал аудита.
     */
    KeyCliModule(application::ManageKeySlotsUseCase &use_case,
                 domain::SecretProviderPort &secret_provider,
                 domain::AuditLoggerPort &audit_logger) noexcept;

    /**
     * @brief Регистрирует команды добавления, изменения и удаления ключевых слотов.
     * @param application Приложение командной строки.
     * @throws CLI::Error Если зарегистрировать команды не удалось.
     */
    void register_commands(CLI::App &application) override;

  private:
    /**
     * @brief Добавляет ключевой слот с новой фразой-паролем или ключевым файлом.
     * @param command Параметры команды добавления ключевого слота.
     * @return Номер созданного ключевого слота.
     * @throws domain::ValidationException Если секретные данные недопустимы.
     * @throws domain::OperationException Если добавить ключевой слот не удалось.
     */
    [[nodiscard]] std::size_t add_slot(const ContainerCommand &command);

    /**
     * @brief Заменяет действующую фразу-пароль новой.
     * @param command Параметры команды изменения фразы-пароля.
     * @throws domain::ValidationException Если фраза-пароль недопустима.
     * @throws domain::OperationException Если изменить фразу-пароль не удалось.
     */
    void change_passphrase(const ContainerCommand &command);

    /**
     * @brief Удаляет указанный ключевой слот.
     * @param command Параметры команды удаления ключевого слота.
     * @throws CLI::ValidationError Если номер ключевого слота некорректен.
     * @throws domain::OperationException Если удалить ключевой слот не удалось.
     */
    void remove(const ContainerCommand &command);

    application::ManageKeySlotsUseCase &use_case_;
    domain::SecretProviderPort &secret_provider_;
    domain::AuditLoggerPort &audit_logger_;
};

}