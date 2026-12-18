#pragma once

#include "vdcrypt/domain/ports.hpp"

#include <filesystem>
#include <string>

namespace vdcrypt::application
{

/**
 * @brief Реализует прикладной сценарий резервного копирования заголовка LUKS2.
 */
class HeaderBackupUseCase final
{
  public:
    /**
     * @brief Связывает прикладной сценарий с портами резервного копирования и аудита.
     * @param header_backup Порт сохранения и восстановления заголовка LUKS2.
     * @param audit_logger Порт записи событий в журнал аудита.
     */
    HeaderBackupUseCase(domain::HeaderBackupPort &header_backup,
                        domain::AuditLoggerPort &audit_logger) noexcept;

    /**
     * @brief Создаёт резервную копию заголовка LUKS2.
     * @param container_path Путь к исходному зашифрованному контейнеру.
     * @param backup_path Путь к создаваемой резервной копии заголовка LUKS2.
     * @return Предупреждение о риске безвозвратной потери данных при повреждении заголовка.
     * @throws domain::OperationException Если создать резервную копию не удалось.
     */
    [[nodiscard]] std::string backup_header(const domain::ContainerPath &container_path,
                                            const std::filesystem::path &backup_path);

    /**
     * @brief Восстанавливает заголовок LUKS2 из резервной копии.
     * @param container_path Путь к восстанавливаемому зашифрованному контейнеру.
     * @param backup_path Путь к резервной копии заголовка LUKS2.
     * @return Сообщение о восстановлении заголовка и замене области ключевых слотов.
     * @throws domain::OperationException Если восстановить заголовок не удалось.
     */
    [[nodiscard]] std::string restore_header(const domain::ContainerPath &container_path,
                                             const std::filesystem::path &backup_path);

  private:
    domain::HeaderBackupPort &header_backup_;
    domain::AuditLoggerPort &audit_logger_;
};

}