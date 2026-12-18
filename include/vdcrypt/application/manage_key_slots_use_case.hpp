#pragma once

#include "vdcrypt/domain/ports.hpp"

#include <cstddef>

namespace vdcrypt::application
{

/**
 * @brief Реализует прикладной сценарий управления ключевыми слотами контейнера LUKS2.
 */
class ManageKeySlotsUseCase final
{
  public:
    /**
     * @brief Связывает прикладной сценарий с портами управления ключевыми слотами.
     * @param key_slots Порт управления ключевыми слотами тома.
     * @param loop_device Порт поиска подключённых loop-устройств.
     * @param audit_logger Порт записи событий в журнал аудита.
     */
    ManageKeySlotsUseCase(domain::KeySlotPort &key_slots, domain::LoopDevicePort &loop_device,
                          domain::AuditLoggerPort &audit_logger) noexcept;

    /**
     * @brief Добавляет ключевой слот с новой фразой-паролем.
     * @param container_path Путь к файлу-образу или loop-устройству.
     * @param current_passphrase Действующая фраза-пароль.
     * @param new_passphrase Новая фраза-пароль.
     * @return Номер созданного ключевого слота.
     * @throws domain::OperationException Если определить путь к тому
     * или добавить ключевой слот не удалось.
     */
    [[nodiscard]] std::size_t add_passphrase_slot(const domain::ContainerPath &container_path,
                                                  const domain::SecretBytes &current_passphrase,
                                                  const domain::SecretBytes &new_passphrase);

    /**
     * @brief Добавляет ключевой слот для разблокировки тома с помощью ключевого файла.
     * @param container_path Путь к файлу-образу или loop-устройству.
     * @param current_passphrase Действующая фраза-пароль.
     * @param key_file Путь к новому ключевому файлу.
     * @return Номер созданного ключевого слота.
     * @throws domain::OperationException Если определить путь к тому
     * или добавить ключевой слот не удалось.
     */
    [[nodiscard]] std::size_t add_key_file_slot(const domain::ContainerPath &container_path,
                                                const domain::SecretBytes &current_passphrase,
                                                const domain::KeyFilePath &key_file);

    /**
     * @brief Заменяет действующую фразу-пароль новой.
     * @param container_path Путь к файлу-образу или loop-устройству.
     * @param current_passphrase Действующая фраза-пароль.
     * @param new_passphrase Новая фраза-пароль.
     * @throws domain::OperationException Если определить путь к тому
     * или изменить фразу-пароль не удалось.
     */
    void change_passphrase(const domain::ContainerPath &container_path,
                           const domain::SecretBytes &current_passphrase,
                           const domain::SecretBytes &new_passphrase);

    /**
     * @brief Удаляет ключевой слот с проверкой количества оставшихся активных слотов.
     * @param container_path Путь к файлу-образу или loop-устройству.
     * @param slot_number Номер удаляемого ключевого слота.
     * @throws domain::OperationException Если активных ключевых слотов не больше одного
     * либо выполнить операцию удаления не удалось.
     */
    void remove_key_slot(const domain::ContainerPath &container_path, std::size_t slot_number);

  private:
    domain::KeySlotPort &key_slots_;
    domain::LoopDevicePort &loop_device_;
    domain::AuditLoggerPort &audit_logger_;
};

}