#include "vdcrypt/presentation/create_cli_module.hpp"

#include <CLI/CLI.hpp>
#include <cstdint>
#include <string>
#include <utility>

namespace vdcrypt::presentation
{

namespace
{

[[nodiscard]] domain::KeyDerivationFunction key_derivation_function(const std::string &name)
{
    if (name == "argon2id")
    {
        return domain::KeyDerivationFunction::Argon2id;
    }

    if (name == "argon2i")
    {
        return domain::KeyDerivationFunction::Argon2i;
    }

    if (name == "pbkdf2")
    {
        return domain::KeyDerivationFunction::Pbkdf2;
    }

    throw CLI::ValidationError("--kdf", "Допустимы argon2id, argon2i и pbkdf2");
}

[[nodiscard]] domain::VolumeFormatProfile format_profile(const CLI::App &options)
{
    domain::CipherSpecification cipher{options.get_option("--cipher")->as<std::string>(),
                                       options.get_option("--cipher-mode")->as<std::string>(),
                                       options.get_option("--key-bits")->as<std::uint32_t>()};

    const auto sector_size = options.get_option("--sector-size")->as<std::uint32_t>();
    const auto function = key_derivation_function(options.get_option("--kdf")->as<std::string>());

    return domain::VolumeFormatProfile{std::move(cipher), sector_size, function};
}

}

CreateCliModule::CreateCliModule(application::CreateContainerUseCase &use_case,
                                 domain::SecretProviderPort &secret_provider,
                                 domain::AuditLoggerPort &audit_logger) noexcept
    : use_case_(use_case), secret_provider_(secret_provider), audit_logger_(audit_logger)
{
}

void CreateCliModule::register_commands(CLI::App &application)
{
    const ContainerCommand command{application, "create", "Создать файл-образ LUKS2 с ext4"};
    auto &options = command.options();

    options.add_option("--mapper", "Имя маппера")->required();
    options.add_option("--size", "Размер в МБ, минимум 32")->required();
    options.add_option("--cipher", "Шифр")->default_str("aes");
    options.add_option("--cipher-mode", "Режим шифрования")->default_str("xts-plain64");
    options.add_option("--key-bits", "Длина ключа в битах")->default_str("512");
    options.add_option("--sector-size", "Размер сектора в байтах")->default_str("4096");
    options.add_option("--kdf", "Функция выработки ключа (argon2id, argon2i, pbkdf2)")
        ->default_str("argon2id");

    options.callback([this, command] { create(command); });
}

void CreateCliModule::create(const ContainerCommand &command)
{
    const auto size = command.options().get_option("--size")->as<std::int64_t>();
    const domain::ContainerConfiguration configuration{command.container_path(),
                                                       command.mapper_name(), size};
    const auto profile = format_profile(command.options());

    use_case_.execute(configuration, profile, secret_provider_.read_passphrase("Фраза-пароль: "));
    audit_logger_.log_information("Создан контейнер LUKS2 с файловой системой ext4");
}

}