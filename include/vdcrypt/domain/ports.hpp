#pragma once

#include "vdcrypt/domain/exceptions.hpp"
#include "vdcrypt/domain/value_objects.hpp"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string_view>

namespace vdcrypt::domain
{

/**
 * @brief Определяет операции форматирования, активации и деактивации тома.
 */
class VolumeBackendPort
{
  public:
    /**
     * @brief Обеспечивает корректное уничтожение реализации порта.
     */
    virtual ~VolumeBackendPort() = default;

    /**
     * @brief Форматирует контейнер с заданными параметрами шифрования.
     * @param container_path Путь к контейнеру.
     * @param profile Профиль форматирования тома.
     * @param passphrase Первоначальная фраза-пароль.
     * @throws OperationException Если форматирование завершилось ошибкой.
     */
    virtual void format_container(const ContainerPath &container_path,
                                  const VolumeFormatProfile &profile,
                                  const SecretBytes &passphrase) = 0;

    /**
     * @brief Активирует зашифрованный том с помощью фразы-пароля.
     * @param container_path Путь к контейнеру.
     * @param mapper_name Имя создаваемого устройства device-mapper.
     * @param passphrase Фраза-пароль для активации тома.
     * @throws OperationException Если активировать том не удалось.
     */
    virtual void activate_by_passphrase(const ContainerPath &container_path,
                                        const MapperName &mapper_name,
                                        const SecretBytes &passphrase) = 0;

    /**
     * @brief Активирует зашифрованный том с помощью ключевого файла.
     * @param container_path Путь к контейнеру.
     * @param mapper_name Имя создаваемого устройства device-mapper.
     * @param key_file Путь к ключевому файлу.
     * @throws OperationException Если активировать том не удалось.
     */
    virtual void activate_by_key_file(const ContainerPath &container_path,
                                      const MapperName &mapper_name,
                                      const KeyFilePath &key_file) = 0;

    /**
     * @brief Деактивирует зашифрованный том.
     * @param mapper_name Имя активного устройства device-mapper.
     * @throws OperationException Если деактивировать том не удалось.
     */
    virtual void deactivate_container(const MapperName &mapper_name) = 0;
};

/**
 * @brief Определяет операции диагностики зашифрованного тома.
 */
class VolumeDiagnosticsPort
{
  public:
    /**
     * @brief Обеспечивает корректное уничтожение реализации порта.
     */
    virtual ~VolumeDiagnosticsPort() = default;

    /**
     * @brief Проверяет наличие заголовка LUKS в контейнере.
     * @param container_path Путь к проверяемому контейнеру.
     * @return Истина, если обнаружен заголовок LUKS.
     * @throws OperationException Если выполнить проверку не удалось.
     */
    [[nodiscard]] virtual bool is_luks_container(const ContainerPath &container_path) const = 0;

    /**
     * @brief Считывает метаданные зашифрованного тома.
     * @param container_path Путь к контейнеру.
     * @return Метаданные тома со списком номеров активных ключевых слотов.
     * @throws OperationException Если прочитать метаданные не удалось.
     */
    [[nodiscard]] virtual VolumeMetadata
    inspect_volume(const ContainerPath &container_path) const = 0;

    /**
     * @brief Проверяет фразу-пароль без активации тома.
     * @param container_path Путь к контейнеру.
     * @param passphrase Проверяемая фраза-пароль.
     * @return Истина, если фраза-пароль подходит для разблокировки тома.
     * @throws OperationException Если выполнить проверку не удалось.
     */
    [[nodiscard]] virtual bool verify_passphrase(const ContainerPath &container_path,
                                                 const SecretBytes &passphrase) const = 0;
};

/**
 * @brief Определяет операции управления ключевыми слотами тома.
 */
class KeySlotPort
{
  public:
    /**
     * @brief Обеспечивает корректное уничтожение реализации порта.
     */
    virtual ~KeySlotPort() = default;

