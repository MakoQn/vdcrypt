#pragma once

#include "vdcrypt/domain/value_objects.hpp"

#include <cstddef>
#include <span>

namespace vdcrypt::infrastructure
{

/**
 * @brief Хранит временные секретные данные в заблокированных страницах памяти.
 */
class SecureBuffer final
{
  public:
    /**
     * @brief Создаёт пустой буфер без предварительного выделения памяти.
     */
    SecureBuffer() noexcept;

    /**
     * @brief Зануляет секретные данные и освобождает занимаемую память.
     */
    ~SecureBuffer() noexcept;

    /**
     * @brief Запрещает копирование секретных данных.
     * @param other Исходный буфер.
     */
    SecureBuffer(const SecureBuffer &other) = delete;

    /**
     * @brief Запрещает копирующее присваивание секретных данных.
     * @param other Исходный буфер.
     */
    SecureBuffer &operator=(const SecureBuffer &other) = delete;

    /**
     * @brief Принимает владение заблокированной областью памяти.
     * @param other Источник перемещаемых секретных данных.
     */
    SecureBuffer(SecureBuffer &&other) noexcept;

    /**
     * @brief Уничтожает прежние данные и принимает владение новым буфером.
     * @param other Источник перемещаемых секретных данных.
     * @return Ссылка на текущий объект.
     */
    SecureBuffer &operator=(SecureBuffer &&other) noexcept;

    /**
     * @brief Добавляет область памяти для непосредственной записи секретных данных.
     * @param count Количество добавляемых байтов.
     * @return Представление добавленной области до следующего перераспределения памяти.
     * @throws domain::OperationException Если выделить или заблокировать память не удалось.
     */
    [[nodiscard]] std::span<std::byte> append_bytes(std::size_t count);

    /**
     * @brief Добавляет байт в конец буфера.
     * @param value Добавляемое значение.
     * @return Ссылка на добавленный байт до следующего перераспределения памяти.
     * @throws domain::OperationException Если выделить или заблокировать память не удалось.
     */
    std::byte &append_byte(std::byte value);

    /**
     * @brief Удаляет завершающие символы возврата каретки и перевода строки.
     */
    void trim_line_endings() noexcept;

    /**
     * @brief Передаёт секретные данные доменному объекту и очищает временный буфер.
     * @return Доменный объект с секретными данными.
     * @throws domain::ValidationException Если буфер пуст.
     */
    [[nodiscard]] domain::SecretBytes into_secret_bytes();

    /**
     * @brief Зануляет память, снимает блокировку страниц и освобождает буфер.
     */
    void clear() noexcept;

  private:
    std::byte *data_;
    std::size_t size_;
    std::size_t capacity_;
};

}