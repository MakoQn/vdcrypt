#include "vdcrypt/infrastructure/linux_filesystem_adapter.hpp"

#include "vdcrypt/infrastructure/file_descriptor_guard.hpp"
#include "vdcrypt/infrastructure/signal_handler.hpp"

#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <limits>
#include <string>
#include <sys/mount.h>
#include <sys/wait.h>
#include <system_error>
#include <unistd.h>

namespace vdcrypt::infrastructure
{

namespace
{

[[nodiscard]] off_t image_size_bytes(const domain::ContainerConfiguration &configuration)
{
    constexpr off_t bytes_per_megabyte = 1024 * 1024;
    if (configuration.size_megabytes() > std::numeric_limits<off_t>::max() / bytes_per_megabyte)
    {
        throw domain::OperationException("Размер файла-образа превышает допустимый предел");
    }

    return static_cast<off_t>(configuration.size_megabytes()) * bytes_per_megabyte;
}

void check_allocation(const std::filesystem::path &path, int allocation_error)
{
    if (allocation_error == 0 && !SignalHandler::is_interrupted())
    {
        return;
    }

    int result;
    do
    {
        result = ::unlink(path.c_str());
    } while (result == -1 && errno == EINTR);

    if (result != 0)
    {
        throw domain::OperationException("Не удалось удалить недосозданный файл-образ");
    }

    SignalHandler::throw_if_interrupted();

    const auto reason = std::generic_category().message(allocation_error);
    throw domain::OperationException("Ошибка posix_fallocate (" + reason + ")");
}

[[nodiscard]] std::string mapper_device(const domain::MapperName &mapper_name)
{
    return "/dev/mapper/" + mapper_name.value();
}

void wait_for_formatter(pid_t process_identifier)
{
    int status = 0;
    while (true)
    {
        if (SignalHandler::is_interrupted())
        {
            static_cast<void>(::kill(process_identifier, SIGTERM));
        }

        const auto result = ::waitpid(process_identifier, &status, 0);
        if (result == process_identifier)
        {
            break;
        }

        if (result < 0 && errno != EINTR)
        {
            throw domain::OperationException("Не удалось дождаться завершения mkfs.ext4");
        }
    }

    SignalHandler::throw_if_interrupted();

    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
    {
        throw domain::OperationException("Не удалось создать файловую систему ext4");
    }
}

}

void LinuxFileSystemAdapter::create_image_file(const domain::ContainerConfiguration &configuration)
{
    if (configuration.container_path().is_loop_device())
    {
        throw domain::OperationException("Нельзя создать файл-образ поверх loop-устройства");
    }

    SignalHandler::throw_if_interrupted();

    const auto &path = configuration.container_path().value();
    const auto size_bytes = image_size_bytes(configuration);
    constexpr int flags = O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC;

    FileDescriptorGuard file_descriptor{::open(path.c_str(), flags, 0600)};
    if (!file_descriptor.is_valid())
    {
        throw domain::OperationException("Не удалось создать файл-образ");
    }

    const int error_number = ::posix_fallocate(file_descriptor.get(), 0, size_bytes);
    check_allocation(path, error_number);
}

void LinuxFileSystemAdapter::remove_image_file(const domain::ContainerPath &image_path) noexcept
{
    if (image_path.is_loop_device())
    {
        return;
    }

    std::error_code error;
    const auto status = std::filesystem::symlink_status(image_path.value(), error);
    if (!error && std::filesystem::is_regular_file(status))
    {
        std::filesystem::remove(image_path.value(), error);
    }
}

void LinuxFileSystemAdapter::format_ext4(const domain::MapperName &mapper_name)
{
    SignalHandler::throw_if_interrupted();

    auto device = mapper_device(mapper_name);
    char program[] = "mkfs.ext4";
    char force[] = "-F";
    char quiet[] = "-q";
    char *arguments[] = {program, force, quiet, device.data(), nullptr};

    const auto process_identifier = ::fork();
    if (process_identifier < 0)
    {
        throw domain::OperationException("Не удалось создать процесс для mkfs.ext4");
    }

    if (process_identifier == 0)
    {
        ::execvp(program, arguments);
        ::_exit(127);
    }

    wait_for_formatter(process_identifier);
}

void LinuxFileSystemAdapter::mount_mapper(const domain::MapperName &mapper_name,
                                          const std::filesystem::path &mount_point)
{
    std::error_code error;
    if (mount_point.native().contains('\0') || !std::filesystem::is_directory(mount_point, error))
    {
        throw domain::OperationException("Точка монтирования должна быть существующим каталогом");
    }

    const auto device = mapper_device(mapper_name);

    SignalHandler::throw_if_interrupted();

    if (::mount(device.c_str(), mount_point.c_str(), "ext4", 0, nullptr) != 0)
    {
        SignalHandler::throw_if_interrupted();
        throw domain::OperationException("Не удалось смонтировать файловую систему ext4");
    }

    if (SignalHandler::is_interrupted())
    {
        unmount_path(mount_point);
        SignalHandler::throw_if_interrupted();
    }
}

void LinuxFileSystemAdapter::unmount_path(const std::filesystem::path &mount_point)
{
    if (mount_point.native().contains('\0'))
    {
        throw domain::OperationException("Недопустимый путь к точке монтирования");
    }

    int result;
    do
    {
        result = ::umount2(mount_point.c_str(), 0);
    } while (result == -1 && errno == EINTR);

    if (result != 0)
    {
        throw domain::OperationException("Не удалось размонтировать файловую систему");
    }
}

}