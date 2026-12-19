#pragma once

#include "vdcrypt/domain/ports.hpp"

#include <filesystem>
#include <optional>
#include <string>

namespace CLI
{
class App;
}

namespace vdcrypt::presentation
{

/**
 * @brief Объединяет общие параметры команд управления контейнером.
 */
class ContainerCommand final
{
  public:
    /**
     * @brief Регистрирует команду с обязательным путём к контейнеру.
     * @param application Приложение командной строки.
     * @param name Имя регистрируемой команды.
     * @param description Описание назначения команды.
     * @throws CLI::Error Если зарегистрировать команду не удалось.
     */
    ContainerCommand(CLI::App &application, std::string name, std::string description);

    /**
     * @brief Предоставляет доступ к параметрам зарегистрированной команды.
     * @return Ссылка на команду приложения.
     */
    [[nodiscard]] CLI::App &options() const noexcept;

    /**
     * @brief Получает путь к файлу-образу или loop-устройству.
     * @return Проверенный путь к контейнеру.
     * @throws domain::ValidationException Если путь недопустим.
     */
    [[nodiscard]] domain::ContainerPath container_path() const;

    /**
     * @brief Получает имя целевого устройства device-mapper.
     * @return Проверенное имя маппера.
     * @throws domain::ValidationException Если имя маппера недопустимо.
     */
    [[nodiscard]] domain::MapperName mapper_name() const;

    /**
     * @brief Получает необязательную точку монтирования.
     * @return Путь к точке монтирования либо пустое значение.
     * @throws CLI::ValidationError Если указан пустой путь.
     */
    [[nodiscard]] std::optional<std::filesystem::path> mount_point() const;

    /**
     * @brief Получает путь к ключевому файлу и проверяет права доступа.
     * @param secret_provider Поставщик секретных данных.
     * @return Проверенный путь к ключевому файлу либо пустое значение.
     * @throws domain::ValidationException Если путь или права доступа недопустимы.
     * @throws domain::OperationException Если проверить ключевой файл не удалось.
     */
    [[nodiscard]] std::optional<domain::KeyFilePath>
    key_file(const domain::SecretProviderPort &secret_provider) const;

  private:
    CLI::App &command_;
};

}