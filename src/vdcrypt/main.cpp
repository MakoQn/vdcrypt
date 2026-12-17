#include <CLI/CLI.hpp>

#include "vdcrypt/application/smoke.hpp"

int main(int argument_count, char **argument_values)
{
    const std::string banner = vdcrypt::application::build_smoke_banner();
    CLI::App application{banner};

    CLI11_PARSE(application, argument_count, argument_values);

    return 0;
}