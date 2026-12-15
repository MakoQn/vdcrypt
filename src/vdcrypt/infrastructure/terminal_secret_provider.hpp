#pragma once

#include "vdcrypt/domain/ports.hpp"

#include <string_view>

namespace vdcrypt::infrastructure
{

/**
 * @brief Получает фразы-пароли и проверяет права доступа к ключевым файлам.
 */
class TerminalSecretProvider final : public domain::SecretProviderPort
{
  public:
    /**
     * @brief Считывает фразу-пароль из стандартного потока ввода.
     * @param prompt Текст приглашения для интерактивного ввода.
     * @return Буфер с байтами введённой фразы-пароля.
     * @throws domain::ValidationException Если введена пустая фраза-пароль.
     * @throws domain::OperationException Если получить фразу-пароль не удалось.
     */
    [[nodiscard]] domain::SecretBytes read_passphrase(std::string_view prompt) override;

    /**
     * @brief Проверяет тип, права доступа и владельца ключевого файла.
     * @param key_file Путь к проверяемому ключевому файлу.
     * @throws domain::ValidationException Если ключевой файл не соответствует требованиям.
     * @throws domain::OperationException Если получить сведения о файле не удалось.
     */
    void validate_key_file_permissions(const domain::KeyFilePath &key_file) const override;
};

}
