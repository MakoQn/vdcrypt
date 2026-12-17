#pragma once

#include "vdcrypt/domain/ports.hpp"

#include <cstddef>

namespace vdcrypt::infrastructure
{

/**
 * @brief Управляет ключевыми слотами зашифрованных томов LUKS2.
 */
class LibcryptsetupKeySlotAdapter final : public domain::KeySlotPort
{
  public:
    /**
     * @brief Создаёт адаптер управления ключевыми слотами.
     * @param secret_provider Поставщик секретных данных для проверки ключевых файлов.
     */
    explicit LibcryptsetupKeySlotAdapter(
        const domain::SecretProviderPort &secret_provider) noexcept;

    /**
     * @brief Добавляет ключевой слот с новой фразой-паролем.
     * @param container_path Путь к файлу-образу или loop-устройству.
     * @param current_passphrase Действующая фраза-пароль.
     * @param new_passphrase Новая фраза-пароль.
     * @return Номер созданного ключевого слота.
     * @throws domain::OperationException Если добавить ключевой слот не удалось.
     */
    [[nodiscard]] std::size_t
    add_passphrase_slot(const domain::ContainerPath &container_path,
                        const domain::SecretBytes &current_passphrase,
                        const domain::SecretBytes &new_passphrase) override;

    /**
     * @brief Добавляет ключевой слот для разблокировки тома ключевым файлом.
     * @param container_path Путь к файлу-образу или loop-устройству.
     * @param current_passphrase Действующая фраза-пароль.
     * @param key_file Путь к новому ключевому файлу.
     * @return Номер созданного ключевого слота.
     * @throws domain::ValidationException Если ключевой файл не соответствует требованиям.
     * @throws domain::OperationException Если прочитать файл или создать слот не удалось.
     */
    [[nodiscard]] std::size_t add_key_file_slot(const domain::ContainerPath &container_path,
                                                const domain::SecretBytes &current_passphrase,
                                                const domain::KeyFilePath &key_file) override;

    /**
     * @brief Заменяет действующую фразу-пароль новой.
     * @param container_path Путь к файлу-образу или loop-устройству.
     * @param current_passphrase Действующая фраза-пароль.
     * @param new_passphrase Новая фраза-пароль.
     * @throws domain::OperationException Если изменить фразу-пароль не удалось.
     */
    void change_passphrase(const domain::ContainerPath &container_path,
                           const domain::SecretBytes &current_passphrase,
                           const domain::SecretBytes &new_passphrase) override;

    /**
     * @brief Удаляет ключевой слот с указанным номером.
     * @param container_path Путь к файлу-образу или loop-устройству.
     * @param slot_number Номер удаляемого ключевого слота.
     * @throws domain::OperationException Если номер недопустим или удалить слот не удалось.
     */
    void remove_key_slot(const domain::ContainerPath &container_path,
                         std::size_t slot_number) override;

    /**
     * @brief Подсчитывает активные ключевые слоты тома LUKS2.
     * @param container_path Путь к файлу-образу или loop-устройству.
     * @return Количество активных ключевых слотов.
     * @throws domain::OperationException Если получить сведения о ключевых слотах не удалось.
     */
    [[nodiscard]] std::size_t
    count_active_slots(const domain::ContainerPath &container_path) const override;

  private:
    const domain::SecretProviderPort &secret_provider_;
};

}