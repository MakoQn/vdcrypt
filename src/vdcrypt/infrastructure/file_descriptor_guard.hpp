#pragma once

namespace vdcrypt::infrastructure
{

/**
 * @brief Управляет временем жизни файлового дескриптора.
 */
class FileDescriptorGuard final
{
  public:
    /**
     * @brief Принимает файловый дескриптор во владение.
     * @param file_descriptor Файловый дескриптор либо отрицательное значение.
     */
    explicit FileDescriptorGuard(int file_descriptor = -1) noexcept;

    /**
     * @brief Закрывает принадлежащий объекту файловый дескриптор.
     */
    ~FileDescriptorGuard() noexcept;

    /**
     * @brief Запрещает копирование файлового дескриптора.
     * @param other Исходный объект.
     */
    FileDescriptorGuard(const FileDescriptorGuard &other) = delete;

    /**
     * @brief Запрещает копирующее присваивание файлового дескриптора.
     * @param other Исходный объект.
     */
    FileDescriptorGuard &operator=(const FileDescriptorGuard &other) = delete;

    /**
     * @brief Принимает владение файловым дескриптором другого объекта.
     * @param other Источник перемещаемого файлового дескриптора.
     */
    FileDescriptorGuard(FileDescriptorGuard &&other) noexcept;

    /**
     * @brief Закрывает прежний файловый дескриптор и принимает новый.
     * @param other Источник перемещаемого файлового дескриптора.
     * @return Ссылка на текущий объект.
     */
    FileDescriptorGuard &operator=(FileDescriptorGuard &&other) noexcept;

    /**
     * @brief Предоставляет доступ к файловому дескриптору без передачи владения.
     * @return Значение файлового дескриптора.
     */
    [[nodiscard]] int get() const noexcept;

    /**
     * @brief Проверяет наличие действительного файлового дескриптора.
     * @return Истина, если значение файлового дескриптора неотрицательно.
     */
    [[nodiscard]] bool is_valid() const noexcept;

    /**
     * @brief Передаёт владение файловым дескриптором вызывающему коду.
     * @return Файловый дескриптор без его закрытия.
     */
    [[nodiscard]] int release() noexcept;

    /**
     * @brief Закрывает прежний файловый дескриптор и принимает указанный.
     * @param file_descriptor Новый файловый дескриптор либо отрицательное значение.
     */
    void reset(int file_descriptor = -1) noexcept;

  private:
    int file_descriptor_;
};

}
