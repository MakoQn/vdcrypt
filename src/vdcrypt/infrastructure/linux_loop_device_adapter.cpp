#include "vdcrypt/infrastructure/linux_loop_device_adapter.hpp"

#include "vdcrypt/infrastructure/file_descriptor_guard.hpp"
#include "vdcrypt/infrastructure/signal_handler.hpp"

#include <cerrno>
#include <fcntl.h>
#include <fstream>
#include <linux/loop.h>
#include <string>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <system_error>
#include <utility>

namespace vdcrypt::infrastructure
{

namespace
{

[[nodiscard]] FileDescriptorGuard open_required(const std::filesystem::path &path)
{
    int descriptor;
    do
    {
        descriptor = ::open(path.c_str(), O_RDWR | O_CLOEXEC);
    } while (descriptor == -1 && errno == EINTR);

    FileDescriptorGuard file_descriptor{descriptor};
    if (!file_descriptor.is_valid())
    {
        const int error_number = errno;
        throw domain::OperationException("Не удалось открыть " + path.string() + " (" +
                                         std::generic_category().message(error_number) + ")");
    }

    return file_descriptor;
}

[[nodiscard]] FileDescriptorGuard open_image(const domain::ContainerPath &image_path)
{
    std::error_code error;
    if (image_path.is_loop_device() || !std::filesystem::is_regular_file(image_path.value(), error))
    {
        throw domain::OperationException("Ожидался путь к существующему обычному файлу-образу");
    }

    auto file_descriptor = open_required(image_path.value());
    struct stat status{};
    if (::fstat(file_descriptor.get(), &status) != 0 || !S_ISREG(status.st_mode))
    {
        throw domain::OperationException("Открытый файл нельзя использовать как образ");
    }

    return file_descriptor;
}

void clear_loop(int file_descriptor)
{
    int result;
    do
    {
        result = ::ioctl(file_descriptor, LOOP_CLR_FD, 0);
    } while (result == -1 && errno == EINTR);

    if (result < 0)
    {
        throw domain::OperationException("Не удалось отключить loop-устройство");
    }
}

[[nodiscard]] std::optional<domain::ContainerPath> attachment_failure(const char *operation,
                                                                      int error_number)
{
    SignalHandler::throw_if_interrupted();

    if (error_number == EBUSY)
    {
        return std::nullopt;
    }

    throw domain::OperationException(std::string{operation} + " (" +
                                     std::generic_category().message(error_number) + ")");
}

[[nodiscard]] std::optional<domain::ContainerPath> try_attach(int control_file_descriptor,
                                                              int image_file_descriptor)
{
    const int number = ::ioctl(control_file_descriptor, LOOP_CTL_GET_FREE, 0);
    if (number < 0)
    {
        return attachment_failure("LOOP_CTL_GET_FREE", errno);
    }

    domain::ContainerPath loop_path{"/dev/loop" + std::to_string(number)};
    FileDescriptorGuard device{::open(loop_path.value().c_str(), O_RDWR | O_CLOEXEC)};
    if (!device.is_valid())
    {
        return attachment_failure("Не удалось открыть loop-устройство", errno);
    }

    if (::ioctl(device.get(), LOOP_SET_FD, image_file_descriptor) < 0)
    {
        return attachment_failure("LOOP_SET_FD", errno);
    }

    loop_info64 status{};
    status.lo_flags = 0;
    if (::ioctl(device.get(), LOOP_SET_STATUS64, &status) < 0)
    {
        const int error_number = errno;
        clear_loop(device.get());
        return attachment_failure("LOOP_SET_STATUS64", error_number);
    }

    return loop_path;
}

void check_attachment(LinuxLoopDeviceAdapter &adapter,
                      const std::optional<domain::ContainerPath> &loop_path)
{
    try
    {
        SignalHandler::throw_if_interrupted();
    }
    catch (const domain::OperationException &)
    {
        if (loop_path)
        {
            adapter.detach_loop(*loop_path);
        }

        throw;
    }
}

[[nodiscard]] bool matches_image(const std::filesystem::path &directory,
                                 const std::filesystem::path &canonical_image)
{
    const auto backing_file = directory / "loop" / "backing_file";
    std::ifstream input{backing_file};
    std::string path;

    if (!std::getline(input, path))
    {
        if (input.eof() || !std::filesystem::exists(backing_file))
        {
            return false;
        }

        throw domain::OperationException("Не удалось прочитать путь к файлу-образу в sysfs");
    }

    return !path.empty() && std::filesystem::weakly_canonical(path) == canonical_image;
}

[[nodiscard]] std::optional<domain::ContainerPath>
scan_loop_devices(const std::filesystem::path &canonical_image)
{
    for (const auto &entry : std::filesystem::directory_iterator{"/sys/block"})
    {
        const auto directory_name = entry.path().filename().string();
        if (directory_name.starts_with("loop") && matches_image(entry.path(), canonical_image))
        {
            return domain::ContainerPath{"/dev/" + directory_name};
        }
    }

    return std::nullopt;
}

}

domain::ContainerPath LinuxLoopDeviceAdapter::attach_image(const domain::ContainerPath &image_path)
{
    SignalHandler::throw_if_interrupted();

    const auto image = open_image(image_path);
    const auto control = open_required("/dev/loop-control");

    for (int attempt = 0; attempt < 3; ++attempt)
    {
        SignalHandler::throw_if_interrupted();

        auto result = try_attach(control.get(), image.get());
        check_attachment(*this, result);

        if (result)
        {
            return std::move(*result);
        }
    }

    throw domain::OperationException("Loop-устройство занято после трёх попыток подключения");
}

void LinuxLoopDeviceAdapter::detach_loop(const domain::ContainerPath &loop_path)
{
    if (!loop_path.is_loop_device())
    {
        throw domain::OperationException("Ожидался путь к loop-устройству");
    }

    const auto device = open_required(loop_path.value());
    clear_loop(device.get());
}

std::optional<domain::ContainerPath>
LinuxLoopDeviceAdapter::find_loop_for_image(const domain::ContainerPath &image_path) const
{
    std::error_code error;
    const auto canonical_image = std::filesystem::canonical(image_path.value(), error);
    if (error == std::errc::no_such_file_or_directory || error == std::errc::not_a_directory)
    {
        return std::nullopt;
    }

    if (error)
    {
        throw domain::OperationException("Не удалось определить путь к файлу-образу");
    }

    try
    {
        return scan_loop_devices(canonical_image);
    }
    catch (const std::filesystem::filesystem_error &failure)
    {
        throw domain::OperationException(failure.what());
    }
}

}