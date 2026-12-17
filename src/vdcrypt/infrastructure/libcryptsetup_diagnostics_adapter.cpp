#include "vdcrypt/infrastructure/libcryptsetup_diagnostics_adapter.hpp"

#include "vdcrypt/infrastructure/crypt_device_handle.hpp"

#include <cerrno>
#include <cstdint>
#include <libcryptsetup.h>
#include <span>
#include <string_view>
#include <sys/stat.h>
#include <utility>

namespace vdcrypt::infrastructure
{

namespace
{

[[nodiscard]] bool missing_binary_header(const std::filesystem::path &path) noexcept
{
    constexpr off_t binary_header_size = 4096;
    struct stat status{};

    return ::stat(path.c_str(), &status) == 0 && S_ISREG(status.st_mode) &&
           status.st_size < binary_header_size;
}

[[nodiscard]] domain::KeyDerivationFunction parse_derivation(const char *type)
{
    if (type == nullptr)
    {
        throw domain::OperationException("Не задана функция выработки ключа");
    }

    const std::string_view name{type};
    if (name == CRYPT_KDF_ARGON2ID)
    {
        return domain::KeyDerivationFunction::Argon2id;
    }

    if (name == CRYPT_KDF_ARGON2I)
    {
        return domain::KeyDerivationFunction::Argon2i;
    }

    if (name == CRYPT_KDF_PBKDF2)
    {
        return domain::KeyDerivationFunction::Pbkdf2;
    }

    throw domain::OperationException("Функция выработки ключа не поддерживается");
}

[[nodiscard]] domain::KeyDerivationFunction read_derivation(crypt_device *device,
                                                            std::span<const std::uint32_t> slots)
{
    const auto *current = ::crypt_get_pbkdf_type(device);
    if (slots.empty())
    {
        if (current == nullptr)
        {
            throw domain::OperationException("Недоступны параметры выработки ключа");
        }

        return parse_derivation(current->type);
    }

    crypt_pbkdf_type parameters{};
    if (::crypt_keyslot_get_pbkdf(device, static_cast<int>(slots.front()), &parameters) < 0)
    {
        throw domain::OperationException("Не удалось прочитать параметры ключевого слота");
    }

    return parse_derivation(parameters.type);
}

[[nodiscard]] domain::CipherSpecification read_cipher(crypt_device *device)
{
    const char *name = ::crypt_get_cipher(device);
    const char *mode = ::crypt_get_cipher_mode(device);
    const int key_size_bytes = ::crypt_get_volume_key_size(device);

    if (name == nullptr || mode == nullptr || *name == '\0' || *mode == '\0')
    {
        throw domain::OperationException("Не удалось определить шифр или режим шифрования");
    }

    if (key_size_bytes != 32 && key_size_bytes != 64)
    {
        throw domain::OperationException("Длина ключа тома не поддерживается");
    }

    return domain::CipherSpecification{name, mode, static_cast<std::uint32_t>(key_size_bytes) * 8U};
}

}

bool LibcryptsetupDiagnosticsAdapter::is_luks_container(
    const domain::ContainerPath &container_path) const
{
    const auto handle = CryptDeviceHandle::from_path(container_path.value());
    const int result = ::crypt_load(handle.get(), CRYPT_LUKS2, nullptr);
    if (result == 0)
    {
        return true;
    }

    if (result == -EINVAL || result == -ENODATA)
    {
        return false;
    }

    if (result == -EIO && missing_binary_header(container_path.value()))
    {
        return false;
    }

    throw domain::OperationException("Не удалось проверить наличие заголовка LUKS2");
}

domain::VolumeMetadata
LibcryptsetupDiagnosticsAdapter::inspect_volume(const domain::ContainerPath &container_path) const
{
    const auto handle = CryptDeviceHandle::load_luks2(container_path.value());
    const char *volume_uuid = ::crypt_get_uuid(handle.get());
    if (volume_uuid == nullptr || *volume_uuid == '\0')
    {
        throw domain::OperationException("Не удалось прочитать идентификатор тома");
    }

    const int sector_size = ::crypt_get_sector_size(handle.get());
    if (sector_size != 512 && sector_size != 4096)
    {
        throw domain::OperationException("Размер сектора тома не поддерживается");
    }

    auto slots = handle.active_key_slots();
    const auto derivation = read_derivation(handle.get(), slots);
    domain::VolumeFormatProfile profile{read_cipher(handle.get()),
                                        static_cast<std::uint32_t>(sector_size), derivation};

    return domain::VolumeMetadata{volume_uuid, std::move(profile), std::move(slots)};
}

bool LibcryptsetupDiagnosticsAdapter::verify_passphrase(const domain::ContainerPath &container_path,
                                                        const domain::SecretBytes &passphrase) const
{
    const auto handle = CryptDeviceHandle::load_luks2(container_path.value());
    const auto bytes = passphrase.bytes();
    const int result = ::crypt_activate_by_passphrase(handle.get(), nullptr, CRYPT_ANY_SLOT,
                                                      reinterpret_cast<const char *>(bytes.data()),
                                                      bytes.size_bytes(), 0);

    if (result >= 0)
    {
        return true;
    }

    if (result == -EPERM || result == -ENOENT)
    {
        return false;
    }

    throw domain::OperationException("Не удалось проверить фразу-пароль");
}

}