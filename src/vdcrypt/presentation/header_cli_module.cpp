#include "vdcrypt/presentation/header_cli_module.hpp"

#include <CLI/CLI.hpp>
#include <iostream>
#include <string>

namespace vdcrypt::presentation
{

HeaderCliModule::HeaderCliModule(application::HeaderBackupUseCase &use_case,
                                 domain::AuditLoggerPort &audit_logger) noexcept
    : use_case_(use_case), audit_logger_(audit_logger)
{
}

void HeaderCliModule::register_commands(CLI::App &application)
{
    const ContainerCommand backup{application, "backup", "Сохранить заголовок LUKS2"};
    backup.options().add_option("--output", "Путь к новой резервной копии")->required();
    backup.options().callback([this, backup] { save_header(backup); });

    const ContainerCommand restore{application, "restore", "Восстановить заголовок LUKS2"};
    restore.options().add_option("--input", "Путь к резервной копии")->required();
    restore.options().callback([this, restore] { restore_header(restore); });
}

void HeaderCliModule::save_header(const ContainerCommand &command)
{
    const auto output = command.options().get_option("--output")->as<std::string>();
    std::cout << use_case_.backup_header(command.container_path(), output) << '\n';
}

void HeaderCliModule::restore_header(const ContainerCommand &command)
{
    const auto path = command.container_path();
    const auto input = command.options().get_option("--input")->as<std::string>();

    audit_logger_.log_information("Запрошено восстановление заголовка LUKS2");
    std::cout << use_case_.restore_header(path, input) << '\n';
}

}