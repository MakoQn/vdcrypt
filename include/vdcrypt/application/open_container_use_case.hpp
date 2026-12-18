#pragma once

#include "vdcrypt/application/use_case_requests.hpp"
#include "vdcrypt/domain/ports.hpp"

namespace vdcrypt::application
{

/**
 * @brief Реализует прикладной сценарий открытия зашифрованного контейнера.
 */
class OpenContainerUseCase final
{
  public:
    /**
     * @brief Связывает прикладной сценарий с портами открытия контейнера.
     * @param loop_device Порт управления loop-устройствами.
     * @param volume_backend Порт активации и деактивации зашифрованного тома.
     * @param file_system Порт операций с файловыми системами.
     */
    OpenContainerUseCase(domain::LoopDevicePort &loop_device,
                         domain::VolumeBackendPort &volume_backend,
                         domain::FileSystemPort &file_system) noexcept;

    /**
     * @brief Открывает контейнер с помощью фразы-пароля.
     *
     * При наличии точки монтирования монтирует файловую систему.
     * При ошибке освобождает ресурсы, полученные прикладным сценарием.
     *
     * @param request Параметры открытия контейнера.
     * @param passphrase Фраза-пароль для разблокировки тома.
     * @throws domain::OperationException Если файл-образ уже подключён к loop-устройству
     * либо открытие или монтирование завершилось ошибкой.
     */
    void open_with_passphrase(const OpenContainerRequest &request,
                              const domain::SecretBytes &passphrase);

    /**
     * @brief Открывает контейнер с помощью ключевого файла.
     *
     * При наличии точки монтирования монтирует файловую систему.
     * При ошибке освобождает ресурсы, полученные прикладным сценарием.
     *
     * @param request Параметры открытия контейнера.
     * @param key_file Путь к ключевому файлу.
     * @throws domain::OperationException Если файл-образ уже подключён к loop-устройству
     * либо открытие или монтирование завершилось ошибкой.
     */
    void open_with_key_file(const OpenContainerRequest &request,
                            const domain::KeyFilePath &key_file);

  private:
    domain::LoopDevicePort &loop_device_;
    domain::VolumeBackendPort &volume_backend_;
    domain::FileSystemPort &file_system_;
};

}