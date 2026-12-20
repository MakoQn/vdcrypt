#include "vdcrypt/presentation/cli_router.hpp"

#include "vdcrypt/domain/exceptions.hpp"

#include <CLI/CLI.hpp>
#include <exception>
#include <iostream>
#include <utility>

namespace vdcrypt::presentation
{

int CliExitException::exit_code() const noexcept
{
    return 1;
}

CliRouter::CliRouter(std::vector<std::unique_ptr<CliCommandModule>> modules,
                     domain::AuditLoggerPort &audit_logger) noexcept
    : modules_(std::move(modules)), audit_logger_(audit_logger)
{
}

int CliRouter::parse(int argument_count, char **argument_values)
{
    CLI::App application{"Управление контейнерами LUKS2"};
    application.set_version_flag("--version", "0.1.0");
    application.require_subcommand(1);

    for (const auto &module : modules_)
    {
        module->register_commands(application);
    }

    try
    {
        application.parse(argument_count, argument_values);
        return 0;
    }
    catch (const CLI::ExtrasError &error)
    {
        std::cerr << "Переданы лишние аргументы. Используйте vdcrypt --help.\n";
        return error.get_exit_code();
    }
    catch (const CLI::ParseError &error)
    {
        return application.exit(error);
    }
}

int CliRouter::run(int argument_count, char **argument_values)
{
    try
    {
        return parse(argument_count, argument_values);
    }
    catch (const CliExitException &result)
    {
        return result.exit_code();
    }
    catch (const domain::DomainException &error)
    {
        audit_logger_.log_error(error.what());
        std::cerr << error.what() << '\n';
        return 1;
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 2;
    }
}

}