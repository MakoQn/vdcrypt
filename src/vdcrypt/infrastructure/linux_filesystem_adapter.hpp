#pragma once

#include "vdcrypt/domain/ports.hpp"

#include <filesystem>

namespace vdcrypt::infrastructure
{

/**
 * @brief Выполняет операции с файлами-образами и файловыми системами Linux.
 */
class LinuxFileSystemAdapter final : public domain::FileSystemPort
{
  public:
    /**
     * @brief Создаёт файл-образ и резервирует для него дисковое пространство.
     * @param configuration Конфигурация создаваемого контейнера.
     * @throws domain::OperationException Если создать файл или выделить место не удалось.
     */
    void create_image_file(const domain::ContainerConfiguration &configuration) override;

    /**
     * @brief Выполняет попытку удаления файла-образа при откате операции.
     * @param image_path Путь к удаляемому файлу-образу.
     */
    void remove_image_file(const domain::ContainerPath &image_path) noexcept override;

    /**
     * @brief Создаёт файловую систему ext4 на активном устройстве device-mapper.
     * @param mapper_name Имя целевого устройства device-mapper.
     * @throws domain::OperationException Если создать файловую систему не удалось.
     */
    void format_ext4(const domain::MapperName &mapper_name) override;

    /**
     * @brief Монтирует файловую систему ext4 в существующий каталог.
     * @param mapper_name Имя целевого устройства device-mapper.
     * @param mount_point Путь к точке монтирования.
     * @throws domain::OperationException Если смонтировать файловую систему не удалось.
     */
    void mount_mapper(const domain::MapperName &mapper_name,
                      const std::filesystem::path &mount_point) override;

    /**
     * @brief Размонтирует файловую систему в указанной точке монтирования.
     * @param mount_point Путь к точке монтирования.
     * @throws domain::OperationException Если размонтировать файловую систему не удалось.
     */
    void unmount_path(const std::filesystem::path &mount_point) override;
};

}
