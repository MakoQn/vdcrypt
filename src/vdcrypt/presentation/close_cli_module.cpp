#include "vdcrypt/presentation/close_cli_module.hpp"

#include <CLI/CLI.hpp>

namespace vdcrypt::presentation
{

CloseCliModule::CloseCliModule(application::CloseContainerUseCase &use_case,
                               domain::AuditLoggerPort &audit_logger) noexcept
    : use_case_(use_case), audit_logger_(audit_logger)
{
}

void CloseCliModule::register_commands(CLI::App &application)
{
    const ContainerCommand command{application, "close", "Закрыть контейнер LUKS2"};
    auto &options = command.options();

    options.add_option("--mapper", "Имя маппера")->required();
    options.add_option("--mount", "Точка монтирования");

    options.callback([this, command] { close(command); });
}

void CloseCliModule::close(const ContainerCommand &command)
{
    use_case_.execute(command.container_path(), command.mapper_name(), command.mount_point());
    audit_logger_.log_information("Контейнер закрыт");
}

}