#include "vdcrypt/infrastructure/smoke.hpp"

#include <libcryptsetup.h>

namespace vdcrypt::infrastructure
{

void initialize_cryptsetup_smoke() noexcept
{
    crypt_set_debug_level(CRYPT_DEBUG_NONE);
}

}