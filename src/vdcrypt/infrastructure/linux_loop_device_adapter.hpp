#pragma once

#include "vdcrypt/domain/ports.hpp"

#include <optional>

namespace vdcrypt::infrastructure
{

/**
 * @brief Управляет подключением файлов-образов к loop-устройствам Linux.
 */
class LinuxLoopDeviceAdapter final : public domain::LoopDevicePort
{
  public:
    /**
     * @brief Подключает существующий файл-образ к свободному loop-устройству.
     * @param image_path Путь к файлу-образу.
     * @return Путь к подключённому loop-устройству.
     * @throws domain::OperationException Если подключить файл-образ не удалось.
     */
    [[nodiscard]] domain::ContainerPath
    attach_image(const domain::ContainerPath &image_path) override;

    /**
     * @brief Отключает loop-устройство от файла-образа.
     * @param loop_path Путь к отключаемому loop-устройству.
     * @throws domain::OperationException Если отключить loop-устройство не удалось.
     */
    void detach_loop(const domain::ContainerPath &loop_path) override;

    /**
     * @brief Находит loop-устройство, связанное с указанным файлом-образом.
     * @param image_path Путь к файлу-образу.
     * @return Путь к loop-устройству либо пустое значение, если устройство не найдено.
     * @throws domain::OperationException Если выполнить поиск не удалось.
     */
    [[nodiscard]] std::optional<domain::ContainerPath>
    find_loop_for_image(const domain::ContainerPath &image_path) const override;
};

}
