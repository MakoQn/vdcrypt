#include "vdcrypt/infrastructure/libcryptsetup_header_adapter.hpp"

#include "vdcrypt/infrastructure/crypt_device_handle.hpp"
#include "vdcrypt/infrastructure/file_descriptor_guard.hpp"

#include <cerrno>
#include <fcntl.h>
#include <libcryptsetup.h>
#include <string>
#include <sys/stat.h>

namespace vdcrypt::infrastructure
{

namespace
{

void check_backup_path(const std::filesystem::path &path)
{
    if (path.empty() || path.native().contains('\0'))
    {
        throw domain::OperationException("Недопустимый путь к резервной копии заголовка LUKS2");
    }
}

void require_new_file(const std::filesystem::path &path)
{
    struct stat status{};
    if (::lstat(path.c_str(), &status) == 0)
    {
        throw domain::OperationException("Файл резервной копии уже существует");
    }

    if (errno != ENOENT)
    {
        throw domain::OperationException("Не удалось проверить путь к резервной копии");
    }
}

[[nodiscard]] std::string descriptor_path(int file_descriptor)
{
    return "/proc/self/fd/" + std::to_string(file_descriptor);
}

[[nodiscard]] FileDescriptorGuard open_verified_backup(const std::filesystem::path &path)
{
    constexpr int flags = O_RDONLY | O_CLOEXEC | O_NONBLOCK | O_NOCTTY;
    FileDescriptorGuard file_descriptor{::open(path.c_str(), flags)};
    if (!file_descriptor.is_valid())
    {
        throw domain::OperationException("Не удалось открыть резервную копию заголовка LUKS2");
    }

    struct stat status{};
    if (::fstat(file_descriptor.get(), &status) != 0 || !S_ISREG(status.st_mode) ||
        status.st_size <= 0)
    {
        throw domain::OperationException("Резервная копия должна быть непустым обычным файлом");
    }

    const auto handle = CryptDeviceHandle::from_path(descriptor_path(file_descriptor.get()));
    if (::crypt_load(handle.get(), CRYPT_LUKS2, nullptr) != 0)
    {
        throw domain::OperationException("Резервная копия не содержит корректного заголовка LUKS2");
    }

    return file_descriptor;
}

}

void LibcryptsetupHeaderAdapter::backup_header(const domain::ContainerPath &container_path,
                                               const std::filesystem::path &backup_path)
{
    check_backup_path(backup_path);
    require_new_file(backup_path);

    const auto handle = CryptDeviceHandle::from_path(container_path.value());
    if (::crypt_header_backup(handle.get(), CRYPT_LUKS2, backup_path.c_str()) < 0)
    {
        throw domain::OperationException("Не удалось создать резервную копию заголовка LUKS2");
    }

    static_cast<void>(open_verified_backup(backup_path));
}

void LibcryptsetupHeaderAdapter::restore_header(const domain::ContainerPath &container_path,
                                                const std::filesystem::path &backup_path)
{
    check_backup_path(backup_path);
    const auto backup = open_verified_backup(backup_path);
    const auto opened_path = descriptor_path(backup.get());

    const auto handle = CryptDeviceHandle::from_path(container_path.value());
    if (::crypt_header_restore(handle.get(), CRYPT_LUKS2, opened_path.c_str()) < 0)
    {
        throw domain::OperationException("Не удалось восстановить заголовок LUKS2");
    }
}

}