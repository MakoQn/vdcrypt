#include "vdcrypt/application/inspect_volume_use_case.hpp"

#include "vdcrypt/domain/exceptions.hpp"

#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace vdcrypt::application
{

namespace
{

[[nodiscard]] std::string absolute_path(const std::filesystem::path &path)
{
    std::error_code error;
    const auto resolved = std::filesystem::absolute(path, error);
    if (error)
    {
        throw domain::OperationException("Не удалось получить абсолютный путь");
    }

    for (const unsigned char character : resolved.native())
    {
        if (character < 32 || character == 127)
        {
            throw domain::ValidationException("Путь содержит управляющий символ");
        }
    }

    return resolved.string();
}

[[nodiscard]] std::string key_file_field(const CrypttabRequest &request)
{
    if (!request.key_file())
    {
        return "none";
    }

    const auto path = absolute_path(request.key_file()->value());
    if (path.find_first_of(" :\\\"'%$") != std::string::npos)
    {
        throw domain::ValidationException("Путь к ключевому файлу непригоден для crypttab");
    }

    return path;
}

void validate_volume_uuid(std::string_view volume_uuid)
{
    constexpr std::string_view allowed_characters =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

    if (volume_uuid.empty() ||
        volume_uuid.find_first_not_of(allowed_characters) != std::string_view::npos)
    {
        throw domain::OperationException("Недопустимый идентификатор тома LUKS2");
    }
}

[[nodiscard]] std::string make_crypttab_entry(const CrypttabRequest &request,
                                              const std::string &volume_uuid)
{
    const auto &mapper_name = request.mapper_name().value();
    const auto key_file = key_file_field(request);

    return mapper_name + " UUID=" + volume_uuid + " " + key_file + " luks,nofail";
}

[[nodiscard]] std::string escape_unit_name(std::string_view name)
{
    std::string escaped;

    for (const char character : name)
    {
        if (character == '-')
        {
            escaped += "\\x2d";
            continue;
        }

        escaped += character;
    }

    return escaped;
}

[[nodiscard]] std::string quote_unit_path(std::string_view path)
{
    std::string quoted{"\""};

    for (const char character : path)
    {
        if (character == '\\' || character == '"')
        {
            quoted += '\\';
        }

        if (character == '%')
        {
            quoted += '%';
        }

        quoted += character;
    }

    return quoted + '"';
}

[[nodiscard]] std::string loop_dependencies(bool is_loop_device, const std::string &volume_uuid)
{
    if (!is_loop_device)
    {
        return "Wants=modprobe@loop.service\n"
               "After=modprobe@loop.service\n";
    }

    const auto device = "dev-disk-by\\x2duuid-" + escape_unit_name(volume_uuid) + ".device";
    if (device.size() > 255)
    {
        throw domain::OperationException("Слишком длинное имя устройства systemd");
    }

    return "Requires=" + device + "\nAfter=" + device + "\n";
}

[[nodiscard]] std::string make_systemd_unit(const CrypttabRequest &request,
                                            const std::string &volume_uuid)
{
    const auto &name = request.mapper_name().value();
    const auto service = "systemd-cryptsetup@" + escape_unit_name(name) + ".service";
    if (service.size() > 255)
    {
        throw domain::ValidationException("Слишком длинное имя службы systemd");
    }

    const bool is_loop_device = request.container_path().is_loop_device();
    const auto path = is_loop_device ? "/dev/disk/by-uuid/" + volume_uuid
                                     : absolute_path(request.container_path().value());
    const auto quoted_path = quote_unit_path(path);

    std::string unit = "[Unit]\nDescription=Подготовка тома " + name + "\n";
    unit += "DefaultDependencies=no\nAfter=local-fs-pre.target\n";
    unit += "RequiresMountsFor=" + quoted_path + "\n";
    unit += "Before=" + service + " umount.target\nConflicts=umount.target\n";
    unit += loop_dependencies(is_loop_device, volume_uuid);
    unit += "\n[Service]\nType=oneshot\nRemainAfterExit=yes\n";
    unit += is_loop_device ? "ExecStart=/usr/bin/test -b "
                           : "ExecStart=:/usr/sbin/losetup --find --nooverlap -- ";
    unit += quoted_path + "\n\n[Install]\nRequiredBy=" + service + "\n";

    return unit;
}

}

InspectVolumeUseCase::InspectVolumeUseCase(domain::VolumeDiagnosticsPort &volume_diagnostics,
                                           domain::AuditLoggerPort &audit_logger) noexcept
    : volume_diagnostics_(volume_diagnostics), audit_logger_(audit_logger)
{
}

bool InspectVolumeUseCase::is_luks_container(const domain::ContainerPath &container_path) const
{
    return volume_diagnostics_.is_luks_container(container_path);
}

domain::VolumeMetadata
InspectVolumeUseCase::inspect_volume(const domain::ContainerPath &container_path) const
{
    return volume_diagnostics_.inspect_volume(container_path);
}

bool InspectVolumeUseCase::verify_passphrase(const domain::ContainerPath &container_path,
                                             const domain::SecretBytes &passphrase) const
{
    const bool accepted = volume_diagnostics_.verify_passphrase(container_path, passphrase);

    if (!accepted)
    {
        audit_logger_.log_warning("Проверка фразы-пароля завершилась отказом");
        return false;
    }

    audit_logger_.log_information("Фраза-пароль успешно проверена");

    return true;
}

SystemIntegrationConfig
InspectVolumeUseCase::generate_system_integration(const CrypttabRequest &request) const
{
    const auto metadata = inspect_volume(request.container_path());
    const auto &volume_uuid = metadata.volume_uuid();

    validate_volume_uuid(volume_uuid);

    auto crypttab_entry = make_crypttab_entry(request, volume_uuid);
    auto systemd_unit = make_systemd_unit(request, volume_uuid);

    SystemIntegrationConfig configuration{std::move(crypttab_entry), std::move(systemd_unit)};

    audit_logger_.log_information("Сформирована конфигурация системной интеграции контейнера");

    return configuration;
}

}