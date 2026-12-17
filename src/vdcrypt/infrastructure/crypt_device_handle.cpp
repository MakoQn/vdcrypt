#include "vdcrypt/infrastructure/crypt_device_handle.hpp"

#include "vdcrypt/domain/exceptions.hpp"

#include <libcryptsetup.h>
#include <utility>

namespace vdcrypt::infrastructure
{

CryptDeviceHandle::CryptDeviceHandle(crypt_device *device) noexcept : device_(device) {}

CryptDeviceHandle::~CryptDeviceHandle() noexcept
{
    if (device_ != nullptr)
    {
        ::crypt_free(device_);
    }
}

CryptDeviceHandle::CryptDeviceHandle(CryptDeviceHandle &&other) noexcept
    : device_(std::exchange(other.device_, nullptr))
{
}

CryptDeviceHandle &CryptDeviceHandle::operator=(CryptDeviceHandle &&other) noexcept
{
    if (this != &other)
    {
        CryptDeviceHandle replacement{std::move(other)};
        std::swap(device_, replacement.device_);
    }

    return *this;
}

CryptDeviceHandle CryptDeviceHandle::from_path(const std::filesystem::path &path)
{
    if (path.empty() || path.native().contains('\0'))
    {
        throw domain::OperationException("Недопустимый путь к устройству или файлу");
    }

    crypt_device *device = nullptr;
    if (::crypt_init(&device, path.c_str()) < 0 || device == nullptr)
    {
        throw domain::OperationException("Не удалось открыть устройство или файл");
    }

    return CryptDeviceHandle{device};
}

CryptDeviceHandle CryptDeviceHandle::from_mapper(const domain::MapperName &mapper_name)
{
    crypt_device *device = nullptr;
    if (::crypt_init_by_name(&device, mapper_name.value().c_str()) < 0 || device == nullptr)
    {
        throw domain::OperationException("Не удалось открыть устройство по имени маппера");
    }

    return CryptDeviceHandle{device};
}

CryptDeviceHandle CryptDeviceHandle::load_luks2(const std::filesystem::path &path)
{
    auto handle = from_path(path);
    if (::crypt_load(handle.get(), CRYPT_LUKS2, nullptr) != 0)
    {
        throw domain::OperationException("Не удалось загрузить заголовок LUKS2");
    }

    return handle;
}

crypt_device *CryptDeviceHandle::get() const noexcept
{
    return device_;
}

std::vector<std::uint32_t> CryptDeviceHandle::active_key_slots() const
{
    const int limit = ::crypt_keyslot_max(CRYPT_LUKS2);
    if (device_ == nullptr || limit <= 0)
    {
        throw domain::OperationException("Не удалось определить число ключевых слотов");
    }

    std::vector<std::uint32_t> slots;
    for (int number = 0; number < limit; ++number)
    {
        const auto status = ::crypt_keyslot_status(device_, number);
        if (status == CRYPT_SLOT_INVALID)
        {
            throw domain::OperationException("Не удалось определить состояние ключевого слота");
        }

        if (status == CRYPT_SLOT_ACTIVE || status == CRYPT_SLOT_ACTIVE_LAST)
        {
            slots.push_back(static_cast<std::uint32_t>(number));
        }
    }

    return slots;
}

}