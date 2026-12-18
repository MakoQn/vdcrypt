#include "fake_ports.hpp"

#include "vdcrypt/domain/exceptions.hpp"

#include <algorithm>
#include <cstdint>
#include <utility>

namespace vdcrypt::tests
{

namespace
{

[[nodiscard]] domain::SecretBytes copy_secret(const domain::SecretBytes &secret)
{
    const auto bytes = secret.bytes();

    return domain::SecretBytes{std::vector<std::byte>{bytes.begin(), bytes.end()}};
}

[[nodiscard]] std::shared_ptr<const domain::SecretBytes>
store_secret(const domain::SecretBytes &secret)
{
    return std::make_shared<domain::SecretBytes>(copy_secret(secret));
}

[[nodiscard]] std::size_t require_passphrase(const FakeHeader &header,
                                             const domain::SecretBytes &passphrase)
{
    const auto slot_number = header.find_passphrase(passphrase);
    if (!slot_number)
    {
        throw domain::OperationException("Неверная фраза-пароль");
    }

    return *slot_number;
}

}

void FakeHistory::fail_next(std::string operation, std::string message)
{
    if (operation.empty() || message.empty())
    {
        throw domain::ValidationException("Необходимо указать операцию и сообщение об ошибке");
    }

    failures_.insert_or_assign(std::move(operation), std::move(message));
}

void FakeHistory::invoke(std::string_view operation, std::string_view argument)
{
    record(operation, argument);

    const auto failure = failures_.find(operation);
    if (failure == failures_.end())
    {
        return;
    }

    auto message = std::move(failure->second);
    failures_.erase(failure);

    throw domain::OperationException(message);
}

void FakeHistory::record(std::string_view operation, std::string_view argument) noexcept
{
    try
    {
        std::string entry{operation};

        if (!argument.empty())
        {
            entry += ' ';
            entry += argument;
        }

        entries_.push_back(std::move(entry));
    }
    catch (...)
    {
        incomplete_ = true;
    }
}

const std::vector<std::string> &FakeHistory::entries() const
{
    if (incomplete_)
    {
        throw domain::OperationException("История операций сохранена не полностью");
    }

    return entries_;
}

void FakeHistory::clear() noexcept
{
    entries_.clear();
    incomplete_ = false;
}

const std::optional<std::filesystem::path> &FakeFileState::image_path() const noexcept
{
    return image_path_;
}

bool FakeFileState::loop_attached() const noexcept
{
    return loop_attached_;
}

const std::optional<std::filesystem::path> &FakeFileState::mount_point() const noexcept
{
    return mount_point_;
}

void FakeFileState::require_path(const domain::ContainerPath &container_path) const
{
    if (container_path.is_loop_device())
    {
        if (!loop_attached_ || container_path.value() != "/dev/loop0")
        {
            throw domain::OperationException("Loop-устройство не подключено");
        }

        return;
    }

    if (!image_path_ || *image_path_ != container_path.value())
    {
        throw domain::OperationException("Файл-образ не найден");
    }
}

FakeHeader::FakeHeader(const domain::VolumeFormatProfile &profile,
                       const domain::SecretBytes &passphrase)
    : profile_(profile)
{
    passphrases_.emplace(0U, store_secret(passphrase));
}

std::optional<std::size_t> FakeHeader::find_passphrase(const domain::SecretBytes &passphrase) const
{
    for (const auto &[slot_number, secret] : passphrases_)
    {
        if (std::ranges::equal(secret->bytes(), passphrase.bytes()))
        {
            return slot_number;
        }
    }

    return std::nullopt;
}

bool FakeHeader::accepts_key_file(const domain::KeyFilePath &key_file) const
{
    for (const auto &entry : key_files_)
    {
        if (entry.second == key_file.value())
        {
            return true;
        }
    }

    return false;
}

std::size_t FakeHeader::available_slot() const
{
    constexpr std::size_t maximum_slots = 32;

    for (std::size_t slot_number = 0; slot_number < maximum_slots; ++slot_number)
    {
        if (!passphrases_.contains(slot_number) && !key_files_.contains(slot_number))
        {
            return slot_number;
        }
    }

    throw domain::OperationException("Свободные ключевые слоты отсутствуют");
}

domain::VolumeMetadata FakeHeader::metadata() const
{
    std::vector<std::uint32_t> active_slots;

    for (const auto &entry : passphrases_)
    {
        active_slots.push_back(static_cast<std::uint32_t>(entry.first));
    }

    for (const auto &entry : key_files_)
    {
        active_slots.push_back(static_cast<std::uint32_t>(entry.first));
    }

    std::ranges::sort(active_slots);

    return domain::VolumeMetadata{"de305d54-75b4-431b-adb2-eb6b9e546014", profile_,
                                  std::move(active_slots)};
}

bool FakeVolumeState::has_header() const noexcept
{
    return header_.has_value();
}

const std::optional<std::string> &FakeVolumeState::mapper_name() const noexcept
{
    return mapper_name_;
}

bool FakeVolumeState::ext4_formatted() const noexcept
{
    return ext4_formatted_;
}

void FakeVolumeState::require_mapper(const domain::MapperName &mapper_name) const
{
    if (!mapper_name_ || *mapper_name_ != mapper_name.value())
    {
        throw domain::OperationException("Указанный маппер неактивен");
    }
}

void FakeVolumeState::activate(const domain::MapperName &mapper_name)
{
    if (mapper_name_)
    {
        throw domain::OperationException("Маппер уже активирован");
    }

    mapper_name_ = mapper_name.value();
}

FakeHistory &FakeStorageState::history() noexcept
{
    return history_;
}

FakeFileState &FakeStorageState::files() noexcept
{
    return files_;
}

FakeVolumeState &FakeStorageState::volume() noexcept
{
    return volume_;
}

FakeHeader &FakeStorageState::access_header(std::string_view operation,
                                            const domain::ContainerPath &container_path)
{
    history_.invoke(operation, container_path.value().native());
    files_.require_path(container_path);

    if (!volume_.header_)
    {
        throw domain::OperationException("Заголовок LUKS2 отсутствует");
    }

    return *volume_.header_;
}

FakeBackupState::FakeBackupState(FakeStorageState &storage) noexcept : storage_(storage) {}

bool FakeBackupState::contains(const std::filesystem::path &backup_path) const
{
    return backups_.contains(backup_path);
}

FakeSecretState::FakeSecretState(domain::SecretBytes passphrase, domain::KeyFilePath key_file)
    : passphrase_(std::move(passphrase)), key_file_(std::move(key_file))
{
}

const std::string &FakeSecretState::prompt() const noexcept
{
    return prompt_;
}

FakeFileSystemPort::FakeFileSystemPort(FakeStorageState &state) noexcept : state_(state) {}

void FakeFileSystemPort::create_image_file(const domain::ContainerConfiguration &configuration)
{
    const auto &path = configuration.container_path();

    state_.history().invoke(__func__, path.value().native());

    if (path.is_loop_device() || state_.files().image_path_)
    {
        throw domain::OperationException("Невозможно создать файл-образ");
    }

    state_.files().image_path_ = path.value();
}

void FakeFileSystemPort::remove_image_file(const domain::ContainerPath &image_path) noexcept
{
    state_.history().record(__func__, image_path.value().native());

    auto &files = state_.files();
    if (!files.image_path_ || *files.image_path_ != image_path.value())
    {
        return;
    }

    files.image_path_.reset();
    state_.volume().header_.reset();
    state_.volume().ext4_formatted_ = false;
}

void FakeFileSystemPort::format_ext4(const domain::MapperName &mapper_name)
{
    state_.history().invoke(__func__, mapper_name.value());
    state_.volume().require_mapper(mapper_name);

    state_.volume().ext4_formatted_ = true;
}

void FakeFileSystemPort::mount_mapper(const domain::MapperName &mapper_name,
                                      const std::filesystem::path &mount_point)
{
    state_.history().invoke(__func__, mount_point.native());
    state_.volume().require_mapper(mapper_name);

    if (mount_point.empty() || state_.files().mount_point_)
    {
        throw domain::OperationException("Невозможно смонтировать файловую систему");
    }

    state_.files().mount_point_ = mount_point;
}

void FakeFileSystemPort::unmount_path(const std::filesystem::path &mount_point)
{
    state_.history().invoke(__func__, mount_point.native());

    auto &current = state_.files().mount_point_;

    if (!current || *current != mount_point)
    {
        throw domain::OperationException("Точка монтирования не найдена");
    }

    current.reset();
}

FakeLoopDevicePort::FakeLoopDevicePort(FakeStorageState &state) noexcept : state_(state) {}

domain::ContainerPath FakeLoopDevicePort::attach_image(const domain::ContainerPath &image_path)
{
    state_.history().invoke(__func__, image_path.value().native());
    state_.files().require_path(image_path);

    if (image_path.is_loop_device() || state_.files().loop_attached_)
    {
        throw domain::OperationException("Невозможно подключить файл-образ");
    }

    domain::ContainerPath loop_path{"/dev/loop0"};
    state_.files().loop_attached_ = true;

    return loop_path;
}

void FakeLoopDevicePort::detach_loop(const domain::ContainerPath &loop_path)
{
    state_.history().invoke(__func__, loop_path.value().native());

    if (!loop_path.is_loop_device())
    {
        throw domain::OperationException("Ожидался путь к loop-устройству");
    }

    state_.files().require_path(loop_path);
    state_.files().loop_attached_ = false;
}

std::optional<domain::ContainerPath>
FakeLoopDevicePort::find_loop_for_image(const domain::ContainerPath &image_path) const
{
    state_.history().invoke(__func__, image_path.value().native());

    const auto &files = state_.files();

    if (!files.loop_attached_ || !files.image_path_ || *files.image_path_ != image_path.value())
    {
        return std::nullopt;
    }

    return domain::ContainerPath{"/dev/loop0"};
}

FakeVolumeBackendPort::FakeVolumeBackendPort(FakeStorageState &state) noexcept : state_(state) {}

void FakeVolumeBackendPort::format_container(const domain::ContainerPath &container_path,
                                             const domain::VolumeFormatProfile &profile,
                                             const domain::SecretBytes &passphrase)
{
    state_.history().invoke(__func__, container_path.value().native());
    state_.files().require_path(container_path);

    if (state_.volume().mapper_name_)
    {
        throw domain::OperationException("Нельзя форматировать активный том");
    }

    state_.volume().header_.emplace(profile, passphrase);
    state_.volume().ext4_formatted_ = false;
}

void FakeVolumeBackendPort::activate_by_passphrase(const domain::ContainerPath &container_path,
                                                   const domain::MapperName &mapper_name,
                                                   const domain::SecretBytes &passphrase)
{
    const auto &header = state_.access_header(__func__, container_path);

    static_cast<void>(require_passphrase(header, passphrase));

    state_.volume().activate(mapper_name);
}

void FakeVolumeBackendPort::activate_by_key_file(const domain::ContainerPath &container_path,
                                                 const domain::MapperName &mapper_name,
                                                 const domain::KeyFilePath &key_file)
{
    const auto &header = state_.access_header(__func__, container_path);

    if (!header.accepts_key_file(key_file))
    {
        throw domain::OperationException("Ключевой файл не подходит для разблокировки");
    }

    state_.volume().activate(mapper_name);
}

void FakeVolumeBackendPort::deactivate_container(const domain::MapperName &mapper_name)
{
    state_.history().invoke(__func__, mapper_name.value());
    state_.volume().require_mapper(mapper_name);

    if (state_.files().mount_point())
    {
        throw domain::OperationException("Файловая система ещё смонтирована");
    }

    state_.volume().mapper_name_.reset();
}

FakeVolumeDiagnosticsPort::FakeVolumeDiagnosticsPort(FakeStorageState &state) noexcept
    : state_(state)
{
}

bool FakeVolumeDiagnosticsPort::is_luks_container(const domain::ContainerPath &container_path) const
{
    state_.history().invoke(__func__, container_path.value().native());
    state_.files().require_path(container_path);

    return state_.volume().has_header();
}

domain::VolumeMetadata
FakeVolumeDiagnosticsPort::inspect_volume(const domain::ContainerPath &container_path) const
{
    return state_.access_header(__func__, container_path).metadata();
}

bool FakeVolumeDiagnosticsPort::verify_passphrase(const domain::ContainerPath &container_path,
                                                  const domain::SecretBytes &passphrase) const
{
    const auto &header = state_.access_header(__func__, container_path);

    return header.find_passphrase(passphrase).has_value();
}

FakeKeySlotPort::FakeKeySlotPort(FakeStorageState &state) noexcept : state_(state) {}

std::size_t FakeKeySlotPort::add_passphrase_slot(const domain::ContainerPath &container_path,
                                                 const domain::SecretBytes &current_passphrase,
                                                 const domain::SecretBytes &new_passphrase)
{
    auto &header = state_.access_header(__func__, container_path);

    static_cast<void>(require_passphrase(header, current_passphrase));

    const auto slot_number = header.available_slot();
    header.passphrases_.emplace(slot_number, store_secret(new_passphrase));

    return slot_number;
}

std::size_t FakeKeySlotPort::add_key_file_slot(const domain::ContainerPath &container_path,
                                               const domain::SecretBytes &current_passphrase,
                                               const domain::KeyFilePath &key_file)
{
    auto &header = state_.access_header(__func__, container_path);

    static_cast<void>(require_passphrase(header, current_passphrase));

    const auto slot_number = header.available_slot();
    header.key_files_.emplace(slot_number, key_file.value());

    return slot_number;
}

void FakeKeySlotPort::change_passphrase(const domain::ContainerPath &container_path,
                                        const domain::SecretBytes &current_passphrase,
                                        const domain::SecretBytes &new_passphrase)
{
    auto &header = state_.access_header(__func__, container_path);
    const auto slot_number = require_passphrase(header, current_passphrase);

    header.passphrases_.at(slot_number) = store_secret(new_passphrase);
}

void FakeKeySlotPort::remove_key_slot(const domain::ContainerPath &container_path,
                                      std::size_t slot_number)
{
    auto &header = state_.access_header(__func__, container_path);

    const auto removed_passphrases = header.passphrases_.erase(slot_number);
    const auto removed_key_files = header.key_files_.erase(slot_number);

    if (removed_passphrases + removed_key_files == 0)
    {
        throw domain::OperationException("Ключевой слот отсутствует");
    }
}

std::size_t FakeKeySlotPort::count_active_slots(const domain::ContainerPath &container_path) const
{
    const auto &header = state_.access_header(__func__, container_path);

    return header.passphrases_.size() + header.key_files_.size();
}

FakeHeaderBackupPort::FakeHeaderBackupPort(FakeBackupState &state) noexcept : state_(state) {}

void FakeHeaderBackupPort::backup_header(const domain::ContainerPath &container_path,
                                         const std::filesystem::path &backup_path)
{
    const auto &header = state_.storage_.access_header(__func__, container_path);

    if (backup_path.empty())
    {
        throw domain::OperationException("Не указан путь к резервной копии");
    }

    state_.backups_.insert_or_assign(backup_path, header);
}

void FakeHeaderBackupPort::restore_header(const domain::ContainerPath &container_path,
                                          const std::filesystem::path &backup_path)
{
    auto &header = state_.storage_.access_header(__func__, container_path);

    const auto backup = state_.backups_.find(backup_path);
    if (backup == state_.backups_.end())
    {
        throw domain::OperationException("Резервная копия заголовка LUKS2 не найдена");
    }

    header = backup->second;
}

FakeSecretProviderPort::FakeSecretProviderPort(FakeSecretState &state) noexcept : state_(state) {}

domain::SecretBytes FakeSecretProviderPort::read_passphrase(std::string_view prompt)
{
    state_.prompt_ = prompt;

    return copy_secret(state_.passphrase_);
}

void FakeSecretProviderPort::validate_key_file_permissions(
    const domain::KeyFilePath &key_file) const
{
    if (state_.key_file_.value() != key_file.value())
    {
        throw domain::ValidationException("Недопустимые права доступа к ключевому файлу");
    }
}

FakeAuditLoggerPort::FakeAuditLoggerPort(FakeHistory &history) noexcept : history_(history) {}

void FakeAuditLoggerPort::log_information(std::string_view message) noexcept
{
    history_.record("information", message);
}

void FakeAuditLoggerPort::log_warning(std::string_view message) noexcept
{
    history_.record("warning", message);
}

void FakeAuditLoggerPort::log_error(std::string_view message) noexcept
{
    history_.record("error", message);
}

}