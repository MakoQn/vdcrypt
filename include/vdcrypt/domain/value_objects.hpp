#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace vdcrypt::domain
{

/**
 * @brief Поддерживаемые функции выработки ключа.
 */
enum class KeyDerivationFunction
{
    /** @brief Функция выработки ключа Argon2id. */
    Argon2id,

    /** @brief Функция выработки ключа Argon2i. */
    Argon2i,

    /** @brief Функция выработки ключа PBKDF2. */
    Pbkdf2
};

/**
 * @brief Хранит секретные данные и зануляет занимаемую ими память при освобождении.
 */
class SecretBytes final
{
  public:
    /**
     * @brief Принимает во владение непустой буфер секретных данных.
     * @param bytes Перемещаемый буфер секретных данных.
     * @throws ValidationException Если переданный буфер пуст.
     */
    explicit SecretBytes(std::vector<std::byte> &&bytes);

    /**
     * @brief Зануляет секретные данные перед уничтожением объекта.
     */
    ~SecretBytes() noexcept;

    /**
     * @brief Запрещает копирование секретных данных.
     * @param other Исходный объект с секретными данными.
     */
    SecretBytes(const SecretBytes &other) = delete;

    /**
     * @brief Запрещает копирующее присваивание секретных данных.
     * @param other Исходный объект с секретными данными.
     */
    SecretBytes &operator=(const SecretBytes &other) = delete;

    /**
     * @brief Переносит владение буфером секретных данных.
     * @param other Исходный объект, буфер которого станет пустым.
     */
    SecretBytes(SecretBytes &&other) noexcept;

    /**
     * @brief Зануляет прежние данные и принимает во владение новый буфер.
     * @param other Источник перемещаемых секретных данных.
     * @return Ссылка на текущий объект.
     */
    SecretBytes &operator=(SecretBytes &&other) noexcept;

    /**
     * @brief Предоставляет доступ к секретным данным без копирования.
     * @return Представление последовательности байтов только для чтения.
     */
    [[nodiscard]] std::span<const std::byte> bytes() const noexcept;

  private:
    /**
     * @brief Зануляет используемую область памяти и очищает буфер.
     */
    void wipe_buffer() noexcept;

    std::vector<std::byte> bytes_;
};

/**
 * @brief Представляет нормализованный путь к файлу-образу или loop-устройству.
 */
class ContainerPath final
{
  public:
    /**
     * @brief Нормализует путь к контейнеру и проверяет его допустимость.
     * @param path Исходный путь к контейнеру.
     * @throws ValidationException Если путь пуст, содержит нулевой байт
     * или имеет запрещённый префикс блочного устройства.
     */
    explicit ContainerPath(const std::filesystem::path &path);

    /**
     * @brief Возвращает нормализованный путь к контейнеру.
     * @return Константная ссылка на путь.
     */
    [[nodiscard]] const std::filesystem::path &value() const noexcept;

    /**
     * @brief Проверяет наличие префикса loop-устройства в пути.
     * @return Истина, если путь начинается с /dev/loop.
     */
    [[nodiscard]] bool is_loop_device() const noexcept;

  private:
    std::filesystem::path value_;
};

/**
 * @brief Представляет проверенное имя целевого устройства device-mapper.
 */
class MapperName final
{
  public:
    /**
     * @brief Проверяет длину имени маппера и состав входящих в него символов.
     * @param name Имя маппера.
     * @throws ValidationException Если длина имени или его символы недопустимы.
     */
    explicit MapperName(std::string name);

    /**
     * @brief Возвращает проверенное имя маппера.
     * @return Константная ссылка на имя маппера.
     */
    [[nodiscard]] const std::string &value() const noexcept;

  private:
    std::string value_;
};

/**
 * @brief Представляет путь к ключевому файлу.
 */
class KeyFilePath final
{
  public:
    /**
     * @brief Проверяет наличие имени ключевого файла в указанном пути.
     * @param path Путь к ключевому файлу.
     * @throws ValidationException Если путь не содержит допустимого имени файла.
     */
    explicit KeyFilePath(std::filesystem::path path);

    /**
     * @brief Возвращает путь к ключевому файлу.
     * @return Константная ссылка на путь.
     */
    [[nodiscard]] const std::filesystem::path &value() const noexcept;

  private:
    std::filesystem::path value_;
};

/**
 * @brief Описывает алгоритм шифрования, режим его работы и длину ключа.
 */
class CipherSpecification final
{
  public:
    /**
     * @brief Создаёт спецификацию шифрования и проверяет её параметры.
     * @param cipher_name Название алгоритма шифрования.
     * @param cipher_mode Режим работы алгоритма.
     * @param key_size_bits Длина ключа в битах.
     * @throws ValidationException Если не указан алгоритм или режим шифрования
     * либо задана недопустимая длина ключа.
     */
    CipherSpecification(std::string cipher_name, std::string cipher_mode,
                        std::uint32_t key_size_bits);

    /**
     * @brief Возвращает название алгоритма шифрования.
     * @return Константная ссылка на название алгоритма.
     */
    [[nodiscard]] const std::string &cipher_name() const noexcept;

    /**
     * @brief Возвращает режим работы алгоритма шифрования.
     * @return Константная ссылка на название режима.
     */
    [[nodiscard]] const std::string &cipher_mode() const noexcept;

    /**
     * @brief Возвращает длину ключа шифрования.
     * @return Длина ключа в битах.
     */
    [[nodiscard]] std::uint32_t key_size_bits() const noexcept;

  private:
    std::string cipher_name_;
    std::string cipher_mode_;
    std::uint32_t key_size_bits_;
};

/**
 * @brief Объединяет параметры форматирования зашифрованного тома.
 */
class VolumeFormatProfile final
{
  public:
    /**
     * @brief Создаёт профиль форматирования тома.
     * @param cipher_specification Спецификация шифрования.
     * @param sector_size_bytes Размер сектора в байтах.
     * @param key_derivation_function Функция выработки ключа.
     * @throws ValidationException Если задан недопустимый размер сектора
     * или неизвестная функция выработки ключа.
     */
    VolumeFormatProfile(CipherSpecification cipher_specification,
                        std::uint32_t sector_size_bytes,
                        KeyDerivationFunction key_derivation_function);

    /**
     * @brief Создаёт рекомендуемый профиль форматирования тома.
     * @return Профиль с AES-XTS, ключом длиной 512 бит, сектором 4096 байт и Argon2id.
     */
    [[nodiscard]] static VolumeFormatProfile recommended_default();

    /**
     * @brief Возвращает спецификацию шифрования.
     * @return Константная ссылка на спецификацию.
     */
    [[nodiscard]] const CipherSpecification &cipher_specification() const noexcept;

    /**
     * @brief Возвращает размер сектора тома.
     * @return Размер сектора в байтах.
     */
    [[nodiscard]] std::uint32_t sector_size_bytes() const noexcept;

    /**
     * @brief Возвращает выбранную функцию выработки ключа.
     * @return Функция выработки ключа.
     */
    [[nodiscard]] KeyDerivationFunction key_derivation_function() const noexcept;

  private:
    CipherSpecification cipher_specification_;
    std::uint32_t sector_size_bytes_;
    KeyDerivationFunction key_derivation_function_;
};

/**
 * @brief Объединяет параметры создаваемого файлового контейнера.
 */
class ContainerConfiguration final
{
  public:
    /**
     * @brief Создаёт конфигурацию файлового контейнера.
     * @param container_path Путь к контейнеру.
     * @param mapper_name Имя целевого устройства device-mapper.
     * @param size_megabytes Размер контейнера в мегабайтах.
     * @throws ValidationException Если размер контейнера меньше 32 мегабайт.
     */
    ContainerConfiguration(ContainerPath container_path, MapperName mapper_name,
                           std::int64_t size_megabytes);

    /**
     * @brief Возвращает путь к контейнеру.
     * @return Константная ссылка на объект пути.
     */
    [[nodiscard]] const ContainerPath &container_path() const noexcept;

    /**
     * @brief Возвращает имя маппера.
     * @return Константная ссылка на объект имени маппера.
     */
    [[nodiscard]] const MapperName &mapper_name() const noexcept;

    /**
     * @brief Возвращает размер файлового контейнера.
     * @return Размер контейнера в мегабайтах.
     */
    [[nodiscard]] std::int64_t size_megabytes() const noexcept;

  private:
    ContainerPath container_path_;
    MapperName mapper_name_;
    std::int64_t size_megabytes_;
};

/**
 * @brief Представляет метаданные существующего зашифрованного тома.
 */
class VolumeMetadata final
{
  public:
    /**
     * @brief Создаёт объект метаданных тома.
     * @param volume_uuid Уникальный идентификатор тома.
     * @param format_profile Профиль форматирования тома.
     * @param active_key_slots Список номеров активных ключевых слотов.
     * @throws ValidationException Если идентификатор тома пуст.
     */
    VolumeMetadata(std::string volume_uuid, VolumeFormatProfile format_profile,
                   std::vector<std::uint32_t> active_key_slots);

    /**
     * @brief Возвращает уникальный идентификатор тома.
     * @return Константная ссылка на идентификатор.
     */
    [[nodiscard]] const std::string &volume_uuid() const noexcept;

    /**
     * @brief Возвращает профиль форматирования тома.
     * @return Константная ссылка на профиль.
     */
    [[nodiscard]] const VolumeFormatProfile &format_profile() const noexcept;

    /**
     * @brief Предоставляет доступ к номерам активных ключевых слотов без копирования.
     * @return Представление списка номеров активных слотов только для чтения.
     */
    [[nodiscard]] std::span<const std::uint32_t> active_key_slots() const noexcept;

  private:
    std::string volume_uuid_;
    VolumeFormatProfile format_profile_;
    std::vector<std::uint32_t> active_key_slots_;
};

}