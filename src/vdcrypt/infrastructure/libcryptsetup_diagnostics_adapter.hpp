#pragma once

#include "vdcrypt/domain/ports.hpp"

namespace vdcrypt::infrastructure
{

/**
 * @brief Проверяет заголовки LUKS2, метаданные томов и фразы-пароли.
 */
class LibcryptsetupDiagnosticsAdapter final : public domain::VolumeDiagnosticsPort
{
  public:
    /**
     * @brief Проверяет наличие корректного заголовка LUKS2.
     * @param container_path Путь к проверяемому файлу-образу или loop-устройству.
     * @return Истина, если удалось загрузить заголовок LUKS2.
     * @throws domain::OperationException Если открыть устройство или выполнить проверку не удалось.
     */
    [[nodiscard]] bool
    is_luks_container(const domain::ContainerPath &container_path) const override;

    /**
     * @brief Считывает метаданные тома и номера активных ключевых слотов.
     *
     * Для профиля тома используется функция выработки ключа первого активного
     * ключевого слота в порядке возрастания номеров.
     *
     * @param container_path Путь к файлу-образу или loop-устройству.
     * @return Метаданные зашифрованного тома.
     * @throws domain::OperationException Если прочитать или представить метаданные не удалось.
     */
    [[nodiscard]] domain::VolumeMetadata
    inspect_volume(const domain::ContainerPath &container_path) const override;

    /**
     * @brief Проверяет фразу-пароль без создания устройства device-mapper.
     * @param container_path Путь к файлу-образу или loop-устройству.
     * @param passphrase Проверяемая фраза-пароль.
     * @return Истина, если фраза-пароль подходит для разблокировки тома.
     * @throws domain::OperationException Если выполнить проверку не удалось.
     */
    [[nodiscard]] bool verify_passphrase(const domain::ContainerPath &container_path,
                                         const domain::SecretBytes &passphrase) const override;
};

}