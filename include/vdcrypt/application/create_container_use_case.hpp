#pragma once

#include "vdcrypt/domain/ports.hpp"

namespace vdcrypt::application
{

/**
 * @brief Реализует прикладной сценарий создания зашифрованного контейнера LUKS2.
 */
class CreateContainerUseCase final
{
  public:
    /**
     * @brief Связывает прикладной сценарий с портами создания контейнера.
     * @param file_system Порт операций с файлами-образами и файловыми системами.
     * @param loop_device Порт управления loop-устройствами.
     * @param volume_backend Порт форматирования и активации зашифрованного тома.
     */
    CreateContainerUseCase(domain::FileSystemPort &file_system, domain::LoopDevicePort &loop_device,
                           domain::VolumeBackendPort &volume_backend) noexcept;

    /**
     * @brief Создаёт контейнер LUKS2 с файловой системой ext4.
     *
     * При ошибке выполняет обратное освобождение полученных ресурсов
     * с сохранением исходного исключения.
     *
     * @param configuration Конфигурация создаваемого файлового контейнера.
     * @param format_profile Профиль форматирования зашифрованного тома.
     * @param initial_passphrase Первоначальная фраза-пароль.
     * @throws domain::OperationException Если один из этапов создания завершился ошибкой.
     */
    void execute(const domain::ContainerConfiguration &configuration,
                 const domain::VolumeFormatProfile &format_profile,
                 const domain::SecretBytes &initial_passphrase);

  private:
    domain::FileSystemPort &file_system_;
    domain::LoopDevicePort &loop_device_;
    domain::VolumeBackendPort &volume_backend_;
};

}