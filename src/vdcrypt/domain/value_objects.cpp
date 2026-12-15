#include "vdcrypt/domain/value_objects.hpp"

#include "vdcrypt/domain/exceptions.hpp"

#include <string_view>
#include <utility>

namespace vdcrypt::domain
{

SecretBytes::SecretBytes(std::vector<std::byte> &&bytes)
{
    if (bytes.empty())
    {
        throw ValidationException("Секрет не может быть пустым");
    }

    bytes_.swap(bytes);
}

SecretBytes::~SecretBytes() noexcept
{
    wipe_buffer();
}

SecretBytes::SecretBytes(SecretBytes &&other) noexcept
{
    bytes_.swap(other.bytes_);
}

SecretBytes &SecretBytes::operator=(SecretBytes &&other) noexcept
{
    if (this == &other)
    {
        return *this;
    }

    wipe_buffer();
    bytes_.swap(other.bytes_);

    return *this;
}

std::span<const std::byte> SecretBytes::bytes() const noexcept
{
    return bytes_;
}

void SecretBytes::wipe_buffer() noexcept
{
    volatile std::byte *const memory = bytes_.data();

    for (std::size_t index = 0; index < bytes_.size(); ++index)
    {
        memory[index] = std::byte{0};
    }

    bytes_.clear();
}

ContainerPath::ContainerPath(const std::filesystem::path &path)
{
    if (path.empty() || path.native().contains('\0'))
    {
        throw ValidationException("Путь к контейнеру пуст или содержит нулевой байт");
    }

    value_ = path.lexically_normal();

    constexpr std::string_view forbidden_prefixes[] = {
        "/dev/sd",  "/dev/hd", "/dev/vd",  "/dev/nvme",  "/dev/mmcblk",
        "/dev/xvd", "/dev/md", "/dev/dm-", "/dev/mapper", "/dev/disk"};

    for (const auto prefix : forbidden_prefixes)
    {
        if (value_.native().starts_with(prefix))
        {
            throw ValidationException("Указан запрещённый путь к блочному устройству");
        }
    }
}

const std::filesystem::path &ContainerPath::value() const noexcept
{
    return value_;
}

bool ContainerPath::is_loop_device() const noexcept
{
    return value_.native().starts_with("/dev/loop");
}

MapperName::MapperName(std::string name) : value_(std::move(name))
{
    if (value_.empty() || value_.size() > 64)
    {
        throw ValidationException("Длина имени маппера должна составлять от 1 до 64 символов");
    }

    constexpr std::string_view allowed_characters =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

    if (value_.find_first_not_of(allowed_characters) != std::string::npos)
    {
        throw ValidationException("Имя маппера содержит недопустимый символ");
    }
}

const std::string &MapperName::value() const noexcept
{
    return value_;
}

KeyFilePath::KeyFilePath(std::filesystem::path path) : value_(std::move(path))
{
    const auto filename = value_.filename();

    if (filename.empty() || filename == "." || filename == ".." || value_.native().contains('\0'))
    {
        throw ValidationException("Путь должен содержать имя ключевого файла");
    }
}

const std::filesystem::path &KeyFilePath::value() const noexcept
{
    return value_;
}

CipherSpecification::CipherSpecification(std::string cipher_name, std::string cipher_mode,
                                         std::uint32_t key_size_bits)
    : cipher_name_(std::move(cipher_name)), cipher_mode_(std::move(cipher_mode)),
      key_size_bits_(key_size_bits)
{
    if (cipher_name_.empty() || cipher_mode_.empty())
    {
        throw ValidationException("Необходимо указать алгоритм и режим шифрования");
    }

    if (key_size_bits_ != 256 && key_size_bits_ != 512)
    {
        throw ValidationException("Длина ключа должна составлять 256 или 512 бит");
    }
}

const std::string &CipherSpecification::cipher_name() const noexcept
{
    return cipher_name_;
}

const std::string &CipherSpecification::cipher_mode() const noexcept
{
    return cipher_mode_;
}

std::uint32_t CipherSpecification::key_size_bits() const noexcept
{
    return key_size_bits_;
}

VolumeFormatProfile::VolumeFormatProfile(CipherSpecification cipher_specification,
                                         std::uint32_t sector_size_bytes,
                                         KeyDerivationFunction key_derivation_function)
    : cipher_specification_(std::move(cipher_specification)), sector_size_bytes_(sector_size_bytes),
      key_derivation_function_(key_derivation_function)
{
    if (sector_size_bytes_ != 512 && sector_size_bytes_ != 4096)
    {
        throw ValidationException("Размер сектора должен составлять 512 или 4096 байт");
    }

    if (key_derivation_function_ != KeyDerivationFunction::Argon2id &&
        key_derivation_function_ != KeyDerivationFunction::Argon2i &&
        key_derivation_function_ != KeyDerivationFunction::Pbkdf2)
    {
        throw ValidationException("Неизвестная функция выработки ключа");
    }
}

VolumeFormatProfile VolumeFormatProfile::recommended_default()
{
    return VolumeFormatProfile{CipherSpecification{"aes", "xts-plain64", 512}, 4096,
                               KeyDerivationFunction::Argon2id};
}

const CipherSpecification &VolumeFormatProfile::cipher_specification() const noexcept
{
    return cipher_specification_;
}

std::uint32_t VolumeFormatProfile::sector_size_bytes() const noexcept
{
    return sector_size_bytes_;
}

KeyDerivationFunction VolumeFormatProfile::key_derivation_function() const noexcept
{
    return key_derivation_function_;
}

ContainerConfiguration::ContainerConfiguration(ContainerPath container_path, MapperName mapper_name,
                                               std::int64_t size_megabytes)
    : container_path_(std::move(container_path)), mapper_name_(std::move(mapper_name)),
      size_megabytes_(size_megabytes)
{
    if (size_megabytes_ < 32)
    {
        throw ValidationException("Минимальный размер контейнера составляет 32 мегабайта");
    }
}

const ContainerPath &ContainerConfiguration::container_path() const noexcept
{
    return container_path_;
}

const MapperName &ContainerConfiguration::mapper_name() const noexcept
{
    return mapper_name_;
}

std::int64_t ContainerConfiguration::size_megabytes() const noexcept
{
    return size_megabytes_;
}

VolumeMetadata::VolumeMetadata(std::string volume_uuid, VolumeFormatProfile format_profile,
                               std::vector<std::uint32_t> active_key_slots)
    : volume_uuid_(std::move(volume_uuid)), format_profile_(std::move(format_profile)),
      active_key_slots_(std::move(active_key_slots))
{
    if (volume_uuid_.empty())
    {
        throw ValidationException("Идентификатор тома не может быть пустым");
    }
}

const std::string &VolumeMetadata::volume_uuid() const noexcept
{
    return volume_uuid_;
}

const VolumeFormatProfile &VolumeMetadata::format_profile() const noexcept
{
    return format_profile_;
}

std::span<const std::uint32_t> VolumeMetadata::active_key_slots() const noexcept
{
    return active_key_slots_;
}

}