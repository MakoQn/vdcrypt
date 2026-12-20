#include "vdcrypt/presentation/open_cli_module.hpp"

#include "vdcrypt/application/use_case_requests.hpp"

#include <CLI/CLI.hpp>

namespace vdcrypt::presentation
{

OpenCliModule::OpenCliModule(application::OpenContainerUseCase &use_case,
                             domain::SecretProviderPort &secret_provider,
                             domain::AuditLoggerPort &audit_logger) noexcept
    : use_case_(use_case), secret_provider_(secret_provider), audit_logger_(audit_logger)
{
}

void OpenCliModule::register_commands(CLI::App &application)
{
    const ContainerCommand command{application, "open", "Открыть контейнер LUKS2"};
    auto &options = command.options();

    options.add_option("--mapper", "Имя маппера")->required();
    options.add_option("--mount", "Точка монтирования");
    options.add_option("--keyfile", "Путь к ключевому файлу");

    options.callback([this, command] { open(command); });
}

void OpenCliModule::open(const ContainerCommand &command)
{
    const application::OpenContainerRequest request{command.container_path(), command.mapper_name(),
                                                    command.mount_point()};
    const auto key_file = command.key_file(secret_provider_);

    if (key_file)
    {
        use_case_.open_with_key_file(request, *key_file);
        audit_logger_.log_information("Контейнер открыт с помощью ключевого файла");
        return;
    }

    use_case_.open_with_passphrase(request, secret_provider_.read_passphrase("Фраза-пароль: "));
    audit_logger_.log_information("Контейнер открыт с помощью фразы-пароля");
}

}