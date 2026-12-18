#include "vdcrypt/application/create_container_use_case.hpp"

#include <type_traits>
#include <utility>

namespace vdcrypt::application
{

namespace
{

template <typename Action> class Rollback final
{
  public:
    explicit Rollback(Action action) noexcept : action_(std::move(action))
    {
        static_assert(std::is_nothrow_move_constructible_v<Action>);
    }

    Rollback(const Rollback &) = delete;
    Rollback &operator=(const Rollback &) = delete;
    Rollback(Rollback &&) = delete;
    Rollback &operator=(Rollback &&) = delete;

    ~Rollback() noexcept
    {
        if (!pending_)
        {
            return;
        }

        try
        {
            action_();
        }
        catch (...)
        {
        }
    }

    void release() noexcept
    {
        pending_ = false;
    }

  private:
    Action action_;
    bool pending_ = true;
};

}

CreateContainerUseCase::CreateContainerUseCase(domain::FileSystemPort &file_system,
                                               domain::LoopDevicePort &loop_device,
                                               domain::VolumeBackendPort &volume_backend) noexcept
    : file_system_(file_system), loop_device_(loop_device), volume_backend_(volume_backend)
{
}

void CreateContainerUseCase::execute(const domain::ContainerConfiguration &configuration,
                                     const domain::VolumeFormatProfile &format_profile,
                                     const domain::SecretBytes &initial_passphrase)
{
    const auto &image_path = configuration.container_path();
    const auto &mapper_name = configuration.mapper_name();

    file_system_.create_image_file(configuration);
    Rollback image_rollback{[&] { file_system_.remove_image_file(image_path); }};

    const auto loop_path = loop_device_.attach_image(image_path);
    Rollback loop_rollback{[&] { loop_device_.detach_loop(loop_path); }};

    volume_backend_.format_container(loop_path, format_profile, initial_passphrase);
    volume_backend_.activate_by_passphrase(loop_path, mapper_name, initial_passphrase);
    Rollback mapper_rollback{[&] { volume_backend_.deactivate_container(mapper_name); }};

    file_system_.format_ext4(mapper_name);

    volume_backend_.deactivate_container(mapper_name);
    mapper_rollback.release();

    loop_device_.detach_loop(loop_path);
    loop_rollback.release();
    image_rollback.release();
}

}