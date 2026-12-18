#include "vdcrypt/application/open_container_use_case.hpp"

#include "vdcrypt/domain/exceptions.hpp"

namespace vdcrypt::application
{

namespace
{

template <typename Operation, typename Cleanup>
void run_with_rollback(Operation operation, Cleanup cleanup)
{
    try
    {
        operation();
    }
    catch (...)
    {
        try
        {
            cleanup();
        }
        catch (...)
        {
        }

        throw;
    }
}

template <typename Operation>
void open_container(domain::LoopDevicePort &loop_device,
                    const domain::ContainerPath &container_path, Operation operation)
{
    if (container_path.is_loop_device())
    {
        operation(container_path);
        return;
    }

    if (loop_device.find_loop_for_image(container_path))
    {
        throw domain::OperationException("Контейнер уже подключён к loop-устройству");
    }

    const auto loop_path = loop_device.attach_image(container_path);

    run_with_rollback([&] { operation(loop_path); }, [&] { loop_device.detach_loop(loop_path); });
}

void mount_if_requested(const OpenContainerRequest &request, domain::FileSystemPort &file_system,
                        domain::VolumeBackendPort &volume_backend)
{
    if (!request.mount_point())
    {
        return;
    }

    run_with_rollback([&]
                      { file_system.mount_mapper(request.mapper_name(), *request.mount_point()); },
                      [&] { volume_backend.deactivate_container(request.mapper_name()); });
}

}

OpenContainerUseCase::OpenContainerUseCase(domain::LoopDevicePort &loop_device,
                                           domain::VolumeBackendPort &volume_backend,
                                           domain::FileSystemPort &file_system) noexcept
    : loop_device_(loop_device), volume_backend_(volume_backend), file_system_(file_system)
{
}

void OpenContainerUseCase::open_with_passphrase(const OpenContainerRequest &request,
                                                const domain::SecretBytes &passphrase)
{
    open_container(loop_device_, request.container_path(),
                   [&](const domain::ContainerPath &path)
                   {
                       volume_backend_.activate_by_passphrase(path, request.mapper_name(),
                                                              passphrase);
                       mount_if_requested(request, file_system_, volume_backend_);
                   });
}

void OpenContainerUseCase::open_with_key_file(const OpenContainerRequest &request,
                                              const domain::KeyFilePath &key_file)
{
    open_container(loop_device_, request.container_path(),
                   [&](const domain::ContainerPath &path)
                   {
                       volume_backend_.activate_by_key_file(path, request.mapper_name(), key_file);
                       mount_if_requested(request, file_system_, volume_backend_);
                   });
}

}