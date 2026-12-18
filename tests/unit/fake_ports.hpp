#pragma once

#include "vdcrypt/domain/ports.hpp"

#include <cstddef>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace vdcrypt::tests
{

/**
 * @brief Хранит историю операций и настройки однократных сбоев.
 */
class FakeHistory final
{
  public:
    /**
     * @brief Настраивает однократный сбой указанной операции.
     * @param operation Имя операции.
     * @param message Сообщение исключения.
     * @throws domain::ValidationException Если имя операции или сообщение пусты.
     */
    void fail_next(std::string operation, std::string message);

    /**
     * @brief Регистрирует операцию и проверяет наличие настроенного сбоя.
     * @param operation Имя операции.
     * @param argument Дополнительный аргумент операции.
     * @throws domain::OperationException Если для операции настроен сбой.
     */
    void invoke(std::string_view operation, std::string_view argument = {});

    /**
     * @brief Записывает событие без распространения исключений.
     * @param operation Имя операции или уровень сообщения.
     * @param argument Дополнительный аргумент или текст сообщения.
     */
    void record(std::string_view operation, std::string_view argument) noexcept;

    /**
     * @brief Возвращает зарегистрированные события в порядке их возникновения.
     * @return Константная ссылка на последовательность записей.
     * @throws domain::OperationException Если часть событий не удалось сохранить.
     */
    [[nodiscard]] const std::vector<std::string> &entries() const;

    /**
     * @brief Очищает историю зарегистрированных событий.
     */
    void clear() noexcept;

  private:
    std::vector<std::string> entries_;
    std::map<std::string, std::string, std::less<>> failures_;
    bool incomplete_ = false;
};

/**
 * @brief Моделирует состояние файла-образа, loop-устройства и точки монтирования.
 */
class FakeFileState final
{
  public:
    /**
     * @brief Возвращает путь к существующему файлу-образу.
     * @return Путь к файлу-образу либо пустое значение.
     */
    [[nodiscard]] const std::optional<std::filesystem::path> &image_path() const noexcept;

    /**
     * @brief Проверяет наличие подключения loop-устройства.
     * @return Истина, если файл-образ подключён.
     */
    [[nodiscard]] bool loop_attached() const noexcept;

    /**
     * @brief Возвращает текущую точку монтирования.
     * @return Путь к точке монтирования либо пустое значение.
     */
    [[nodiscard]] const std::optional<std::filesystem::path> &mount_point() const noexcept;

    /**
     * @brief Проверяет доступность указанного контейнера.
     * @param container_path Путь к файлу-образу или loop-устройству.
     * @throws domain::OperationException Если контейнер недоступен.
     */
    void require_path(const domain::ContainerPath &container_path) const;

  private:
    friend class FakeFileSystemPort;
    friend class FakeLoopDevicePort;

    std::optional<std::filesystem::path> image_path_;
    bool loop_attached_ = false;
    std::optional<std::filesystem::path> mount_point_;
};

/**
 * @brief Моделирует содержимое заголовка LUKS2 и его ключевые слоты.
 */
class FakeHeader final
{
  public:
    /**
     * @brief Создаёт заголовок с первоначальным ключевым слотом.
     * @param profile Профиль форматирования зашифрованного тома.
     * @param passphrase Первоначальная фраза-пароль.
     */
    FakeHeader(const domain::VolumeFormatProfile &profile, const domain::SecretBytes &passphrase);

    /**
     * @brief Находит ключевой слот, соответствующий фразе-паролю.
     * @param passphrase Проверяемая фраза-пароль.
     * @return Номер подходящего ключевого слота либо пустое значение.
     */
    [[nodiscard]] std::optional<std::size_t>
    find_passphrase(const domain::SecretBytes &passphrase) const;

    /**
     * @brief Проверяет наличие ключевого слота для указанного ключевого файла.
     * @param key_file Путь к ключевому файлу.
     * @return Истина, если соответствующий ключевой слот существует.
     */
    [[nodiscard]] bool accepts_key_file(const domain::KeyFilePath &key_file) const;

    /**
     * @brief Находит свободный ключевой слот.
     * @return Номер первого свободного ключевого слота.
     * @throws domain::OperationException Если свободных ключевых слотов нет.
     */
    [[nodiscard]] std::size_t available_slot() const;

    /**
     * @brief Формирует метаданные зашифрованного тома.
     * @return Метаданные с актуальными номерами активных ключевых слотов.
     */
    [[nodiscard]] domain::VolumeMetadata metadata() const;

  private:
    friend class FakeKeySlotPort;

    domain::VolumeFormatProfile profile_;
    std::map<std::size_t, std::shared_ptr<const domain::SecretBytes>> passphrases_;
    std::map<std::size_t, std::filesystem::path> key_files_;
};

/**
 * @brief Хранит состояние заголовка, маппера и файловой системы тома.
 */
class FakeVolumeState final
{
  public:
    /**
     * @brief Проверяет наличие заголовка LUKS2.
     * @return Истина, если заголовок создан.
     */
    [[nodiscard]] bool has_header() const noexcept;

    /**
     * @brief Возвращает имя активного целевого устройства device-mapper.
     * @return Имя маппера либо пустое значение.
     */
    [[nodiscard]] const std::optional<std::string> &mapper_name() const noexcept;

    /**
     * @brief Проверяет наличие файловой системы ext4.
     * @return Истина, если файловая система отформатирована.
     */
    [[nodiscard]] bool ext4_formatted() const noexcept;

    /**
     * @brief Проверяет соответствие имени активного маппера.
     * @param mapper_name Имя целевого устройства device-mapper.
     * @throws domain::OperationException Если указанный маппер неактивен.
     */
    void require_mapper(const domain::MapperName &mapper_name) const;

    /**
     * @brief Активирует указанное целевое устройство device-mapper.
     * @param mapper_name Имя создаваемого маппера.
     * @throws domain::OperationException Если маппер уже активирован.
     */
    void activate(const domain::MapperName &mapper_name);

  private:
    friend class FakeStorageState;
    friend class FakeFileSystemPort;
    friend class FakeVolumeBackendPort;

    std::optional<FakeHeader> header_;
    std::optional<std::string> mapper_name_;
    bool ext4_formatted_ = false;
};

/**
 * @brief Объединяет состояние хранилища и историю операций тестовых портов.
 */
class FakeStorageState final
{
  public:
    /**
     * @brief Предоставляет доступ к истории операций хранилища.
     * @return Ссылка на историю операций.
     */
    [[nodiscard]] FakeHistory &history() noexcept;

    /**
     * @brief Предоставляет доступ к состоянию файла-образа и loop-устройства.
     * @return Ссылка на состояние файловой системы.
     */
    [[nodiscard]] FakeFileState &files() noexcept;

    /**
     * @brief Предоставляет доступ к состоянию зашифрованного тома.
     * @return Ссылка на состояние тома.
     */
    [[nodiscard]] FakeVolumeState &volume() noexcept;

    /**
     * @brief Регистрирует обращение к заголовку зашифрованного тома.
     * @param operation Имя выполняемой операции.
     * @param container_path Путь к файлу-образу или loop-устройству.
     * @return Ссылка на существующий заголовок LUKS2.
     * @throws domain::OperationException Если контейнер или заголовок недоступен.
     */
    [[nodiscard]] FakeHeader &access_header(std::string_view operation,
                                            const domain::ContainerPath &container_path);

  private:
    FakeHistory history_;
    FakeFileState files_;
    FakeVolumeState volume_;
};

/**
 * @brief Хранит резервные копии заголовка LUKS2 в памяти.
 */
class FakeBackupState final
{
  public:
    /**
     * @brief Связывает резервные копии с тестовым хранилищем.
     * @param storage Состояние тестового хранилища.
     */
    explicit FakeBackupState(FakeStorageState &storage) noexcept;

    /**
     * @brief Проверяет наличие резервной копии заголовка LUKS2.
     * @param backup_path Путь к резервной копии.
     * @return Истина, если резервная копия существует.
     */
    [[nodiscard]] bool contains(const std::filesystem::path &backup_path) const;

  private:
    friend class FakeHeaderBackupPort;

    FakeStorageState &storage_;
    std::map<std::filesystem::path, FakeHeader> backups_;
};

/**
 * @brief Хранит параметры тестового источника секретных данных.
 */
class FakeSecretState final
{
  public:
    /**
     * @brief Настраивает фразу-пароль и разрешённый ключевой файл.
     * @param passphrase Фраза-пароль для выдачи тестовому сценарию.
     * @param key_file Ключевой файл с допустимыми правами доступа.
     */
    FakeSecretState(domain::SecretBytes passphrase, domain::KeyFilePath key_file);

    /**
     * @brief Возвращает последнее приглашение к вводу фразы-пароля.
     * @return Константная ссылка на текст приглашения.
     */
    [[nodiscard]] const std::string &prompt() const noexcept;

  private:
    friend class FakeSecretProviderPort;

    domain::SecretBytes passphrase_;
    domain::KeyFilePath key_file_;
    std::string prompt_;
};

/**
 * @brief Моделирует операции с файлами-образами и файловыми системами в памяти.
 */
class FakeFileSystemPort final : public domain::FileSystemPort
{
  public:
    /**
     * @brief Связывает порт с тестовым хранилищем.
     * @param state Состояние тестового хранилища.
     */
    explicit FakeFileSystemPort(FakeStorageState &state) noexcept;

    /**
     * @brief Создаёт файл-образ в памяти.
     * @param configuration Конфигурация создаваемого контейнера.
     * @throws domain::OperationException Если файл уже существует или настроен сбой.
     */
    void create_image_file(const domain::ContainerConfiguration &configuration) override;

    /**
     * @brief Удаляет файл-образ при откате прикладного сценария.
     * @param image_path Путь к удаляемому файлу-образу.
     */
    void remove_image_file(const domain::ContainerPath &image_path) noexcept override;

    /**
     * @brief Моделирует форматирование файловой системы ext4.
     * @param mapper_name Имя активного маппера.
     * @throws domain::OperationException Если маппер недоступен или настроен сбой.
     */
    void format_ext4(const domain::MapperName &mapper_name) override;

    /**
     * @brief Моделирует монтирование файловой системы.
     * @param mapper_name Имя активного маппера.
     * @param mount_point Путь к точке монтирования.
     * @throws domain::OperationException Если выполнить монтирование невозможно.
     */
    void mount_mapper(const domain::MapperName &mapper_name,
                      const std::filesystem::path &mount_point) override;

    /**
     * @brief Моделирует размонтирование файловой системы.
     * @param mount_point Путь к точке монтирования.
     * @throws domain::OperationException Если точка монтирования не найдена.
     */
    void unmount_path(const std::filesystem::path &mount_point) override;

  private:
    FakeStorageState &state_;
};

/**
 * @brief Моделирует подключение файла-образа к loop-устройству.
 */
class FakeLoopDevicePort final : public domain::LoopDevicePort
{
  public:
    /**
     * @brief Связывает порт с тестовым хранилищем.
     * @param state Состояние тестового хранилища.
     */
    explicit FakeLoopDevicePort(FakeStorageState &state) noexcept;

    /**
     * @brief Подключает существующий файл-образ к loop-устройству.
     * @param image_path Путь к файлу-образу.
     * @return Путь к подключённому loop-устройству.
     * @throws domain::OperationException Если подключение невозможно.
     */
    [[nodiscard]] domain::ContainerPath
    attach_image(const domain::ContainerPath &image_path) override;

    /**
     * @brief Отключает loop-устройство.
     * @param loop_path Путь к loop-устройству.
     * @throws domain::OperationException Если устройство не подключено.
     */
    void detach_loop(const domain::ContainerPath &loop_path) override;

    /**
     * @brief Ищет подключённое к файлу-образу loop-устройство.
     * @param image_path Путь к файлу-образу.
     * @return Путь к loop-устройству либо пустое значение.
     * @throws domain::OperationException Если настроен сбой поиска.
     */
    [[nodiscard]] std::optional<domain::ContainerPath>
    find_loop_for_image(const domain::ContainerPath &image_path) const override;

  private:
    FakeStorageState &state_;
};

/**
 * @brief Моделирует форматирование, активацию и деактивацию тома LUKS2.
 */
class FakeVolumeBackendPort final : public domain::VolumeBackendPort
{
  public:
    /**
     * @brief Связывает порт с тестовым хранилищем.
     * @param state Состояние тестового хранилища.
     */
    explicit FakeVolumeBackendPort(FakeStorageState &state) noexcept;

    /**
     * @brief Создаёт заголовок LUKS2 с первоначальным ключевым слотом.
     * @param container_path Путь к контейнеру.
     * @param profile Профиль форматирования тома.
     * @param passphrase Первоначальная фраза-пароль.
     * @throws domain::OperationException Если форматирование невозможно.
     */
    void format_container(const domain::ContainerPath &container_path,
                          const domain::VolumeFormatProfile &profile,
                          const domain::SecretBytes &passphrase) override;

    /**
     * @brief Активирует том с помощью фразы-пароля.
     * @param container_path Путь к контейнеру.
     * @param mapper_name Имя целевого устройства device-mapper.
     * @param passphrase Фраза-пароль для активации.
     * @throws domain::OperationException Если активация невозможна.
     */
    void activate_by_passphrase(const domain::ContainerPath &container_path,
                                const domain::MapperName &mapper_name,
                                const domain::SecretBytes &passphrase) override;

    /**
     * @brief Активирует том с помощью ключевого файла.
     * @param container_path Путь к контейнеру.
     * @param mapper_name Имя целевого устройства device-mapper.
     * @param key_file Путь к ключевому файлу.
     * @throws domain::OperationException Если активация невозможна.
     */
    void activate_by_key_file(const domain::ContainerPath &container_path,
                              const domain::MapperName &mapper_name,
                              const domain::KeyFilePath &key_file) override;

    /**
     * @brief Деактивирует зашифрованный том.
     * @param mapper_name Имя активного маппера.
     * @throws domain::OperationException Если деактивация невозможна.
     */
    void deactivate_container(const domain::MapperName &mapper_name) override;

  private:
    FakeStorageState &state_;
};

/**
 * @brief Моделирует диагностику зашифрованного тома LUKS2.
 */
class FakeVolumeDiagnosticsPort final : public domain::VolumeDiagnosticsPort
{
  public:
    /**
     * @brief Связывает порт с тестовым хранилищем.
     * @param state Состояние тестового хранилища.
     */
    explicit FakeVolumeDiagnosticsPort(FakeStorageState &state) noexcept;

    /**
     * @brief Проверяет наличие заголовка LUKS2.
     * @param container_path Путь к контейнеру.
     * @return Истина, если заголовок существует.
     * @throws domain::OperationException Если контейнер недоступен.
     */
    [[nodiscard]] bool
    is_luks_container(const domain::ContainerPath &container_path) const override;

    /**
     * @brief Считывает метаданные тестового тома.
     * @param container_path Путь к контейнеру.
     * @return Метаданные тома и номера активных ключевых слотов.
     * @throws domain::OperationException Если заголовок недоступен.
     */
    [[nodiscard]] domain::VolumeMetadata
    inspect_volume(const domain::ContainerPath &container_path) const override;

    /**
     * @brief Проверяет фразу-пароль без активации тома.
     * @param container_path Путь к контейнеру.
     * @param passphrase Проверяемая фраза-пароль.
     * @return Истина, если найден подходящий ключевой слот.
     * @throws domain::OperationException Если заголовок недоступен.
     */
    [[nodiscard]] bool verify_passphrase(const domain::ContainerPath &container_path,
                                         const domain::SecretBytes &passphrase) const override;

  private:
    FakeStorageState &state_;
};

/**
 * @brief Моделирует операции управления ключевыми слотами тома LUKS2.
 */
class FakeKeySlotPort final : public domain::KeySlotPort
{
  public:
    /**
     * @brief Связывает порт с тестовым хранилищем.
     * @param state Состояние тестового хранилища.
     */
    explicit FakeKeySlotPort(FakeStorageState &state) noexcept;

    /**
     * @brief Добавляет ключевой слот с новой фразой-паролем.
     * @param container_path Путь к контейнеру.
     * @param current_passphrase Действующая фраза-пароль.
     * @param new_passphrase Новая фраза-пароль.
     * @return Номер созданного ключевого слота.
     * @throws domain::OperationException Если добавить ключевой слот невозможно.
     */
    [[nodiscard]] std::size_t
    add_passphrase_slot(const domain::ContainerPath &container_path,
                        const domain::SecretBytes &current_passphrase,
                        const domain::SecretBytes &new_passphrase) override;

    /**
     * @brief Добавляет ключевой слот для ключевого файла.
     * @param container_path Путь к контейнеру.
     * @param current_passphrase Действующая фраза-пароль.
     * @param key_file Путь к новому ключевому файлу.
     * @return Номер созданного ключевого слота.
     * @throws domain::OperationException Если добавить ключевой слот невозможно.
     */
    [[nodiscard]] std::size_t add_key_file_slot(const domain::ContainerPath &container_path,
                                                const domain::SecretBytes &current_passphrase,
                                                const domain::KeyFilePath &key_file) override;

    /**
     * @brief Изменяет фразу-пароль существующего ключевого слота.
     * @param container_path Путь к контейнеру.
     * @param current_passphrase Действующая фраза-пароль.
     * @param new_passphrase Новая фраза-пароль.
     * @throws domain::OperationException Если действующая фраза-пароль неверна.
     */
    void change_passphrase(const domain::ContainerPath &container_path,
                           const domain::SecretBytes &current_passphrase,
                           const domain::SecretBytes &new_passphrase) override;

    /**
     * @brief Удаляет указанный ключевой слот.
     * @param container_path Путь к контейнеру.
     * @param slot_number Номер удаляемого ключевого слота.
     * @throws domain::OperationException Если ключевой слот отсутствует.
     */
    void remove_key_slot(const domain::ContainerPath &container_path,
                         std::size_t slot_number) override;

    /**
     * @brief Подсчитывает активные ключевые слоты.
     * @param container_path Путь к контейнеру.
     * @return Количество активных ключевых слотов.
     * @throws domain::OperationException Если заголовок недоступен.
     */
    [[nodiscard]] std::size_t
    count_active_slots(const domain::ContainerPath &container_path) const override;

  private:
    FakeStorageState &state_;
};

/**
 * @brief Моделирует резервное копирование и восстановление заголовка LUKS2.
 */
class FakeHeaderBackupPort final : public domain::HeaderBackupPort
{
  public:
    /**
     * @brief Связывает порт с хранилищем резервных копий.
     * @param state Состояние резервных копий.
     */
    explicit FakeHeaderBackupPort(FakeBackupState &state) noexcept;

    /**
     * @brief Сохраняет независимую резервную копию заголовка LUKS2.
     * @param container_path Путь к исходному контейнеру.
     * @param backup_path Путь к создаваемой резервной копии.
     * @throws domain::OperationException Если сохранить заголовок невозможно.
     */
    void backup_header(const domain::ContainerPath &container_path,
                       const std::filesystem::path &backup_path) override;

    /**
     * @brief Восстанавливает заголовок LUKS2 и его ключевые слоты.
     * @param container_path Путь к восстанавливаемому контейнеру.
     * @param backup_path Путь к сохранённой резервной копии.
     * @throws domain::OperationException Если резервная копия отсутствует.
     */
    void restore_header(const domain::ContainerPath &container_path,
                        const std::filesystem::path &backup_path) override;

  private:
    FakeBackupState &state_;
};

/**
 * @brief Моделирует получение фразы-пароля и проверку ключевого файла.
 */
class FakeSecretProviderPort final : public domain::SecretProviderPort
{
  public:
    /**
     * @brief Связывает порт с тестовым источником секретных данных.
     * @param state Состояние источника секретных данных.
     */
    explicit FakeSecretProviderPort(FakeSecretState &state) noexcept;

    /**
     * @brief Возвращает подготовленную фразу-пароль.
     * @param prompt Текст приглашения к вводу.
     * @return Отдельный буфер секретных данных.
     */
    [[nodiscard]] domain::SecretBytes read_passphrase(std::string_view prompt) override;

    /**
     * @brief Проверяет разрешение на использование ключевого файла.
     * @param key_file Путь к проверяемому ключевому файлу.
     * @throws domain::ValidationException Если использование файла запрещено.
     */
    void validate_key_file_permissions(const domain::KeyFilePath &key_file) const override;

  private:
    FakeSecretState &state_;
};

/**
 * @brief Сохраняет сообщения журнала аудита в памяти.
 */
class FakeAuditLoggerPort final : public domain::AuditLoggerPort
{
  public:
    /**
     * @brief Связывает порт с журналом событий.
     * @param history История сообщений аудита.
     */
    explicit FakeAuditLoggerPort(FakeHistory &history) noexcept;

    /**
     * @brief Записывает информационное сообщение.
     * @param message Текст сообщения без секретных данных.
     */
    void log_information(std::string_view message) noexcept override;

    /**
     * @brief Записывает предупреждение.
     * @param message Текст предупреждения без секретных данных.
     */
    void log_warning(std::string_view message) noexcept override;

    /**
     * @brief Записывает сообщение об ошибке.
     * @param message Текст ошибки без секретных данных.
     */
    void log_error(std::string_view message) noexcept override;

  private:
    FakeHistory &history_;
};

}