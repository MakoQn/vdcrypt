#pragma once

#include "vdcrypt/domain/ports.hpp"

namespace vdcrypt::infrastructure
{

/**
 * @brief Выполняет форматирование, активацию и деактивацию томов LUKS2.
 */
class LibcryptsetupVolumeAdapter final : public domain::VolumeBackendPort
{
  public:
    /**
     * @brief Создаёт адаптер управления зашифрованными томами.
     * @param secret_provider Поставщик секретных данных для проверки ключевых файлов.
     */
    explicit LibcryptsetupVolumeAdapter(const domain::SecretProviderPort &secret_provider) noexcept;

    /**
     * @brief Форматирует контейнер в LUKS2 и создаёт первоначальный ключевой слот.
     * @param container_path Путь к файлу-образу или loop-устройству.
     * @param profile Профиль форматирования зашифрованного тома.
     * @param passphrase Первоначальная фраза-пароль.
     * @throws domain::OperationException Если форматирование или создание слота завершилось
     * ошибкой.
     */
    void format_container(const domain::ContainerPath &container_path,
                          const domain::VolumeFormatProfile &profile,
                          const domain::SecretBytes &passphrase) override;

    /**
     * @brief Активирует зашифрованный том с помощью фразы-пароля.
     * @param container_path Путь к файлу-образу или loop-устройству.
     * @param mapper_name Имя целевого устройства device-mapper.
     * @param passphrase Фраза-пароль для активации тома.
     * @throws domain::OperationException Если активировать том не удалось.
     */
    void activate_by_passphrase(const domain::ContainerPath &container_path,
                                const domain::MapperName &mapper_name,
                                const domain::SecretBytes &passphrase) override;

    /**
     * @brief Проверяет ключевой файл и активирует зашифрованный том.
     * @param container_path Путь к файлу-образу или loop-устройству.
     * @param mapper_name Имя целевого устройства device-mapper.
     * @param key_file Путь к ключевому файлу.
     * @throws domain::ValidationException Если права доступа к ключевому файлу недопустимы.
     * @throws domain::OperationException Если проверить файл или активировать том не удалось.
     */
    void activate_by_key_file(const domain::ContainerPath &container_path,
                              const domain::MapperName &mapper_name,
                              const domain::KeyFilePath &key_file) override;

    /**
     * @brief Деактивирует зашифрованный том.
     * @param mapper_name Имя активного устройства device-mapper.
     * @throws domain::OperationException Если деактивировать том не удалось.
     */
    void deactivate_container(const domain::MapperName &mapper_name) override;

  private:
    const domain::SecretProviderPort &secret_provider_;
};

}