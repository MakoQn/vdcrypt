#include "vdcrypt/presentation/diagnostics_cli_module.hpp"

#include "vdcrypt/application/use_case_requests.hpp"

#include <CLI/CLI.hpp>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace vdcrypt::presentation
{

namespace
{

[[nodiscard]] std::string_view function_name(domain::KeyDerivationFunction function)
{
    switch (function)
    {
    case domain::KeyDerivationFunction::Argon2id:
        return "argon2id";
    case domain::KeyDerivationFunction::Argon2i:
        return "argon2i";
    case domain::KeyDerivationFunction::Pbkdf2:
        return "pbkdf2";
    }

    throw domain::OperationException("Неизвестная функция выработки ключа");
}

void print_metadata(const domain::VolumeMetadata &metadata)
{
    const auto &profile = metadata.format_profile();
    const auto &cipher = profile.cipher_specification();

    std::cout << "UUID:             " << metadata.volume_uuid() << '\n'
              << "Cipher:           " << cipher.cipher_name() << '\n'
              << "Cipher mode:      " << cipher.cipher_mode() << '\n'
              << "Key size:         " << cipher.key_size_bits() << " bits\n"
              << "Sector size:      " << profile.sector_size_bytes() << " bytes\n"
              << "KDF:              " << function_name(profile.key_derivation_function()) << '\n'
              << "Active key slots:";

    for (const auto number : metadata.active_key_slots())
    {
        std::cout << ' ' << number;
    }

    std::cout << '\n';
}

void print_result(bool accepted, std::string_view positive, std::string_view negative)
{
    std::cout << (accepted ? positive : negative) << '\n';
    if (!accepted)
    {
        throw CliExitException{};
    }
}

void write_unit(const std::string &path, const std::string &unit)
{
    std::ofstream output{path, std::ios::out | std::ios::noreplace};
    if (!output)
    {
        throw std::runtime_error("Не удалось создать новый файл службы systemd");
    }

    output << unit;
    output.close();
    if (!output)
    {
        throw std::runtime_error("Не удалось записать файл службы systemd целиком");
    }
}

}

DiagnosticsCliModule::DiagnosticsCliModule(application::InspectVolumeUseCase &use_case,
                                           domain::SecretProviderPort &secret_provider,
                                           domain::AuditLoggerPort &audit_logger) noexcept
    : use_case_(use_case), secret_provider_(secret_provider), audit_logger_(audit_logger)
{
}

void DiagnosticsCliModule::register_commands(CLI::App &application)
{
    const ContainerCommand detection{application, "is-luks", "Проверить наличие заголовка LUKS2"};
    detection.options().callback([this, detection] { detect(detection); });

    const ContainerCommand information{application, "info", "Показать метаданные тома"};
    information.options().callback([this, information] { inspect(information); });

    const ContainerCommand verification{application, "verify", "Проверить фразу-пароль"};
    verification.options().callback([this, verification] { verify(verification); });

    const ContainerCommand integration{application, "crypttab", "Сформировать запись и службу"};
    auto &options = integration.options();
    options.add_option("--mapper", "Имя маппера")->required();
    options.add_option("--keyfile", "Путь к ключевому файлу");
    options.add_option("--unit-output", "Путь к новому файлу службы systemd");

    options.callback([this, integration] { generate(integration); });
}

void DiagnosticsCliModule::detect(const ContainerCommand &command)
{
    const bool found = use_case_.is_luks_container(command.container_path());
    audit_logger_.log_information("Выполнена проверка наличия заголовка LUKS2");

    print_result(found, "Обнаружен заголовок LUKS2", "Заголовок LUKS2 не обнаружен");
}

void DiagnosticsCliModule::inspect(const ContainerCommand &command)
{
    print_metadata(use_case_.inspect_volume(command.container_path()));
    audit_logger_.log_information("Прочитаны метаданные тома LUKS2");
}

void DiagnosticsCliModule::verify(const ContainerCommand &command)
{
    const auto path = command.container_path();
    const auto passphrase = secret_provider_.read_passphrase("Фраза-пароль: ");
    const bool accepted = use_case_.verify_passphrase(path, passphrase);

    print_result(accepted, "Фраза-пароль принята", "Фраза-пароль отклонена");
}

void DiagnosticsCliModule::generate(const ContainerCommand &command)
{
    const application::CrypttabRequest request{command.container_path(), command.mapper_name(),
                                               command.key_file(secret_provider_)};
    const auto configuration = use_case_.generate_system_integration(request);
    std::cout << configuration.crypttab_entry() << std::endl;

    const auto &options = command.options();
    if (options.count("--unit-output") == 0)
    {
        std::cout << configuration.systemd_unit();
        return;
    }

    const auto path = options.get_option("--unit-output")->as<std::string>();
    write_unit(path, configuration.systemd_unit());
}

}