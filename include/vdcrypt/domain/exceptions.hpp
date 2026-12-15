#pragma once

#include <stdexcept>

namespace vdcrypt::domain
{

/**
 * @brief Базовое исключение доменного слоя.
 */
class DomainException : public std::runtime_error
{
  public:
    /**
     * @brief Наследует конструкторы стандартного исключения.
     */
    using std::runtime_error::runtime_error;
};

/**
 * @brief Исключение, возникающее при нарушении доменных инвариантов.
 */
class ValidationException final : public DomainException
{
  public:
    /**
     * @brief Наследует конструкторы базового доменного исключения.
     */
    using DomainException::DomainException;
};

/**
 * @brief Исключение, возникающее при выполнении доменной операции.
 */
class OperationException final : public DomainException
{
  public:
    /**
     * @brief Наследует конструкторы базового доменного исключения.
     */
    using DomainException::DomainException;
};

}