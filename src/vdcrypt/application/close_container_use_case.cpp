#include "vdcrypt/application/close_container_use_case.hpp"

namespace vdcrypt::application
{

CloseContainerUseCase::CloseContainerUseCase(domain::FileSystemPort &file_system,
                                             domain::VolumeBackendPort &volume_backend,
                                             domain::LoopDevicePort &loop_device) noexcept
    : file_system_(file_system), volume_backend_(volume_backend), loop_device_(loop_device)
{
}

void CloseContainerUseCase::execute(const domain::ContainerPath &container_path,
                                    const domain::MapperName &mapper_name,
                                    const std::optional<std::filesystem::path> &mount_point)
{
    if (mount_point)
    {
        file_system_.unmount_path(*mount_point);
    }

    volume_backend_.deactivate_container(mapper_name);

    if (container_path.is_loop_device())
    {
        loop_device_.detach_loop(container_path);
        return;
    }

    const auto loop_path = loop_device_.find_loop_for_image(container_path);
    if (loop_path)
    {
        loop_device_.detach_loop(*loop_path);
    }
}

}