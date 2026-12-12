#pragma once

namespace vdcrypt::infrastructure
{

/**
 * @brief Отключает отладочный вывод libcryptsetup и проверяет линковку с системной библиотекой.
 */
void initialize_cryptsetup_smoke() noexcept;

}