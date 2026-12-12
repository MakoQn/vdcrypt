#pragma once

#include <string_view>

namespace vdcrypt::domain
{

/**
 * @brief Возвращает идентификатор модуля для дымовой проверки конфигурации сборки.
 * @return Константное строковое представление имени модуля.
 */
[[nodiscard]] std::string_view module_identifier() noexcept;

}