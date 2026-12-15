#include "vdcrypt/infrastructure/secure_buffer.hpp"

#include "vdcrypt/domain/exceptions.hpp"

#include <cstring>
#include <limits>
#include <string.h>
#include <sys/mman.h>
#include <utility>
#include <vector>

namespace vdcrypt::infrastructure
{

namespace
{

[[nodiscard]] std::byte *allocate_locked_memory(std::size_t capacity)
{
    void *memory =
        ::mmap(nullptr, capacity, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (memory == MAP_FAILED)
    {
        throw domain::OperationException("Не удалось выделить память для секрета");
    }

    if (::mlock(memory, capacity) != 0)
    {
        ::munmap(memory, capacity);
        throw domain::OperationException("Не удалось заблокировать память для секрета");
    }

    return static_cast<std::byte *>(memory);
}

}

SecureBuffer::SecureBuffer() noexcept : data_(nullptr), size_(0), capacity_(0) {}

SecureBuffer::~SecureBuffer() noexcept
{
    clear();
}

SecureBuffer::SecureBuffer(SecureBuffer &&other) noexcept : SecureBuffer()
{
    *this = std::move(other);
}

SecureBuffer &SecureBuffer::operator=(SecureBuffer &&other) noexcept
{
    if (this != &other)
    {
        clear();
        data_ = std::exchange(other.data_, nullptr);
        size_ = std::exchange(other.size_, 0);
        capacity_ = std::exchange(other.capacity_, 0);
    }

    return *this;
}

void SecureBuffer::grow()
{
    constexpr std::size_t initial_capacity = 4096;
    if (capacity_ > std::numeric_limits<std::size_t>::max() / 2)
    {
        throw domain::OperationException("Превышен допустимый размер секрета");
    }

    SecureBuffer replacement;
    replacement.capacity_ = capacity_ == 0 ? initial_capacity : capacity_ * 2;
    replacement.data_ = allocate_locked_memory(replacement.capacity_);

    if (size_ != 0)
    {
        std::memcpy(replacement.data_, data_, size_);
        replacement.size_ = size_;
    }

    *this = std::move(replacement);
}

std::byte &SecureBuffer::append_byte(std::byte value)
{
    if (size_ == capacity_)
    {
        grow();
    }

    auto &added_byte = data_[size_++];
    added_byte = value;
    return added_byte;
}

void SecureBuffer::trim_line_endings() noexcept
{
    while (size_ != 0)
    {
        const auto &last = data_[size_ - 1];
        if (last != std::byte{'\r'} && last != std::byte{'\n'})
        {
            break;
        }

        --size_;
    }
}

domain::SecretBytes SecureBuffer::into_secret_bytes()
{
    if (size_ == 0)
    {
        clear();
        throw domain::ValidationException("Секрет не может быть пустым");
    }

    std::vector<std::byte> bytes(size_);
    std::memcpy(bytes.data(), data_, size_);
    clear();

    return domain::SecretBytes{std::move(bytes)};
}

void SecureBuffer::clear() noexcept
{
    if (data_ == nullptr)
    {
        return;
    }

    ::explicit_bzero(data_, capacity_);
    ::munlock(data_, capacity_);
    ::munmap(data_, capacity_);

    data_ = nullptr;
    size_ = 0;
    capacity_ = 0;
}

}
