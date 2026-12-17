#pragma once

#include "vdcrypt/domain/value_objects.hpp"

#include <cstdint>
#include <filesystem>
#include <vector>

struct crypt_device;

namespace vdcrypt::infrastructure
{

/**
 * @brief Управляет временем жизни контекста устройства libcryptsetup.
 */
class CryptDeviceHandle final
{
  public:
    /**
     * @brief Освобождает принадлежащий объекту контекст устройства.
     */
    ~CryptDeviceHandle() noexcept;

    /**
     * @brief Запрещает копирование контекста устройства.
     * @param other Исходный объект.
     */
    CryptDeviceHandle(const CryptDeviceHandle &other) = delete;

    /**
     * @brief Запрещает копирующее присваивание контекста устройства.
     * @param other Исходный объект.
     */
    CryptDeviceHandle &operator=(const CryptDeviceHandle &other) = delete;

    /**
     * @brief Принимает владение контекстом другого объекта.
     * @param other Источник перемещаемого контекста.
     */
    CryptDeviceHandle(CryptDeviceHandle &&other) noexcept;

    /**
     * @brief Освобождает прежний контекст и принимает владение новым.
     * @param other Источник перемещаемого контекста.
     * @return Ссылка на текущий объект.
     */
    CryptDeviceHandle &operator=(CryptDeviceHandle &&other) noexcept;

    /**
     * @brief Создаёт контекст по пути к устройству или файлу.
     * @param path Путь к устройству, файлу-образу или резервной копии заголовка LUKS2.
     * @return Объект, владеющий созданным контекстом.
     * @throws domain::OperationException Если создать контекст не удалось.
     */
    [[nodiscard]] static CryptDeviceHandle from_path(const std::filesystem::path &path);

    /**
     * @brief Создаёт контекст по имени активного устройства device-mapper.
     * @param mapper_name Имя целевого устройства device-mapper.
     * @return Объект, владеющий созданным контекстом.
     * @throws domain::OperationException Если открыть устройство не удалось.
     */
    [[nodiscard]] static CryptDeviceHandle from_mapper(const domain::MapperName &mapper_name);

    /**
     * @brief Создаёт контекст и загружает заголовок LUKS2.
     * @param path Путь к устройству или файлу с заголовком LUKS2.
     * @return Объект, владеющий контекстом с загруженным заголовком.
     * @throws domain::OperationException Если открыть устройство или загрузить заголовок не
     * удалось.
     */
    [[nodiscard]] static CryptDeviceHandle load_luks2(const std::filesystem::path &path);

    /**
     * @brief Предоставляет доступ к контексту без передачи владения.
     * @return Указатель на контекст устройства.
     */
    [[nodiscard]] crypt_device *get() const noexcept;

    /**
     * @brief Определяет номера активных ключевых слотов загруженного тома LUKS2.
     * @return Номера активных ключевых слотов в порядке возрастания.
     * @throws domain::OperationException Если получить сведения о ключевых слотах не удалось.
     */
    [[nodiscard]] std::vector<std::uint32_t> active_key_slots() const;

  private:
    /**
     * @brief Принимает созданный контекст устройства во владение.
     * @param device Указатель на контекст устройства.
     */
    explicit CryptDeviceHandle(crypt_device *device) noexcept;

    crypt_device *device_;
};

}