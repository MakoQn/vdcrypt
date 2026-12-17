#pragma once

#include "vdcrypt/domain/ports.hpp"

#include <filesystem>

namespace vdcrypt::infrastructure
{

/**
 * @brief Выполняет резервное копирование и восстановление заголовков LUKS2.
 */
class LibcryptsetupHeaderAdapter final : public domain::HeaderBackupPort
{
  public:
    /**
     * @brief Создаёт и проверяет резервную копию заголовка LUKS2.
     * @param container_path Путь к исходному файлу-образу или loop-устройству.
     * @param backup_path Путь к создаваемой резервной копии заголовка LUKS2.
     * @throws domain::OperationException Если файл существует или создать и проверить копию
     * не удалось.
     */
    void backup_header(const domain::ContainerPath &container_path,
                       const std::filesystem::path &backup_path) override;

    /**
     * @brief Проверяет резервную копию заголовка LUKS2 и восстанавливает заголовок тома.
     * @param container_path Путь к восстанавливаемому файлу-образу или loop-устройству.
     * @param backup_path Путь к резервной копии заголовка LUKS2.
     * @throws domain::OperationException Если проверить копию или восстановить заголовок не
     * удалось.
     */
    void restore_header(const domain::ContainerPath &container_path,
                        const std::filesystem::path &backup_path) override;
};

}