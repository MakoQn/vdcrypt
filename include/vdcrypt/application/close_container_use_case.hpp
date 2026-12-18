#pragma once

#include "vdcrypt/domain/ports.hpp"

#include <filesystem>
#include <optional>

namespace vdcrypt::application
{

/**
 * @brief Реализует прикладной сценарий закрытия зашифрованного контейнера.
 */
class CloseContainerUseCase final
{
  public:
    /**
     * @brief Связывает прикладной сценарий с портами закрытия контейнера.
     * @param file_system Порт операций с файловыми системами.
     * @param volume_backend Порт деактивации зашифрованного тома.
     * @param loop_device Порт управления loop-устройствами.
     */
    CloseContainerUseCase(domain::FileSystemPort &file_system,
                          domain::VolumeBackendPort &volume_backend,
                          domain::LoopDevicePort &loop_device) noexcept;

    /**
     * @brief Размонтирует файловую систему и освобождает ресурсы контейнера.
     * @param container_path Путь к файлу-образу или loop-устройству.
     * @param mapper_name Имя целевого устройства device-mapper.
     * @param mount_point Необязательный путь к точке монтирования.
     * @throws domain::OperationException Если размонтирование, деактивация маппера,
     * поиск или отключение loop-устройства завершились ошибкой.
     */
    void execute(const domain::ContainerPath &container_path, const domain::MapperName &mapper_name,
                 const std::optional<std::filesystem::path> &mount_point);

  private:
    domain::FileSystemPort &file_system_;
    domain::VolumeBackendPort &volume_backend_;
    domain::LoopDevicePort &loop_device_;
};

}