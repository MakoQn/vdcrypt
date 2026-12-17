#include "vdcrypt/infrastructure/libcryptsetup_key_slot_adapter.hpp"

#include "vdcrypt/infrastructure/crypt_device_handle.hpp"
#include "vdcrypt/infrastructure/file_descriptor_guard.hpp"
#include "vdcrypt/infrastructure/secure_buffer.hpp"

#include <cerrno>
#include <fcntl.h>
#include <libcryptsetup.h>
#include <span>
#include <sys/stat.h>
#include <unistd.h>

namespace vdcrypt::infrastructure
{

namespace
{

[[nodiscard]] std::size_t checked_key_size(int file_descriptor)
{
    struct stat status{};
    if (::fstat(file_descriptor, &status) != 0)
    {
        throw domain::OperationException("Не удалось проверить открытый ключевой файл");
    }

    const auto owner = ::geteuid();
    constexpr mode_t forbidden = S_ISUID | S_ISGID | S_ISVTX | S_IXUSR | S_IRWXG | S_IRWXO;
    if (!S_ISREG(status.st_mode) || (status.st_mode & forbidden) != 0 ||
        (owner != 0 && status.st_uid != owner))
    {
        throw domain::ValidationException("Недопустимый тип, владелец или права ключевого файла");
    }

    constexpr off_t maximum_size = 8 * 1024 * 1024;
    if (status.st_size <= 0 || status.st_size > maximum_size)
    {
        throw domain::ValidationException("Размер ключевого файла должен быть от 1 байта до 8 МиБ");
    }

    return static_cast<std::size_t>(status.st_size);
}

void read_key_file(int file_descriptor, std::span<std::byte> destination)
{
    auto remaining = destination;
    while (!remaining.empty())
    {
        const auto count = ::read(file_descriptor, remaining.data(), remaining.size_bytes());
        if (count < 0 && errno == EINTR)
        {
            continue;
        }

        if (count <= 0)
        {
            throw domain::OperationException("Не удалось прочитать ключевой файл целиком");
        }

        remaining = remaining.subspan(static_cast<std::size_t>(count));
    }

    if (checked_key_size(file_descriptor) != destination.size_bytes())
    {
        throw domain::OperationException("Размер ключевого файла изменился во время чтения");
    }
}

[[nodiscard]] std::size_t add_slot(const domain::ContainerPath &container_path,
                                   const domain::SecretBytes &current_passphrase,
                                   std::span<const std::byte> new_secret)
{
    const auto handle = CryptDeviceHandle::load_luks2(container_path.value());
    const auto current = current_passphrase.bytes();
    const int slot = ::crypt_keyslot_add_by_passphrase(
        handle.get(), CRYPT_ANY_SLOT, reinterpret_cast<const char *>(current.data()),
        current.size_bytes(), reinterpret_cast<const char *>(new_secret.data()),
        new_secret.size_bytes());

    if (slot < 0)
    {
        throw domain::OperationException("Не удалось добавить ключевой слот");
    }

    return static_cast<std::size_t>(slot);
}

}

LibcryptsetupKeySlotAdapter::LibcryptsetupKeySlotAdapter(
    const domain::SecretProviderPort &secret_provider) noexcept
    : secret_provider_(secret_provider)
{
}

std::size_t
LibcryptsetupKeySlotAdapter::add_passphrase_slot(const domain::ContainerPath &container_path,
                                                 const domain::SecretBytes &current_passphrase,
                                                 const domain::SecretBytes &new_passphrase)
{
    return add_slot(container_path, current_passphrase, new_passphrase.bytes());
}

std::size_t
LibcryptsetupKeySlotAdapter::add_key_file_slot(const domain::ContainerPath &container_path,
                                               const domain::SecretBytes &current_passphrase,
                                               const domain::KeyFilePath &key_file)
{
    secret_provider_.validate_key_file_permissions(key_file);

    constexpr int flags = O_RDONLY | O_CLOEXEC | O_NONBLOCK | O_NOCTTY;
    const FileDescriptorGuard file_descriptor{::open(key_file.value().c_str(), flags)};
    if (!file_descriptor.is_valid())
    {
        throw domain::OperationException("Не удалось открыть ключевой файл");
    }

    SecureBuffer buffer;
    const auto bytes = buffer.append_bytes(checked_key_size(file_descriptor.get()));
    read_key_file(file_descriptor.get(), bytes);

    return add_slot(container_path, current_passphrase, bytes);
}

void LibcryptsetupKeySlotAdapter::change_passphrase(const domain::ContainerPath &container_path,
                                                    const domain::SecretBytes &current_passphrase,
                                                    const domain::SecretBytes &new_passphrase)
{
    const auto handle = CryptDeviceHandle::load_luks2(container_path.value());
    const auto current = current_passphrase.bytes();
    const auto replacement = new_passphrase.bytes();

    const int result = ::crypt_keyslot_change_by_passphrase(
        handle.get(), CRYPT_ANY_SLOT, CRYPT_ANY_SLOT,
        reinterpret_cast<const char *>(current.data()), current.size_bytes(),
        reinterpret_cast<const char *>(replacement.data()), replacement.size_bytes());
    if (result < 0)
    {
        throw domain::OperationException("Не удалось изменить фразу-пароль");
    }
}

void LibcryptsetupKeySlotAdapter::remove_key_slot(const domain::ContainerPath &container_path,
                                                  std::size_t slot_number)
{
    const int limit = ::crypt_keyslot_max(CRYPT_LUKS2);
    if (limit <= 0 || slot_number >= static_cast<std::size_t>(limit))
    {
        throw domain::OperationException("Недопустимый номер ключевого слота");
    }

    const auto handle = CryptDeviceHandle::load_luks2(container_path.value());
    const int number = static_cast<int>(slot_number);
    if (::crypt_keyslot_destroy(handle.get(), number) < 0)
    {
        throw domain::OperationException("Не удалось удалить ключевой слот");
    }
}

std::size_t
LibcryptsetupKeySlotAdapter::count_active_slots(const domain::ContainerPath &container_path) const
{
    const auto handle = CryptDeviceHandle::load_luks2(container_path.value());
    return handle.active_key_slots().size();
}

}