#include "vdcrypt/presentation/container_command.hpp"

#include <CLI/CLI.hpp>
#include <utility>

namespace vdcrypt::presentation
{

ContainerCommand::ContainerCommand(CLI::App &application, std::string name, std::string description)
    : command_(*application.add_subcommand(std::move(name), std::move(description)))
{
    command_.add_option("--image,image", "Путь к контейнеру")->required();
}

CLI::App &ContainerCommand::options() const noexcept
{
    return command_;
}

domain::ContainerPath ContainerCommand::container_path() const
{
    return domain::ContainerPath{command_.get_option("--image")->as<std::string>()};
}

domain::MapperName ContainerCommand::mapper_name() const
{
    return domain::MapperName{command_.get_option("--mapper")->as<std::string>()};
}

std::optional<std::filesystem::path> ContainerCommand::mount_point() const
{
    if (command_.count("--mount") == 0)
    {
        return std::nullopt;
    }

    const auto path = command_.get_option("--mount")->as<std::string>();
    if (path.empty())
    {
        throw CLI::ValidationError("--mount", "Укажите непустой путь");
    }

    return std::filesystem::path{path};
}

std::optional<domain::KeyFilePath>
ContainerCommand::key_file(const domain::SecretProviderPort &secret_provider) const
{
    if (command_.count("--keyfile") == 0)
    {
        return std::nullopt;
    }

    domain::KeyFilePath path{command_.get_option("--keyfile")->as<std::string>()};
    secret_provider.validate_key_file_permissions(path);

    return path;
}

}