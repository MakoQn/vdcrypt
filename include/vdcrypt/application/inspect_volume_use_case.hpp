#pragma once

#include "vdcrypt/application/use_case_requests.hpp"
#include "vdcrypt/domain/ports.hpp"

namespace vdcrypt::application
{

/**
 * @brief Реализует прикладной сценарий диагностики зашифрованного тома.
 */
class InspectVolumeUseCase final
{
  public:
    /**
     * @brief Связывает прикладной сценарий с портами диагностики и аудита.
     * @param volume_diagnostics Порт диагностики зашифрованного тома.
     * @param audit_logger Порт записи событий в журнал аудита.
     */
    InspectVolumeUseCase(domain::VolumeDiagnosticsPort &volume_diagnostics,
                         domain::AuditLoggerPort &audit_logger) noexcept;

    /**
     * @brief Проверяет наличие заголовка LUKS2.
     * @param container_path Путь к файлу-образу или loop-устройству.
     * @return Истина, если обнаружен заголовок LUKS2.
     * @throws domain::OperationException Если выполнить проверку не удалось.
     */
    [[nodiscard]] bool is_luks_container(const domain::ContainerPath &container_path) const;

    /**
     * @brief Получает метаданные зашифрованного тома.
     * @param container_path Путь к файлу-образу или loop-устройству.
     * @return Метаданные тома с параметрами шифрования и активными ключевыми слотами.
     * @throws domain::OperationException Если прочитать метаданные тома не удалось.
     */
    [[nodiscard]] domain::VolumeMetadata
    inspect_volume(const domain::ContainerPath &container_path) const;

    /**
     * @brief Проверяет фразу-пароль без активации зашифрованного тома.
     * @param container_path Путь к файлу-образу или loop-устройству.
     * @param passphrase Проверяемая фраза-пароль.
     * @return Истина, если фраза-пароль подходит для разблокировки тома.
     * @throws domain::OperationException Если выполнить проверку не удалось.
     */
    [[nodiscard]] bool verify_passphrase(const domain::ContainerPath &container_path,
                                         const domain::SecretBytes &passphrase) const;

    /**
     * @brief Формирует запись crypttab и содержимое службы systemd.
     *
     * Для файла-образа служба подготавливает loop-устройство.
     * Для подключённого loop-устройства служба ожидает появления тома
     * с указанным уникальным идентификатором.
     *
     * @param request Параметры системной интеграции контейнера.
     * @return Готовая конфигурация системной интеграции.
     * @throws domain::ValidationException Если параметры нельзя представить
     * в конфигурации crypttab или systemd.
     * @throws domain::OperationException Если прочитать метаданные тома
     * или определить абсолютный путь не удалось.
     */
    [[nodiscard]] SystemIntegrationConfig
    generate_system_integration(const CrypttabRequest &request) const;

  private:
    domain::VolumeDiagnosticsPort &volume_diagnostics_;
    domain::AuditLoggerPort &audit_logger_;
};

}