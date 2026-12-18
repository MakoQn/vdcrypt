#include "vdcrypt/application/manage_key_slots_use_case.hpp"

#include "vdcrypt/domain/exceptions.hpp"

namespace vdcrypt::application
{

namespace
{

[[nodiscard]] domain::ContainerPath
resolve_container_path(const domain::ContainerPath &container_path,
                       const domain::LoopDevicePort &loop_device)
{
    if (container_path.is_loop_device())
    {
        return container_path;
    }

    return loop_device.find_loop_for_image(container_path).value_or(container_path);
}

}

ManageKeySlotsUseCase::ManageKeySlotsUseCase(domain::KeySlotPort &key_slots,
                                             domain::LoopDevicePort &loop_device,
                                             domain::AuditLoggerPort &audit_logger) noexcept
    : key_slots_(key_slots), loop_device_(loop_device), audit_logger_(audit_logger)
{
}

std::size_t
ManageKeySlotsUseCase::add_passphrase_slot(const domain::ContainerPath &container_path,
                                           const domain::SecretBytes &current_passphrase,
                                           const domain::SecretBytes &new_passphrase)
{
    const auto path = resolve_container_path(container_path, loop_device_);
    const auto slot_number =
        key_slots_.add_passphrase_slot(path, current_passphrase, new_passphrase);

    audit_logger_.log_information("Добавлен ключевой слот с новой фразой-паролем");

    return slot_number;
}

std::size_t ManageKeySlotsUseCase::add_key_file_slot(const domain::ContainerPath &container_path,
                                                     const domain::SecretBytes &current_passphrase,
                                                     const domain::KeyFilePath &key_file)
{
    const auto path = resolve_container_path(container_path, loop_device_);
    const auto slot_number = key_slots_.add_key_file_slot(path, current_passphrase, key_file);

    audit_logger_.log_information("Добавлен ключевой слот для ключевого файла");

    return slot_number;
}

void ManageKeySlotsUseCase::change_passphrase(const domain::ContainerPath &container_path,
                                              const domain::SecretBytes &current_passphrase,
                                              const domain::SecretBytes &new_passphrase)
{
    const auto path = resolve_container_path(container_path, loop_device_);

    key_slots_.change_passphrase(path, current_passphrase, new_passphrase);

    audit_logger_.log_information("Фраза-пароль зашифрованного тома изменена");
}

void ManageKeySlotsUseCase::remove_key_slot(const domain::ContainerPath &container_path,
                                            std::size_t slot_number)
{
    const auto path = resolve_container_path(container_path, loop_device_);

    if (key_slots_.count_active_slots(path) <= 1)
    {
        constexpr auto warning = "Нельзя удалить последний активный ключевой слот";

        audit_logger_.log_warning(warning);
        throw domain::OperationException(warning);
    }

    key_slots_.remove_key_slot(path, slot_number);

    audit_logger_.log_information("Ключевой слот зашифрованного тома удалён");
}

}