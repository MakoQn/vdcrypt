#include <CLI/CLI.hpp>

int main(int argument_count, char **argument_values)
{
    CLI::App application{"vdcrypt"};

    CLI11_PARSE(application, argument_count, argument_values);

    return 0;
}