    /**
     * @brief Добавляет ключевой слот с новой фразой-паролем.
     * @param container_path Путь к контейнеру.
     * @param current_passphrase Действующая фраза-пароль.
     * @param new_passphrase Новая фраза-пароль.
     * @return Номер созданного ключевого слота.
     * @throws OperationException Если создать слот не удалось.
     */
    [[nodiscard]] virtual std::size_t
    add_passphrase_slot(const ContainerPath &container_path,
                        const SecretBytes &current_passphrase,
                        const SecretBytes &new_passphrase) = 0;

    /**
     * @brief Добавляет ключевой слот для разблокировки тома с помощью ключевого файла.
     * @param container_path Путь к контейнеру.
     * @param current_passphrase Действующая фраза-пароль.
     * @param key_file Путь к новому ключевому файлу.
     * @return Номер созданного ключевого слота.
     * @throws OperationException Если создать слот не удалось.
     */
    [[nodiscard]] virtual std::size_t
    add_key_file_slot(const ContainerPath &container_path,
                      const SecretBytes &current_passphrase,
                      const KeyFilePath &key_file) = 0;

    /**
     * @brief Заменяет действующую фразу-пароль новой.
     * @param container_path Путь к контейнеру.
     * @param current_passphrase Действующая фраза-пароль.
     * @param new_passphrase Новая фраза-пароль.
     * @throws OperationException Если изменить фразу-пароль не удалось.
     */
    virtual void change_passphrase(const ContainerPath &container_path,
                                   const SecretBytes &current_passphrase,
                                   const SecretBytes &new_passphrase) = 0;

    /**
     * @brief Удаляет указанный ключевой слот.
     * @param container_path Путь к контейнеру.
     * @param slot_number Номер удаляемого слота.
     * @throws OperationException Если удалить слот не удалось.
     */
    virtual void remove_key_slot(const ContainerPath &container_path,
                                 std::size_t slot_number) = 0;

    /**
     * @brief Подсчитывает активные ключевые слоты.
     * @param container_path Путь к контейнеру.
     * @return Количество активных ключевых слотов.
     * @throws OperationException Если определить количество слотов не удалось.
     */
    [[nodiscard]] virtual std::size_t
    count_active_slots(const ContainerPath &container_path) const = 0;
};

/**
 * @brief Определяет операции резервного копирования и восстановления заголовка тома.
 */
class HeaderBackupPort
{
  public:
    /**
     * @brief Обеспечивает корректное уничтожение реализации порта.
     */
    virtual ~HeaderBackupPort() = default;

    /**
     * @brief Сохраняет резервную копию заголовка тома.
     * @param container_path Путь к исходному контейнеру.
     * @param backup_path Путь к создаваемой резервной копии.
     * @throws OperationException Если сохранить заголовок не удалось.
     */
    virtual void backup_header(const ContainerPath &container_path,
                               const std::filesystem::path &backup_path) = 0;

    /**
     * @brief Восстанавливает заголовок тома из резервной копии.
     * @param container_path Путь к восстанавливаемому контейнеру.
     * @param backup_path Путь к резервной копии заголовка.
     * @throws OperationException Если восстановить заголовок не удалось.
     */
    virtual void restore_header(const ContainerPath &container_path,
                                const std::filesystem::path &backup_path) = 0;
};

/**
 * @brief Определяет операции управления loop-устройствами.
 */
class LoopDevicePort
{
  public:
    /**
     * @brief Обеспечивает корректное уничтожение реализации порта.
     */
    virtual ~LoopDevicePort() = default;

    /**
     * @brief Подключает файл-образ к свободному loop-устройству.
     * @param image_path Путь к файлу-образу.
     * @return Путь к подключённому loop-устройству.
     * @throws OperationException Если подключить файл-образ не удалось.
     */
    [[nodiscard]] virtual ContainerPath attach_image(const ContainerPath &image_path) = 0;

    /**
     * @brief Отключает loop-устройство от файла-образа.
     * @param loop_path Путь к loop-устройству.
     * @throws OperationException Если отключить устройство не удалось.
     */
    virtual void detach_loop(const ContainerPath &loop_path) = 0;

