#pragma once

#include <string>

namespace vdcrypt::application
{

/**
 * @brief Формирует заголовок приложения для проверки связывания доменного и прикладного слоёв.
 * @return Строка заголовка.
 */
[[nodiscard]] std::string build_smoke_banner();

}