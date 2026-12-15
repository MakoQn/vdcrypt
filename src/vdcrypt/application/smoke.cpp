#include "vdcrypt/application/smoke.hpp"

#include "vdcrypt/domain/value_objects.hpp"

namespace vdcrypt::application
{

/**
 * @brief Формирует заголовок приложения на основе проверенного имени маппера.
 * @return Заголовок приложения для дымовой проверки.
 */
std::string build_smoke_banner()
{
    const vdcrypt::domain::MapperName mapper_name("vdcrypt");

    return mapper_name.value() + "-core";
}

}