    /**
     * @brief Находит loop-устройство, связанное с указанным файлом-образом.
     * @param image_path Путь к файлу-образу.
     * @return Путь к loop-устройству либо пустое значение, если устройство не найдено.
     * @throws OperationException Если выполнить поиск не удалось.
     */
    [[nodiscard]] virtual std::optional<ContainerPath>
    find_loop_for_image(const ContainerPath &image_path) const = 0;
};

/**
 * @brief Определяет операции с файлами-образами и файловыми системами.
 */
class FileSystemPort
{
  public:
    /**
     * @brief Обеспечивает корректное уничтожение реализации порта.
     */
    virtual ~FileSystemPort() = default;

    /**
     * @brief Создаёт файл-образ заданного размера.
     * @param configuration Конфигурация создаваемого контейнера.
     * @throws OperationException Если создать файл-образ не удалось.
     */
    virtual void create_image_file(const ContainerConfiguration &configuration) = 0;

    /**
     * @brief Выполняет попытку удаления файла-образа при откате операции.
     * @param image_path Путь к удаляемому файлу-образу.
     */
    virtual void remove_image_file(const ContainerPath &image_path) noexcept = 0;

    /**
     * @brief Создаёт файловую систему ext4 на активном устройстве device-mapper.
     * @param mapper_name Имя маппера.
     * @throws OperationException Если создать файловую систему не удалось.
     */
    virtual void format_ext4(const MapperName &mapper_name) = 0;

    /**
     * @brief Монтирует файловую систему активного устройства device-mapper.
     * @param mapper_name Имя маппера.
     * @param mount_point Путь к точке монтирования.
     * @throws OperationException Если смонтировать файловую систему не удалось.
     */
    virtual void mount_mapper(const MapperName &mapper_name,
                              const std::filesystem::path &mount_point) = 0;

    /**
     * @brief Размонтирует файловую систему в указанной точке монтирования.
     * @param mount_point Путь к точке монтирования.
     * @throws OperationException Если размонтировать файловую систему не удалось.
     */
    virtual void unmount_path(const std::filesystem::path &mount_point) = 0;
};

/**
 * @brief Определяет операции получения фраз-паролей и проверки ключевых файлов.
 */
class SecretProviderPort
{
  public:
    /**
     * @brief Обеспечивает корректное уничтожение реализации порта.
     */
    virtual ~SecretProviderPort() = default;

    /**
     * @brief Считывает введённую пользователем фразу-пароль.
     * @param prompt Текст приглашения к вводу.
     * @return Буфер с байтами введённой фразы-пароля.
     * @throws ValidationException Если введена пустая фраза-пароль.
     * @throws OperationException Если прочитать фразу-пароль не удалось.
     */
    [[nodiscard]] virtual SecretBytes read_passphrase(std::string_view prompt) = 0;

    /**
     * @brief Проверяет права доступа к ключевому файлу.
     * @param key_file Путь к проверяемому ключевому файлу.
     * @throws ValidationException Если права доступа не соответствуют требованиям.
     * @throws OperationException Если определить права доступа не удалось.
     */
    virtual void validate_key_file_permissions(const KeyFilePath &key_file) const = 0;
};

/**
 * @brief Определяет операции записи событий в журнал аудита.
 */
class AuditLoggerPort
{
  public:
    /**
     * @brief Обеспечивает корректное уничтожение реализации порта.
     */
    virtual ~AuditLoggerPort() = default;

    /**
     * @brief Записывает информационное сообщение в журнал аудита.
     * @param message Текст сообщения без секретных данных.
     */
    virtual void log_information(std::string_view message) noexcept = 0;

    /**
     * @brief Записывает предупреждение в журнал аудита.
     * @param message Текст предупреждения без секретных данных.
     */
    virtual void log_warning(std::string_view message) noexcept = 0;

    /**
     * @brief Записывает сообщение об ошибке в журнал аудита.
     * @param message Текст ошибки без секретных данных.
     */
    virtual void log_error(std::string_view message) noexcept = 0;
};

}