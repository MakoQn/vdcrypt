#include "vdcrypt/application/smoke.hpp"

#include "vdcrypt/domain/smoke.hpp"

namespace vdcrypt::application
{

std::string build_smoke_banner()
{
    return std::string(vdcrypt::domain::module_identifier()) + "-core";
}

}