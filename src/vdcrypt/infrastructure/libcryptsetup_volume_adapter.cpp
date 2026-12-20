#include "vdcrypt/infrastructure/libcryptsetup_volume_adapter.hpp"

#include "vdcrypt/infrastructure/crypt_device_handle.hpp"
#include "vdcrypt/infrastructure/file_descriptor_guard.hpp"
#include "vdcrypt/infrastructure/signal_handler.hpp"

#include <fcntl.h>
#include <libcryptsetup.h>
#include <string>

namespace vdcrypt::infrastructure
{

namespace
{

[[nodiscard]] crypt_pbkdf_type derivation_parameters(domain::KeyDerivationFunction function)
{
    const auto *defaults = ::crypt_get_pbkdf_default(CRYPT_LUKS2);
    if (defaults == nullptr)
    {
        throw domain::OperationException("Недоступны параметры выработки ключа LUKS2");
    }

    auto parameters = *defaults;
    if (function == domain::KeyDerivationFunction::Pbkdf2)
    {
        parameters.type = CRYPT_KDF_PBKDF2;
        parameters.max_memory_kb = 0;
        parameters.parallel_threads = 0;
        return parameters;
    }

    const bool use_argon2i = function == domain::KeyDerivationFunction::Argon2i;
    parameters.type = use_argon2i ? CRYPT_KDF_ARGON2I : CRYPT_KDF_ARGON2ID;
    if (parameters.max_memory_kb == 0 || parameters.parallel_threads == 0)
    {
        const auto *algorithm = ::crypt_get_pbkdf_type_params(parameters.type);
        if (algorithm == nullptr)
        {
            throw domain::OperationException("Недоступны параметры Argon2");
        }

        return *algorithm;
    }

    return parameters;
}

void format_luks2(crypt_device *device, const domain::VolumeFormatProfile &profile)
{
    const auto &cipher = profile.cipher_specification();
    if (cipher.cipher_name().contains('\0') || cipher.cipher_mode().contains('\0'))
    {
        throw domain::OperationException("Недопустимое имя шифра или режима шифрования");
    }

    const auto derivation = derivation_parameters(profile.key_derivation_function());
    if (::crypt_set_pbkdf_type(device, &derivation) < 0)
    {
        throw domain::OperationException("Не удалось задать параметры выработки ключа");
    }

    crypt_params_luks2 parameters{};
    parameters.sector_size = profile.sector_size_bytes();
    parameters.pbkdf = &derivation;

    const int result = ::crypt_format(device, CRYPT_LUKS2, cipher.cipher_name().c_str(),
                                      cipher.cipher_mode().c_str(), nullptr, nullptr,
                                      cipher.key_size_bits() / 8U, &parameters);
    if (result < 0)
    {
        SignalHandler::throw_if_interrupted();
        throw domain::OperationException("Не удалось отформатировать контейнер LUKS2");
    }
}

void check_activation(crypt_device *device, const domain::MapperName &mapper_name, int result)
{
    try
    {
        SignalHandler::throw_if_interrupted();
    }
    catch (const domain::OperationException &)
    {
        if (result >= 0 && ::crypt_deactivate(device, mapper_name.value().c_str()) < 0)
        {
            throw domain::OperationException("Не удалось отменить активацию маппера после SIGINT");
        }

        throw;
    }
}

}

LibcryptsetupVolumeAdapter::LibcryptsetupVolumeAdapter(
    const domain::SecretProviderPort &secret_provider) noexcept
    : secret_provider_(secret_provider)
{
}

void LibcryptsetupVolumeAdapter::format_container(const domain::ContainerPath &container_path,
                                                  const domain::VolumeFormatProfile &profile,
                                                  const domain::SecretBytes &passphrase)
{
    const auto bytes = passphrase.bytes();
    if (bytes.empty())
    {
        throw domain::OperationException("Нельзя форматировать том с пустой фразой-паролем");
    }

    SignalHandler::throw_if_interrupted();

    const auto handle = CryptDeviceHandle::from_path(container_path.value());
    format_luks2(handle.get(), profile);

    SignalHandler::throw_if_interrupted();

    const int slot = ::crypt_keyslot_add_by_volume_key(handle.get(), CRYPT_ANY_SLOT, nullptr, 0,
                                                       reinterpret_cast<const char *>(bytes.data()),
                                                       bytes.size_bytes());

    SignalHandler::throw_if_interrupted();

    if (slot < 0)
    {
        throw domain::OperationException("Том отформатирован, но первый ключевой слот не создан");
    }
}

void LibcryptsetupVolumeAdapter::activate_by_passphrase(const domain::ContainerPath &container_path,
                                                        const domain::MapperName &mapper_name,
                                                        const domain::SecretBytes &passphrase)
{
    SignalHandler::throw_if_interrupted();

    const auto handle = CryptDeviceHandle::load_luks2(container_path.value());
    const auto bytes = passphrase.bytes();

    SignalHandler::throw_if_interrupted();

    const int result = ::crypt_activate_by_passphrase(
        handle.get(), mapper_name.value().c_str(), CRYPT_ANY_SLOT,
        reinterpret_cast<const char *>(bytes.data()), bytes.size_bytes(), 0);

    check_activation(handle.get(), mapper_name, result);

    if (result < 0)
    {
        throw domain::OperationException("Не удалось активировать том по фразе-паролю");
    }
}

void LibcryptsetupVolumeAdapter::activate_by_key_file(const domain::ContainerPath &container_path,
                                                      const domain::MapperName &mapper_name,
                                                      const domain::KeyFilePath &key_file)
{
    SignalHandler::throw_if_interrupted();

    const auto handle = CryptDeviceHandle::load_luks2(container_path.value());
    secret_provider_.validate_key_file_permissions(key_file);

    constexpr int flags = O_RDONLY | O_CLOEXEC | O_NONBLOCK | O_NOCTTY;
    const FileDescriptorGuard file_descriptor{::open(key_file.value().c_str(), flags)};
    if (!file_descriptor.is_valid())
    {
        throw domain::OperationException("Не удалось открыть ключевой файл");
    }

    const std::string opened_path = "/proc/self/fd/" + std::to_string(file_descriptor.get());
    secret_provider_.validate_key_file_permissions(domain::KeyFilePath{opened_path});

    SignalHandler::throw_if_interrupted();

    const int result = ::crypt_activate_by_keyfile(handle.get(), mapper_name.value().c_str(),
                                                   CRYPT_ANY_SLOT, opened_path.c_str(), 0, 0);

    check_activation(handle.get(), mapper_name, result);

    if (result < 0)
    {
        throw domain::OperationException("Не удалось активировать том с помощью ключевого файла");
    }
}

void LibcryptsetupVolumeAdapter::deactivate_container(const domain::MapperName &mapper_name)
{
    const auto handle = CryptDeviceHandle::from_mapper(mapper_name);
    if (::crypt_deactivate(handle.get(), mapper_name.value().c_str()) < 0)
    {
        throw domain::OperationException("Не удалось деактивировать том");
    }
}

}