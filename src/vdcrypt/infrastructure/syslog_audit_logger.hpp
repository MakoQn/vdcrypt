#pragma once

#include "vdcrypt/domain/ports.hpp"

#include <string_view>

namespace vdcrypt::infrastructure
{

/**
 * @brief Записывает события аудита в системный журнал Linux.
 */
class SyslogAuditLogger final : public domain::AuditLoggerPort
{
  public:
    /**
     * @brief Открывает соединение с системным журналом для приложения vdcrypt.
     */
    SyslogAuditLogger() noexcept;

    /**
     * @brief Закрывает соединение с системным журналом.
     */
    ~SyslogAuditLogger() noexcept override;

    /**
     * @brief Запрещает копирование объекта журнала аудита.
     * @param other Исходный объект.
     */
    SyslogAuditLogger(const SyslogAuditLogger &other) = delete;

    /**
     * @brief Запрещает копирующее присваивание объекта журнала аудита.
     * @param other Исходный объект.
     */
    SyslogAuditLogger &operator=(const SyslogAuditLogger &other) = delete;

    /**
     * @brief Запрещает перемещение объекта журнала аудита.
     * @param other Исходный объект.
     */
    SyslogAuditLogger(SyslogAuditLogger &&other) = delete;

    /**
     * @brief Запрещает перемещающее присваивание объекта журнала аудита.
     * @param other Исходный объект.
     */
    SyslogAuditLogger &operator=(SyslogAuditLogger &&other) = delete;

    /**
     * @brief Записывает информационное сообщение в системный журнал.
     * @param message Текст сообщения без секретных данных.
     */
    void log_information(std::string_view message) noexcept override;

    /**
     * @brief Записывает предупреждение в системный журнал.
     * @param message Текст предупреждения без секретных данных.
     */
    void log_warning(std::string_view message) noexcept override;

    /**
     * @brief Записывает сообщение об ошибке в системный журнал.
     * @param message Текст ошибки без секретных данных.
     */
    void log_error(std::string_view message) noexcept override;
};

}
