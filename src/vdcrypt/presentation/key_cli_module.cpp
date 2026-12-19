#include "vdcrypt/presentation/key_cli_module.hpp"

#include <CLI/CLI.hpp>
#include <charconv>
#include <cstddef>
#include <iostream>
#include <string>
#include <system_error>

namespace vdcrypt::presentation
{

namespace
{

[[nodiscard]] std::size_t slot_number(const CLI::App &options)
{
    const auto text = options.get_option("--slot")->as<std::string>();
    const auto *end = text.data() + text.size();
    std::size_t number = 0;

    const auto [position, error] = std::from_chars(text.data(), end, number);
    if (error != std::errc{} || position != end)
    {
        throw CLI::ValidationError("--slot", "Нужен целый неотрицательный номер ключевого слота");
    }

    return number;
}

}

KeyCliModule::KeyCliModule(application::ManageKeySlotsUseCase &use_case,
                           domain::SecretProviderPort &secret_provider,
                           domain::AuditLoggerPort &audit_logger) noexcept
    : use_case_(use_case), secret_provider_(secret_provider), audit_logger_(audit_logger)
{
}

void KeyCliModule::register_commands(CLI::App &application)
{
    const ContainerCommand addition{application, "key-add", "Добавить ключевой слот"};
    addition.options().add_option("--keyfile", "Путь к новому ключевому файлу");
    addition.options().callback([this, addition] { std::cout << add_slot(addition) << '\n'; });

    const ContainerCommand change{application, "key-change", "Заменить фразу-пароль"};
    change.options().callback([this, change] { change_passphrase(change); });

    const ContainerCommand removal{application, "key-remove", "Удалить ключевой слот"};
    removal.options().add_option("--slot", "Номер ключевого слота")->required();
    removal.options().callback([this, removal] { remove(removal); });
}

std::size_t KeyCliModule::add_slot(const ContainerCommand &command)
{
    const auto path = command.container_path();
    const auto current = secret_provider_.read_passphrase("Действующая фраза-пароль: ");
    const auto key_file = command.key_file(secret_provider_);

    if (key_file)
    {
        return use_case_.add_key_file_slot(path, current, *key_file);
    }

    const auto replacement = secret_provider_.read_passphrase("Новая фраза-пароль: ");
    return use_case_.add_passphrase_slot(path, current, replacement);
}

void KeyCliModule::change_passphrase(const ContainerCommand &command)
{
    const auto path = command.container_path();
    const auto current = secret_provider_.read_passphrase("Действующая фраза-пароль: ");
    const auto replacement = secret_provider_.read_passphrase("Новая фраза-пароль: ");

    use_case_.change_passphrase(path, current, replacement);
}

void KeyCliModule::remove(const ContainerCommand &command)
{
    const auto path = command.container_path();
    const auto number = slot_number(command.options());

    audit_logger_.log_information("Запрошено удаление ключевого слота");
    use_case_.remove_key_slot(path, number);
}

}