#include <catch2/catch_test_macros.hpp>

#include "vdcrypt/domain/exceptions.hpp"
#include "vdcrypt/domain/ports.hpp"
#include "vdcrypt/domain/value_objects.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace vdcrypt::domain
{

static_assert(std::is_base_of_v<std::runtime_error, DomainException>);
static_assert(std::is_base_of_v<DomainException, ValidationException>);
static_assert(std::is_base_of_v<DomainException, OperationException>);
static_assert(std::is_final_v<ValidationException>);
static_assert(std::is_final_v<OperationException>);

static_assert(!std::is_copy_constructible_v<SecretBytes>);
static_assert(!std::is_copy_assignable_v<SecretBytes>);
static_assert(std::is_nothrow_move_constructible_v<SecretBytes>);
static_assert(std::is_nothrow_move_assignable_v<SecretBytes>);
static_assert(std::is_nothrow_destructible_v<SecretBytes>);

static_assert(std::is_abstract_v<VolumeBackendPort>);
static_assert(std::is_abstract_v<VolumeDiagnosticsPort>);
static_assert(std::is_abstract_v<KeySlotPort>);
static_assert(std::is_abstract_v<HeaderBackupPort>);
static_assert(std::is_abstract_v<LoopDevicePort>);
static_assert(std::is_abstract_v<FileSystemPort>);
static_assert(std::is_abstract_v<SecretProviderPort>);
static_assert(std::is_abstract_v<AuditLoggerPort>);

static_assert(noexcept(std::declval<AuditLoggerPort &>().log_information(std::string_view{})));
static_assert(noexcept(std::declval<AuditLoggerPort &>().log_warning(std::string_view{})));
static_assert(noexcept(std::declval<AuditLoggerPort &>().log_error(std::string_view{})));

static_assert(noexcept(std::declval<FileSystemPort &>().remove_image_file(
    std::declval<const ContainerPath &>())));

static_assert(std::is_same_v<decltype(std::declval<const VolumeMetadata &>().active_key_slots()),
                             std::span<const std::uint32_t>>);

TEST_CASE("Пустой секрет отклоняется", "[domain][secret]")
{
    REQUIRE_THROWS_AS(SecretBytes(std::vector<std::byte>{}), ValidationException);
}

TEST_CASE("Перемещение секрета сохраняет буфер и нулевой байт", "[domain][secret]")
{
    std::vector<std::byte> input{std::byte{0}, std::byte{255}};
    const auto *storage = input.data();

    SecretBytes source{std::move(input)};

    REQUIRE(input.empty());

    const SecretBytes destination{std::move(source)};
    const auto bytes = destination.bytes();

    REQUIRE(source.bytes().empty());
    REQUIRE(bytes.data() == storage);
    REQUIRE(bytes.size() == 2U);
    REQUIRE(bytes[0] == std::byte{0});
    REQUIRE(bytes[1] == std::byte{255});
}

TEST_CASE("Перемещающее присваивание заменяет прежний секрет", "[domain][secret]")
{
    SecretBytes source{std::vector<std::byte>{std::byte{42}}};
    SecretBytes destination{std::vector<std::byte>{std::byte{1}, std::byte{2}}};
    const auto *storage = source.bytes().data();

    destination = std::move(source);

    const auto bytes = destination.bytes();

    REQUIRE(source.bytes().empty());
    REQUIRE(bytes.data() == storage);
    REQUIRE(bytes.size() == 1U);
    REQUIRE(bytes.front() == std::byte{42});
}

TEST_CASE("Перемещение секрета в себя сохраняет значение", "[domain][secret]")
{
    SecretBytes secret{std::vector<std::byte>{std::byte{7}}};
    auto &same_secret = secret;

    secret = std::move(same_secret);

    const auto bytes = secret.bytes();

    REQUIRE(bytes.size() == 1U);
    REQUIRE(bytes.front() == std::byte{7});
}

TEST_CASE("Путь к файлу-образу нормализуется лексически", "[domain][container_path]")
{
    const ContainerPath absolute{"/images/./old/../volume"};
    const ContainerPath relative{"images//./volume"};

    REQUIRE(absolute.value() == "/images/volume");
    REQUIRE(relative.value() == "images/volume");
    REQUIRE_FALSE(absolute.is_loop_device());
    REQUIRE_FALSE(relative.is_loop_device());
}

TEST_CASE("Пустой путь и нулевой байт в пути запрещены", "[domain][container_path]")
{
    const std::string invalid_path{"a\0b", 3};

    REQUIRE_THROWS_AS(ContainerPath(""), ValidationException);
    REQUIRE_THROWS_AS(ContainerPath(invalid_path), ValidationException);
}

TEST_CASE("Все запрещённые префиксы устройств отклоняются", "[domain][container_path]")
{
    const char *const paths[] = {
        "/dev/sda",
        "/dev/hda",
        "/dev/vda",
        "/dev/nvme0n1",
        "/dev/mmcblk0",
        "/dev/xvda",
        "/dev/md0",
        "/dev/dm-0",
        "/dev/mapper/root",
        "/dev/disk/by-id/x",
        "/images/../dev/sda",
        "//dev//./nvme0n1"};

    for (const auto *path : paths)
    {
        CAPTURE(path);

        REQUIRE_THROWS_AS(ContainerPath(path), ValidationException);
    }
}

TEST_CASE("Loop-устройство определяется по префиксу пути", "[domain][container_path]")
{
    const ContainerPath device{"/dev/loop0"};
    const ContainerPath normalized{"/images/../dev/loop17"};
    const ContainerPath image{"/images/dev/loop0"};

    REQUIRE(device.is_loop_device());
    REQUIRE(normalized.is_loop_device());
    REQUIRE_FALSE(image.is_loop_device());
}

TEST_CASE("Имя маппера допускает от одного до 64 символов", "[domain][mapper]")
{
    const std::string longest(64, 'Z');
    const MapperName shortest{"a"};
    const MapperName maximum{longest};
    const MapperName mixed{"Az09-_"};

    REQUIRE(shortest.value() == "a");
    REQUIRE(maximum.value() == longest);
    REQUIRE(mixed.value() == "Az09-_");
}

TEST_CASE("Отклоняются недопустимые длина и символы имени маппера", "[domain][mapper]")
{
    REQUIRE_THROWS_AS(MapperName(""), ValidationException);
    REQUIRE_THROWS_AS(MapperName(std::string(65, 'a')), ValidationException);

    REQUIRE_THROWS_AS(MapperName("one two"), ValidationException);
    REQUIRE_THROWS_AS(MapperName("a/b"), ValidationException);
    REQUIRE_THROWS_AS(MapperName("a.b"), ValidationException);
    REQUIRE_THROWS_AS(MapperName("том"), ValidationException);
}

TEST_CASE("Путь к ключевому файлу должен содержать имя файла", "[domain][key_file]")
{
    const KeyFilePath relative{"volume.key"};
    const KeyFilePath absolute{"/keys/volume.key"};
    const std::string invalid_path{"a\0b", 3};

    REQUIRE(relative.value() == "volume.key");
    REQUIRE(absolute.value() == "/keys/volume.key");

    REQUIRE_THROWS_AS(KeyFilePath(""), ValidationException);
    REQUIRE_THROWS_AS(KeyFilePath("/"), ValidationException);
    REQUIRE_THROWS_AS(KeyFilePath("/keys/"), ValidationException);
    REQUIRE_THROWS_AS(KeyFilePath("/keys/."), ValidationException);
    REQUIRE_THROWS_AS(KeyFilePath(".."), ValidationException);
    REQUIRE_THROWS_AS(KeyFilePath(invalid_path), ValidationException);
}

TEST_CASE("Допускаются ключи шифрования длиной 256 и 512 бит", "[domain][cipher]")
{
    const CipherSpecification shorter{"aes", "xts-plain64", 256};
    const CipherSpecification longer{"aes", "xts-plain64", 512};

    REQUIRE(shorter.cipher_name() == "aes");
    REQUIRE(shorter.cipher_mode() == "xts-plain64");
    REQUIRE(shorter.key_size_bits() == 256U);
    REQUIRE(longer.key_size_bits() == 512U);
}

TEST_CASE("Проверяются алгоритм, режим шифрования и длина ключа", "[domain][cipher]")
{
    REQUIRE_THROWS_AS(CipherSpecification("", "xts-plain64", 512), ValidationException);
    REQUIRE_THROWS_AS(CipherSpecification("aes", "", 256), ValidationException);
    REQUIRE_THROWS_AS(CipherSpecification("aes", "xts-plain64", 128), ValidationException);
}

TEST_CASE("Рекомендуемый профиль задаёт все параметры форматирования", "[domain][profile]")
{
    const auto profile = VolumeFormatProfile::recommended_default();
    const auto &cipher = profile.cipher_specification();

    REQUIRE(cipher.cipher_name() == "aes");
    REQUIRE(cipher.cipher_mode() == "xts-plain64");
    REQUIRE(cipher.key_size_bits() == 512U);

    REQUIRE(profile.sector_size_bytes() == 4096U);
    REQUIRE(profile.key_derivation_function() == KeyDerivationFunction::Argon2id);
}

TEST_CASE("Профиль сохраняет функцию выработки ключа и размер сектора", "[domain][profile]")
{
    const CipherSpecification cipher{"aes", "xts-plain64", 256};
    const VolumeFormatProfile first{cipher, 512, KeyDerivationFunction::Argon2i};
    const VolumeFormatProfile second{cipher, 4096, KeyDerivationFunction::Pbkdf2};
    const auto &selected_cipher = first.cipher_specification();

    REQUIRE(selected_cipher.key_size_bits() == 256U);
    REQUIRE(first.sector_size_bytes() == 512U);
    REQUIRE(first.key_derivation_function() == KeyDerivationFunction::Argon2i);

    REQUIRE(second.sector_size_bytes() == 4096U);
    REQUIRE(second.key_derivation_function() == KeyDerivationFunction::Pbkdf2);
}

TEST_CASE("Профиль отклоняет неверный размер сектора и неизвестную функцию",
          "[domain][profile]")
{
    const CipherSpecification cipher{"aes", "xts-plain64", 512};
    const auto unknown = static_cast<KeyDerivationFunction>(99);

    REQUIRE_THROWS_AS(VolumeFormatProfile(cipher, 1024, KeyDerivationFunction::Argon2id),
                      ValidationException);

    REQUIRE_THROWS_AS(VolumeFormatProfile(cipher, 4096, unknown), ValidationException);
}

TEST_CASE("Минимальный размер контейнера равен 32 мегабайтам", "[domain][configuration]")
{
    const ContainerPath path{"images/volume"};
    const MapperName name{"volume"};
    const ContainerConfiguration configuration{path, name, 32};
    const auto &stored_path = configuration.container_path();
    const auto &stored_name = configuration.mapper_name();

    REQUIRE(stored_path.value() == path.value());
    REQUIRE(stored_name.value() == name.value());
    REQUIRE(configuration.size_megabytes() == 32);

    REQUIRE_NOTHROW(ContainerConfiguration(path, name, 128));
    REQUIRE_THROWS_AS(ContainerConfiguration(path, name, 31), ValidationException);
    REQUIRE_THROWS_AS(ContainerConfiguration(path, name, -1), ValidationException);
}

TEST_CASE("Метаданные сохраняют идентификатор и параметры тома", "[domain][metadata]")
{
    const std::string identifier{"de305d54-75b4-431b-adb2-eb6b9e546014"};
    const CipherSpecification cipher{"aes", "xts-plain64", 256};
    const VolumeFormatProfile profile{cipher, 512, KeyDerivationFunction::Argon2i};
    const VolumeMetadata metadata{identifier, profile, {0U, 3U, 7U}};
    const auto &stored_profile = metadata.format_profile();

    REQUIRE(metadata.volume_uuid() == identifier);
    REQUIRE(stored_profile.sector_size_bytes() == 512U);
    REQUIRE(stored_profile.key_derivation_function() == KeyDerivationFunction::Argon2i);
}

TEST_CASE("Метаданные сохраняют номера активных ключевых слотов", "[domain][metadata]")
{
    const auto profile = VolumeFormatProfile::recommended_default();
    const std::string identifier{"de305d54-75b4-431b-adb2-eb6b9e546014"};
    const std::vector<std::uint32_t> active_slots{0U, 3U, 7U, 12U};

    const VolumeMetadata metadata{identifier, profile, active_slots};
    const auto stored_slots = metadata.active_key_slots();

    REQUIRE(stored_slots.size() == 4U);
    REQUIRE(stored_slots[0] == 0U);
    REQUIRE(stored_slots[1] == 3U);
    REQUIRE(stored_slots[2] == 7U);
    REQUIRE(stored_slots[3] == 12U);
}

TEST_CASE("Метаданные владеют собственным списком ключевых слотов", "[domain][metadata]")
{
    const auto profile = VolumeFormatProfile::recommended_default();
    const std::string identifier{"de305d54-75b4-431b-adb2-eb6b9e546014"};
    std::vector<std::uint32_t> active_slots{1U, 5U};

    const VolumeMetadata metadata{identifier, profile, active_slots};

    active_slots.clear();

    const auto stored_slots = metadata.active_key_slots();

    REQUIRE(stored_slots.size() == 2U);
    REQUIRE(stored_slots[0] == 1U);
    REQUIRE(stored_slots[1] == 5U);
}

TEST_CASE("Метаданные допускают отсутствие активных ключевых слотов", "[domain][metadata]")
{
    const auto profile = VolumeFormatProfile::recommended_default();
    const std::string identifier{"de305d54-75b4-431b-adb2-eb6b9e546014"};
    const VolumeMetadata metadata{identifier, profile, {}};

    const auto active_slots = metadata.active_key_slots();

    REQUIRE(active_slots.empty());
}

TEST_CASE("Метаданные требуют непустой идентификатор тома", "[domain][metadata]")
{
    const auto profile = VolumeFormatProfile::recommended_default();
    const std::vector<std::uint32_t> active_slots{0U, 2U};

    REQUIRE_THROWS_AS(VolumeMetadata("", profile, {}), ValidationException);
    REQUIRE_THROWS_AS(VolumeMetadata("", profile, active_slots), ValidationException);
}

TEST_CASE("Доменные исключения перехватываются через общий базовый класс",
          "[domain][exceptions]")
{
    REQUIRE_THROWS_AS(MapperName(""), DomainException);
    REQUIRE_THROWS_AS(throw OperationException("Ошибка выполнения операции"), DomainException);
}

}