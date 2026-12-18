#pragma once

#include "vdcrypt/domain/value_objects.hpp"

#include <filesystem>
#include <optional>
#include <string>

namespace vdcrypt::application
{

/**
 * @brief Представляет параметры открытия зашифрованного контейнера.
 */
class OpenContainerRequest final
{
  public:
    /**
     * @brief Создаёт запрос на открытие контейнера и проверяет его параметры.
     * @param container_path Путь к файлу-образу или loop-устройству.
     * @param mapper_name Имя целевого устройства device-mapper.
     * @param mount_point Необязательный путь к точке монтирования.
     * @throws domain::ValidationException Если путь к контейнеру или имя маппера пусты
     * либо указанная точка монтирования пуста или содержит нулевой байт.
     */
    OpenContainerRequest(domain::ContainerPath container_path, domain::MapperName mapper_name,
                         std::optional<std::filesystem::path> mount_point);

    /**
     * @brief Возвращает путь к открываемому контейнеру.
     * @return Константная ссылка на объект пути.
     */
    [[nodiscard]] const domain::ContainerPath &container_path() const noexcept;

    /**
     * @brief Возвращает имя целевого устройства device-mapper.
     * @return Константная ссылка на имя маппера.
     */
    [[nodiscard]] const domain::MapperName &mapper_name() const noexcept;

    /**
     * @brief Возвращает необязательную точку монтирования.
     * @return Константная ссылка на путь либо пустое значение.
     */
    [[nodiscard]] const std::optional<std::filesystem::path> &mount_point() const noexcept;

  private:
    const domain::ContainerPath container_path_;
    const domain::MapperName mapper_name_;
    const std::optional<std::filesystem::path> mount_point_;
};

/**
 * @brief Представляет параметры формирования записи системной таблицы crypttab.
 */
class CrypttabRequest final
{
  public:
    /**
     * @brief Создаёт запрос на формирование конфигурации системной интеграции.
     * @param container_path Путь к файлу-образу или loop-устройству.
     * @param mapper_name Имя целевого устройства device-mapper.
     * @param key_file Необязательный путь к ключевому файлу.
     * @throws domain::ValidationException Если путь к контейнеру, имя маппера
     * или переданный путь к ключевому файлу пусты.
     */
    CrypttabRequest(domain::ContainerPath container_path, domain::MapperName mapper_name,
                    std::optional<domain::KeyFilePath> key_file);

    /**
     * @brief Возвращает путь к зашифрованному контейнеру.
     * @return Константная ссылка на объект пути.
     */
    [[nodiscard]] const domain::ContainerPath &container_path() const noexcept;

    /**
     * @brief Возвращает имя целевого устройства device-mapper.
     * @return Константная ссылка на имя маппера.
     */
    [[nodiscard]] const domain::MapperName &mapper_name() const noexcept;

    /**
     * @brief Возвращает необязательный путь к ключевому файлу.
     * @return Константная ссылка на объект пути либо пустое значение.
     */
    [[nodiscard]] const std::optional<domain::KeyFilePath> &key_file() const noexcept;

  private:
    const domain::ContainerPath container_path_;
    const domain::MapperName mapper_name_;
    const std::optional<domain::KeyFilePath> key_file_;
};

/**
 * @brief Хранит сформированную конфигурацию системной интеграции контейнера.
 */
class SystemIntegrationConfig final
{
  public:
    /**
     * @brief Создаёт конфигурацию системной интеграции и проверяет её содержимое.
     * @param crypttab_entry Запись для системной таблицы crypttab.
     * @param systemd_unit Содержимое файла службы systemd.
     * @throws domain::ValidationException Если хотя бы одна строка пуста.
     */
    SystemIntegrationConfig(std::string crypttab_entry, std::string systemd_unit);

    /**
     * @brief Возвращает запись для системной таблицы crypttab.
     * @return Константная ссылка на сформированную строку.
     */
    [[nodiscard]] const std::string &crypttab_entry() const noexcept;

    /**
     * @brief Возвращает содержимое файла службы systemd.
     * @return Константная ссылка на сформированный текст службы.
     */
    [[nodiscard]] const std::string &systemd_unit() const noexcept;

  private:
    const std::string crypttab_entry_;
    const std::string systemd_unit_;
};

}