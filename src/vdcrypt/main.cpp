#include <CLI/CLI.hpp>

#include "vdcrypt/application/smoke.hpp"
#include "vdcrypt/infrastructure/smoke.hpp"

/**
 * @brief Точка входа для дымовой проверки конфигурации CMake, C++26, CLI11 и libcryptsetup.
 * @param argument_count Количество аргументов командной строки.
 * @param argument_values Массив строк аргументов командной строки.
 * @return Код завершения процесса.
 */
int main(int argument_count, char** argument_values)
{
    vdcrypt::infrastructure::initialize_cryptsetup_smoke();

    const std::string banner = vdcrypt::application::build_smoke_banner();
    CLI::App application{banner};

    CLI11_PARSE(application, argument_count, argument_values);

    return 0;
}