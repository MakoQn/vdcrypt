#include "vdcrypt/infrastructure/file_descriptor_guard.hpp"

#include <unistd.h>
#include <utility>

namespace vdcrypt::infrastructure
{

FileDescriptorGuard::FileDescriptorGuard(int file_descriptor) noexcept
    : file_descriptor_(file_descriptor)
{
}

FileDescriptorGuard::~FileDescriptorGuard() noexcept
{
    reset();
}

FileDescriptorGuard::FileDescriptorGuard(FileDescriptorGuard &&other) noexcept
    : file_descriptor_(other.release())
{
}

FileDescriptorGuard &FileDescriptorGuard::operator=(FileDescriptorGuard &&other) noexcept
{
    if (this != &other)
    {
        reset(other.release());
    }

    return *this;
}

int FileDescriptorGuard::get() const noexcept
{
    return file_descriptor_;
}

bool FileDescriptorGuard::is_valid() const noexcept
{
    return file_descriptor_ >= 0;
}

int FileDescriptorGuard::release() noexcept
{
    return std::exchange(file_descriptor_, -1);
}

void FileDescriptorGuard::reset(int file_descriptor) noexcept
{
    if (file_descriptor_ == file_descriptor)
    {
        return;
    }

    if (is_valid())
    {
        ::close(file_descriptor_);
    }

    file_descriptor_ = file_descriptor;
}

}
