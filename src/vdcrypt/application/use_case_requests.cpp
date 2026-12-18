#include "vdcrypt/application/use_case_requests.hpp"

#include "vdcrypt/domain/exceptions.hpp"

#include <utility>

namespace vdcrypt::application
{

namespace
{

void validate_target(const domain::ContainerPath &container_path,
                     const domain::MapperName &mapper_name)
{
    if (container_path.value().empty() || mapper_name.value().empty())
    {
        throw domain::ValidationException("Необходимо указать путь к контейнеру и имя маппера");
    }
}

void validate_mount_point(const std::optional<std::filesystem::path> &mount_point)
{
    if (!mount_point)
    {
        return;
    }

    if (mount_point->empty() || mount_point->native().contains('\0'))
    {
        throw domain::ValidationException("Точка монтирования пуста или содержит нулевой байт");
    }
}

}

OpenContainerRequest::OpenContainerRequest(domain::ContainerPath container_path,
                                           domain::MapperName mapper_name,
                                           std::optional<std::filesystem::path> mount_point)
    : container_path_(std::move(container_path)), mapper_name_(std::move(mapper_name)),
      mount_point_(std::move(mount_point))
{
    validate_target(container_path_, mapper_name_);
    validate_mount_point(mount_point_);
}

const domain::ContainerPath &OpenContainerRequest::container_path() const noexcept
{
    return container_path_;
}

const domain::MapperName &OpenContainerRequest::mapper_name() const noexcept
{
    return mapper_name_;
}

const std::optional<std::filesystem::path> &OpenContainerRequest::mount_point() const noexcept
{
    return mount_point_;
}

CrypttabRequest::CrypttabRequest(domain::ContainerPath container_path,
                                 domain::MapperName mapper_name,
                                 std::optional<domain::KeyFilePath> key_file)
    : container_path_(std::move(container_path)), mapper_name_(std::move(mapper_name)),
      key_file_(std::move(key_file))
{
    validate_target(container_path_, mapper_name_);

    if (key_file_ && key_file_->value().empty())
    {
        throw domain::ValidationException("Путь к ключевому файлу не может быть пустым");
    }
}

const domain::ContainerPath &CrypttabRequest::container_path() const noexcept
{
    return container_path_;
}

const domain::MapperName &CrypttabRequest::mapper_name() const noexcept
{
    return mapper_name_;
}

const std::optional<domain::KeyFilePath> &CrypttabRequest::key_file() const noexcept
{
    return key_file_;
}

SystemIntegrationConfig::SystemIntegrationConfig(std::string crypttab_entry,
                                                 std::string systemd_unit)
    : crypttab_entry_(std::move(crypttab_entry)), systemd_unit_(std::move(systemd_unit))
{
    if (crypttab_entry_.empty() || systemd_unit_.empty())
    {
        throw domain::ValidationException("Конфигурация системной интеграции не может быть пустой");
    }
}

const std::string &SystemIntegrationConfig::crypttab_entry() const noexcept
{
    return crypttab_entry_;
}

const std::string &SystemIntegrationConfig::systemd_unit() const noexcept
{
    return systemd_unit_;
}

}