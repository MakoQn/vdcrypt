#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "fake_ports.hpp"
#include "vdcrypt/application/close_container_use_case.hpp"
#include "vdcrypt/application/create_container_use_case.hpp"
#include "vdcrypt/application/header_backup_use_case.hpp"
#include "vdcrypt/application/inspect_volume_use_case.hpp"
#include "vdcrypt/application/manage_key_slots_use_case.hpp"
#include "vdcrypt/application/open_container_use_case.hpp"
#include "vdcrypt/application/use_case_requests.hpp"
#include "vdcrypt/domain/exceptions.hpp"
#include "vdcrypt/domain/value_objects.hpp"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace vdcrypt::tests
{

namespace
{

const domain::ContainerPath image_path{"/data/vault.img"};
const domain::ContainerPath loop_path{"/dev/loop0"};
const domain::MapperName mapper_name{"vault"};
const domain::KeyFilePath key_file{"/keys/vault.key"};
const std::filesystem::path mount_point{"/mnt/vault"};
const std::filesystem::path backup_path{"/backups/vault.header"};

const domain::ContainerConfiguration configuration{image_path, mapper_name, 64};

const domain::VolumeFormatProfile format_profile{
    domain::CipherSpecification{"aes", "xts-plain64", 256}, 512,
    domain::KeyDerivationFunction::Argon2i};

constexpr std::string_view initial_secret = "Initial-Passphrase-7421";
constexpr std::string_view additional_secret = "Additional-Passphrase-8135";
constexpr std::string_view replacement_secret = "Replacement-Passphrase-9264";
constexpr std::string_view rejected_secret = "Rejected-Passphrase-5378";

constexpr std::string_view volume_uuid = "de305d54-75b4-431b-adb2-eb6b9e546014";

const std::vector<std::string> creation_sequence{"create_image_file /data/vault.img",
                                                 "attach_image /data/vault.img",
                                                 "format_container /dev/loop0",
                                                 "activate_by_passphrase /dev/loop0",
                                                 "format_ext4 vault",
                                                 "deactivate_container vault",
                                                 "detach_loop /dev/loop0"};

[[nodiscard]] domain::SecretBytes make_secret(std::string_view text)
{
    const auto bytes = std::as_bytes(std::span{text.data(), text.size()});

    return domain::SecretBytes{std::vector<std::byte>{bytes.begin(), bytes.end()}};
}

template <typename Operation>
void require_operation_failure(Operation operation, std::string_view expected_message)
{
    try
    {
        operation();
    }
    catch (const domain::OperationException &failure)
    {
        REQUIRE(std::string_view{failure.what()} == expected_message);
        return;
    }

    FAIL("Ожидалось исключение доменной операции");
}

void require_entries(const FakeHistory &history, const std::vector<std::string> &expected)
{
    REQUIRE(history.entries() == expected);
}

void require_no_secrets(const FakeHistory &history)
{
    REQUIRE_FALSE(history.entries().empty());

    for (const auto &entry : history.entries())
    {
        REQUIRE_FALSE(entry.contains(initial_secret));
        REQUIRE_FALSE(entry.contains(additional_secret));
        REQUIRE_FALSE(entry.contains(replacement_secret));
        REQUIRE_FALSE(entry.contains(rejected_secret));
    }
}

void create_container(FakeStorageState &state)
{
    FakeFileSystemPort file_system{state};
    FakeLoopDevicePort loop_device{state};
    FakeVolumeBackendPort volume_backend{state};

    application::CreateContainerUseCase scenario{file_system, loop_device, volume_backend};

    scenario.execute(configuration, format_profile, make_secret(initial_secret));
}

void prepare_image(FakeStorageState &state)
{
    FakeFileSystemPort file_system{state};
    FakeVolumeBackendPort volume_backend{state};

    file_system.create_image_file(configuration);
    volume_backend.format_container(image_path, format_profile, make_secret(initial_secret));
    volume_backend.activate_by_passphrase(image_path, mapper_name, make_secret(initial_secret));
    file_system.format_ext4(mapper_name);
    volume_backend.deactivate_container(mapper_name);

    state.history().clear();
}

void attach_existing_image(FakeStorageState &state)
{
    FakeLoopDevicePort loop_device{state};

    const auto connected_path = loop_device.attach_image(image_path);

    REQUIRE(connected_path.value() == loop_path.value());

    state.history().clear();
}

void prepare_opening(FakeStorageState &state, bool external_loop)
{
    prepare_image(state);

    FakeKeySlotPort key_slots{state};
    const auto slot_number =
        key_slots.add_key_file_slot(image_path, make_secret(initial_secret), key_file);

    REQUIRE(slot_number == 1U);

    if (external_loop)
    {
        attach_existing_image(state);
    }

    state.history().clear();
}

[[nodiscard]] application::OpenContainerRequest make_open_request(bool external_loop,
                                                                  bool with_mount_point)
{
    const auto &path = external_loop ? loop_path : image_path;
    std::optional<std::filesystem::path> requested_mount;

    if (with_mount_point)
    {
        requested_mount = mount_point;
    }

    return application::OpenContainerRequest{path, mapper_name, std::move(requested_mount)};
}

void open_container(FakeStorageState &state, const application::OpenContainerRequest &request,
                    bool with_key_file)
{
    FakeLoopDevicePort loop_device{state};
    FakeVolumeBackendPort volume_backend{state};
    FakeFileSystemPort file_system{state};

    application::OpenContainerUseCase scenario{loop_device, volume_backend, file_system};

    if (with_key_file)
    {
        scenario.open_with_key_file(request, key_file);
        return;
    }

    scenario.open_with_passphrase(request, make_secret(initial_secret));
}

[[nodiscard]] std::vector<std::string> opening_sequence(bool external_loop, bool with_key_file,
                                                        bool with_mount_point)
{
    std::vector<std::string> expected;

    if (!external_loop)
    {
        expected.emplace_back("find_loop_for_image /data/vault.img");
        expected.emplace_back("attach_image /data/vault.img");
    }

    expected.emplace_back(with_key_file ? "activate_by_key_file /dev/loop0"
                                        : "activate_by_passphrase /dev/loop0");

    if (with_mount_point)
    {
        expected.emplace_back("mount_mapper /mnt/vault");
    }

    return expected;
}

void prepare_active_container(FakeStorageState &state, bool with_mount_point)
{
    prepare_image(state);
    attach_existing_image(state);

    FakeVolumeBackendPort volume_backend{state};
    FakeFileSystemPort file_system{state};

    volume_backend.activate_by_passphrase(loop_path, mapper_name, make_secret(initial_secret));

    if (with_mount_point)
    {
        file_system.mount_mapper(mapper_name, mount_point);
    }

    state.history().clear();
}

void close_container(FakeStorageState &state, const domain::ContainerPath &container_path,
                     const std::optional<std::filesystem::path> &requested_mount)
{
    FakeFileSystemPort file_system{state};
    FakeVolumeBackendPort volume_backend{state};
    FakeLoopDevicePort loop_device{state};

    application::CloseContainerUseCase scenario{file_system, volume_backend, loop_device};

    scenario.execute(container_path, mapper_name, requested_mount);
}

void require_creation_rollback(FakeStorageState &state, const std::string &operation,
                               const std::vector<std::string> &cleanup)
{
    const std::string message =
        operation == "create_image_file" ? "ENOSPC" : "Сбой операции " + operation;

    state.history().fail_next(operation, message);

    require_operation_failure([&] { create_container(state); }, message);

    auto expected = creation_sequence;
    const auto position = std::ranges::find_if(expected, [&](const std::string &entry)
                                               { return entry.starts_with(operation + " "); });

    REQUIRE(position != expected.end());

    expected.erase(position + 1, expected.end());
    expected.insert(expected.end(), cleanup.begin(), cleanup.end());

    require_entries(state.history(), expected);

    REQUIRE_FALSE(state.files().image_path().has_value());
    REQUIRE_FALSE(state.files().loop_attached());
    REQUIRE_FALSE(state.files().mount_point().has_value());
    REQUIRE_FALSE(state.volume().has_header());
    REQUIRE_FALSE(state.volume().ext4_formatted());
}

void require_closed_container(FakeStorageState &state)
{
    REQUIRE(state.files().image_path().has_value());
    REQUIRE(*state.files().image_path() == image_path.value());
    REQUIRE_FALSE(state.files().loop_attached());
    REQUIRE_FALSE(state.files().mount_point().has_value());
    REQUIRE_FALSE(state.volume().mapper_name().has_value());
    REQUIRE(state.volume().has_header());
    REQUIRE(state.volume().ext4_formatted());
}

}

TEST_CASE("Запрос открытия отклоняет недопустимую точку монтирования", "[application][requests]")
{
    const std::filesystem::path empty_path;
    const std::filesystem::path invalid_path{std::string{"/mnt/a\0b", 8}};

    REQUIRE_THROWS_AS((application::OpenContainerRequest{image_path, mapper_name, empty_path}),
                      domain::ValidationException);

    REQUIRE_THROWS_AS((application::OpenContainerRequest{image_path, mapper_name, invalid_path}),
                      domain::ValidationException);
}

TEST_CASE("Запросы сохраняют необязательные параметры", "[application][requests]")
{
    const application::OpenContainerRequest opening{image_path, mapper_name, mount_point};
    const application::CrypttabRequest integration{image_path, mapper_name, key_file};

    REQUIRE(opening.container_path().value() == image_path.value());
    REQUIRE(opening.mapper_name().value() == mapper_name.value());
    REQUIRE(opening.mount_point().has_value());
    REQUIRE(*opening.mount_point() == mount_point);

    REQUIRE(integration.container_path().value() == image_path.value());
    REQUIRE(integration.mapper_name().value() == mapper_name.value());
    REQUIRE(integration.key_file().has_value());
    REQUIRE(integration.key_file()->value() == key_file.value());
}

TEST_CASE("Пустые части конфигурации системной интеграции отклоняются", "[application][requests]")
{
    REQUIRE_THROWS_AS((application::SystemIntegrationConfig{"", "[Unit]"}),
                      domain::ValidationException);

    REQUIRE_THROWS_AS((application::SystemIntegrationConfig{"vault", ""}),
                      domain::ValidationException);
}

TEST_CASE("Создание контейнера выполняет полный цикл операций", "[application][create]")
{
    FakeStorageState state;

    create_container(state);

    require_entries(state.history(), creation_sequence);
    require_closed_container(state);

    FakeVolumeDiagnosticsPort diagnostics{state};
    const auto metadata = diagnostics.inspect_volume(image_path);

    REQUIRE(metadata.format_profile().sector_size_bytes() == 512U);
    REQUIRE(metadata.format_profile().cipher_specification().key_size_bits() == 256U);
    REQUIRE(metadata.format_profile().key_derivation_function() ==
            domain::KeyDerivationFunction::Argon2i);
    REQUIRE(metadata.active_key_slots().size() == 1U);
    REQUIRE(diagnostics.verify_passphrase(image_path, make_secret(initial_secret)));
}

TEST_CASE("Недостаток места при создании не оставляет ресурсов", "[application][create][rollback]")
{
    FakeStorageState state;

    require_creation_rollback(state, "create_image_file", {});

    REQUIRE_FALSE(state.volume().mapper_name().has_value());
}

TEST_CASE("Ошибка подключения loop-устройства приводит к удалению образа",
          "[application][create][rollback]")
{
    FakeStorageState state;

    require_creation_rollback(state, "attach_image", {"remove_image_file /data/vault.img"});

    REQUIRE_FALSE(state.volume().mapper_name().has_value());
}

TEST_CASE("Ошибка форматирования LUKS2 приводит к отключению устройства и удалению образа",
          "[application][create][rollback]")
{
    FakeStorageState state;

    require_creation_rollback(state, "format_container",
                              {"detach_loop /dev/loop0", "remove_image_file /data/vault.img"});

    REQUIRE_FALSE(state.volume().mapper_name().has_value());
}

TEST_CASE("Ошибка активации создаваемого тома освобождает полученные ресурсы",
          "[application][create][rollback]")
{
    FakeStorageState state;

    require_creation_rollback(state, "activate_by_passphrase",
                              {"detach_loop /dev/loop0", "remove_image_file /data/vault.img"});

    REQUIRE_FALSE(state.volume().mapper_name().has_value());
}

TEST_CASE("Ошибка форматирования ext4 вызывает полный обратный откат",
          "[application][create][rollback]")
{
    FakeStorageState state;

    require_creation_rollback(state, "format_ext4",
                              {"deactivate_container vault", "detach_loop /dev/loop0",
                               "remove_image_file /data/vault.img"});

    REQUIRE_FALSE(state.volume().mapper_name().has_value());
}

TEST_CASE("Вторичная ошибка деактивации сохраняет исходную ошибку форматирования",
          "[application][create][rollback]")
{
    FakeStorageState state;

    state.history().fail_next("deactivate_container", "Вторичная ошибка деактивации");

    require_creation_rollback(state, "format_ext4",
                              {"deactivate_container vault", "detach_loop /dev/loop0",
                               "remove_image_file /data/vault.img"});

    REQUIRE(state.volume().mapper_name().has_value());
    REQUIRE(*state.volume().mapper_name() == mapper_name.value());
}

TEST_CASE("Ошибка штатной деактивации приводит к повторной попытке при откате",
          "[application][create][rollback]")
{
    FakeStorageState state;

    require_creation_rollback(state, "deactivate_container",
                              {"deactivate_container vault", "detach_loop /dev/loop0",
                               "remove_image_file /data/vault.img"});

    REQUIRE_FALSE(state.volume().mapper_name().has_value());
}

TEST_CASE("Ошибка штатного отключения loop-устройства приводит к повторной попытке",
          "[application][create][rollback]")
{
    FakeStorageState state;

    require_creation_rollback(state, "detach_loop",
                              {"detach_loop /dev/loop0", "remove_image_file /data/vault.img"});

    REQUIRE_FALSE(state.volume().mapper_name().has_value());
}

TEST_CASE("Открытие контейнера поддерживает оба способа разблокировки и монтирование",
          "[application][open]")
{
    const bool external_loop = GENERATE(false, true);
    const bool with_key_file = GENERATE(false, true);
    const bool with_mount_point = GENERATE(false, true);

    CAPTURE(external_loop, with_key_file, with_mount_point);

    FakeStorageState state;
    prepare_opening(state, external_loop);

    const auto request = make_open_request(external_loop, with_mount_point);

    open_container(state, request, with_key_file);

    require_entries(state.history(),
                    opening_sequence(external_loop, with_key_file, with_mount_point));

    REQUIRE(state.files().loop_attached());
    REQUIRE(state.volume().mapper_name().has_value());
    REQUIRE(*state.volume().mapper_name() == mapper_name.value());
    REQUIRE(state.files().mount_point() == request.mount_point());
}

TEST_CASE("Повторное открытие подключённого файла-образа запрещено", "[application][open]")
{
    const bool with_key_file = GENERATE(false, true);

    FakeStorageState state;
    prepare_opening(state, true);

    const auto request = make_open_request(false, false);

    require_operation_failure([&] { open_container(state, request, with_key_file); },
                              "Контейнер уже подключён к loop-устройству");

    require_entries(state.history(), {"find_loop_for_image /data/vault.img"});

    REQUIRE(state.files().loop_attached());
    REQUIRE_FALSE(state.volume().mapper_name().has_value());
}

TEST_CASE("Ошибка активации отключает только самостоятельно подключённое устройство",
          "[application][open][rollback]")
{
    const bool external_loop = GENERATE(false, true);
    const bool with_key_file = GENERATE(false, true);

    CAPTURE(external_loop, with_key_file);

    FakeStorageState state;
    prepare_opening(state, external_loop);

    const auto request = make_open_request(external_loop, true);
    const auto operation = with_key_file ? "activate_by_key_file" : "activate_by_passphrase";

    state.history().fail_next(operation, "Ошибка активации");

    require_operation_failure([&] { open_container(state, request, with_key_file); },
                              "Ошибка активации");

    auto expected = opening_sequence(external_loop, with_key_file, false);
    if (!external_loop)
    {
        expected.emplace_back("detach_loop /dev/loop0");
    }

    require_entries(state.history(), expected);
    REQUIRE(state.files().loop_attached() == external_loop);
    REQUIRE_FALSE(state.volume().mapper_name().has_value());
    REQUIRE_FALSE(state.files().mount_point().has_value());
    REQUIRE(state.files().image_path().has_value());
}

TEST_CASE("Ошибка монтирования деактивирует маппер и сохраняет внешнее подключение",
          "[application][open][rollback]")
{
    const bool external_loop = GENERATE(false, true);
    const bool with_key_file = GENERATE(false, true);

    CAPTURE(external_loop, with_key_file);

    FakeStorageState state;
    prepare_opening(state, external_loop);

    const auto request = make_open_request(external_loop, true);

    state.history().fail_next("mount_mapper", "Ошибка монтирования");

    require_operation_failure([&] { open_container(state, request, with_key_file); },
                              "Ошибка монтирования");

    auto expected = opening_sequence(external_loop, with_key_file, true);
    expected.emplace_back("deactivate_container vault");

    if (!external_loop)
    {
        expected.emplace_back("detach_loop /dev/loop0");
    }

    require_entries(state.history(), expected);
    REQUIRE(state.files().loop_attached() == external_loop);
    REQUIRE_FALSE(state.volume().mapper_name().has_value());
    REQUIRE_FALSE(state.files().mount_point().has_value());
    REQUIRE(state.files().image_path().has_value());
}

TEST_CASE("Вторичная ошибка при открытии не прерывает освобождение loop-устройства",
          "[application][open][rollback]")
{
    FakeStorageState state;
    prepare_opening(state, false);

    const auto request = make_open_request(false, true);

    state.history().fail_next("mount_mapper", "Исходная ошибка монтирования");
    state.history().fail_next("deactivate_container", "Вторичная ошибка деактивации");

    require_operation_failure([&] { open_container(state, request, false); },
                              "Исходная ошибка монтирования");

    auto expected = opening_sequence(false, false, true);
    expected.emplace_back("deactivate_container vault");
    expected.emplace_back("detach_loop /dev/loop0");

    require_entries(state.history(), expected);

    REQUIRE_FALSE(state.files().loop_attached());
    REQUIRE(state.files().image_path().has_value());
    REQUIRE(state.volume().mapper_name().has_value());
}

TEST_CASE("Закрытие контейнера соблюдает порядок освобождения ресурсов", "[application][close]")
{
    const bool direct_loop = GENERATE(false, true);
    const bool with_mount_point = GENERATE(false, true);

    CAPTURE(direct_loop, with_mount_point);

    FakeStorageState state;
    prepare_active_container(state, with_mount_point);

    const auto request = make_open_request(direct_loop, with_mount_point);

    close_container(state, request.container_path(), request.mount_point());

    std::vector<std::string> expected;

    if (with_mount_point)
    {
        expected.emplace_back("unmount_path /mnt/vault");
    }

    expected.emplace_back("deactivate_container vault");

    if (!direct_loop)
    {
        expected.emplace_back("find_loop_for_image /data/vault.img");
    }

    expected.emplace_back("detach_loop /dev/loop0");

    require_entries(state.history(), expected);
    require_closed_container(state);
}

TEST_CASE("Закрытие образа без найденного loop-устройства не вызывает отключение",
          "[application][close]")
{
    FakeStorageState state;
    prepare_image(state);

    FakeVolumeBackendPort volume_backend{state};
    volume_backend.activate_by_passphrase(image_path, mapper_name, make_secret(initial_secret));

    state.history().clear();

    close_container(state, image_path, std::nullopt);

    require_entries(state.history(),
                    {"deactivate_container vault", "find_loop_for_image /data/vault.img"});

    require_closed_container(state);
}

TEST_CASE("Ошибка размонтирования сохраняет активный маппер и loop-устройство",
          "[application][close]")
{
    FakeStorageState state;
    prepare_active_container(state, true);

    state.history().fail_next("unmount_path", "Точка монтирования занята");

    require_operation_failure([&] { close_container(state, image_path, mount_point); },
                              "Точка монтирования занята");

    require_entries(state.history(), {"unmount_path /mnt/vault"});

    REQUIRE(state.files().mount_point().has_value());
    REQUIRE(state.files().loop_attached());
    REQUIRE(state.volume().mapper_name().has_value());
}

TEST_CASE("Ошибка деактивации при закрытии сохраняет подключённое loop-устройство",
          "[application][close]")
{
    FakeStorageState state;
    prepare_active_container(state, false);

    state.history().fail_next("deactivate_container", "Маппер занят");

    require_operation_failure([&] { close_container(state, image_path, std::nullopt); },
                              "Маппер занят");

    require_entries(state.history(), {"deactivate_container vault"});

    REQUIRE(state.files().loop_attached());
    REQUIRE(state.volume().mapper_name().has_value());
}

TEST_CASE("Добавление ключевых слотов сохраняет оба способа разблокировки", "[application][slots]")
{
    FakeStorageState state;
    prepare_image(state);

    FakeHistory audit;
    FakeAuditLoggerPort logger{audit};
    FakeKeySlotPort key_slots{state};
    FakeLoopDevicePort loop_device{state};
    FakeVolumeDiagnosticsPort diagnostics{state};

    application::ManageKeySlotsUseCase scenario{key_slots, loop_device, logger};

    const auto first = scenario.add_passphrase_slot(image_path, make_secret(initial_secret),
                                                    make_secret(additional_secret));

    const auto second =
        scenario.add_key_file_slot(image_path, make_secret(initial_secret), key_file);

    REQUIRE(first == 1U);
    REQUIRE(second == 2U);
    REQUIRE(key_slots.count_active_slots(image_path) == 3U);
    REQUIRE(diagnostics.verify_passphrase(image_path, make_secret(additional_secret)));

    FakeVolumeBackendPort volume_backend{state};
    volume_backend.activate_by_key_file(image_path, mapper_name, key_file);

    REQUIRE(state.volume().mapper_name().has_value());

    require_entries(audit, {"information Добавлен ключевой слот с новой фразой-паролем",
                            "information Добавлен ключевой слот для ключевого файла"});

    require_no_secrets(audit);
}

TEST_CASE("Смена фразы-пароля заменяет секрет существующего ключевого слота",
          "[application][slots]")
{
    FakeStorageState state;
    prepare_image(state);

    FakeHistory audit;
    FakeAuditLoggerPort logger{audit};
    FakeKeySlotPort key_slots{state};
    FakeLoopDevicePort loop_device{state};
    FakeVolumeDiagnosticsPort diagnostics{state};

    application::ManageKeySlotsUseCase scenario{key_slots, loop_device, logger};

    scenario.change_passphrase(image_path, make_secret(initial_secret),
                               make_secret(replacement_secret));

    require_entries(state.history(),
                    {"find_loop_for_image /data/vault.img", "change_passphrase /data/vault.img"});

    REQUIRE_FALSE(diagnostics.verify_passphrase(image_path, make_secret(initial_secret)));
    REQUIRE(diagnostics.verify_passphrase(image_path, make_secret(replacement_secret)));
    REQUIRE(key_slots.count_active_slots(image_path) == 1U);

    require_entries(audit, {"information Фраза-пароль зашифрованного тома изменена"});
    require_no_secrets(audit);
}

TEST_CASE("Удаление ключевого слота использует подключённое loop-устройство",
          "[application][slots]")
{
    FakeStorageState state;
    prepare_opening(state, true);

    FakeHistory audit;
    FakeAuditLoggerPort logger{audit};
    FakeKeySlotPort key_slots{state};
    FakeLoopDevicePort loop_device{state};
    FakeVolumeDiagnosticsPort diagnostics{state};

    application::ManageKeySlotsUseCase scenario{key_slots, loop_device, logger};

    scenario.remove_key_slot(image_path, 0U);

    require_entries(state.history(),
                    {"find_loop_for_image /data/vault.img", "count_active_slots /dev/loop0",
                     "remove_key_slot /dev/loop0"});

    REQUIRE(key_slots.count_active_slots(loop_path) == 1U);
    REQUIRE_FALSE(diagnostics.verify_passphrase(loop_path, make_secret(initial_secret)));
    REQUIRE(state.files().loop_attached());

    const auto metadata = diagnostics.inspect_volume(loop_path);

    REQUIRE(metadata.active_key_slots().size() == 1U);
    REQUIRE(metadata.active_key_slots().front() == 1U);

    require_entries(audit, {"information Ключевой слот зашифрованного тома удалён"});
    require_no_secrets(audit);
}

TEST_CASE("Удаление последнего активного ключевого слота строго запрещено",
          "[application][slots][protection]")
{
    const bool no_active_slots = GENERATE(false, true);

    FakeStorageState state;
    prepare_image(state);

    FakeHistory audit;
    FakeAuditLoggerPort logger{audit};
    FakeKeySlotPort key_slots{state};
    FakeLoopDevicePort loop_device{state};

    application::ManageKeySlotsUseCase scenario{key_slots, loop_device, logger};

    if (no_active_slots)
    {
        key_slots.remove_key_slot(image_path, 0U);
    }

    state.history().clear();

    require_operation_failure([&] { scenario.remove_key_slot(image_path, 0U); },
                              "Нельзя удалить последний активный ключевой слот");

    require_entries(state.history(),
                    {"find_loop_for_image /data/vault.img", "count_active_slots /data/vault.img"});

    REQUIRE(key_slots.count_active_slots(image_path) == (no_active_slots ? 0U : 1U));

    require_entries(audit, {"warning Нельзя удалить последний активный ключевой слот"});
    require_no_secrets(audit);
}

TEST_CASE("Прямой путь к loop-устройству используется без повторного поиска",
          "[application][slots]")
{
    FakeStorageState state;
    prepare_image(state);
    attach_existing_image(state);

    FakeHistory audit;
    FakeAuditLoggerPort logger{audit};
    FakeKeySlotPort key_slots{state};
    FakeLoopDevicePort loop_device{state};

    application::ManageKeySlotsUseCase scenario{key_slots, loop_device, logger};

    const auto slot_number =
        scenario.add_key_file_slot(loop_path, make_secret(initial_secret), key_file);

    REQUIRE(slot_number == 1U);

    require_entries(state.history(), {"add_key_file_slot /dev/loop0"});

    REQUIRE(state.files().loop_attached());
    REQUIRE(key_slots.count_active_slots(loop_path) == 2U);

    require_no_secrets(audit);
}

TEST_CASE("Неверная фраза-пароль не позволяет добавить ключевой слот", "[application][slots]")
{
    FakeStorageState state;
    prepare_image(state);

    FakeHistory audit;
    FakeAuditLoggerPort logger{audit};
    FakeKeySlotPort key_slots{state};
    FakeLoopDevicePort loop_device{state};

    application::ManageKeySlotsUseCase scenario{key_slots, loop_device, logger};

    require_operation_failure(
        [&]
        {
            static_cast<void>(scenario.add_passphrase_slot(image_path, make_secret(rejected_secret),
                                                           make_secret(additional_secret)));
        },
        "Неверная фраза-пароль");

    REQUIRE(key_slots.count_active_slots(image_path) == 1U);
    REQUIRE(audit.entries().empty());
}

TEST_CASE("Создание резервной копии возвращает предупреждение о потере данных",
          "[application][backup]")
{
    FakeStorageState state;
    prepare_image(state);

    FakeBackupState backups{state};
    FakeHeaderBackupPort header_backup{backups};
    FakeHistory audit;
    FakeAuditLoggerPort logger{audit};

    application::HeaderBackupUseCase scenario{header_backup, logger};

    const auto warning = scenario.backup_header(image_path, backup_path);

    REQUIRE(backups.contains(backup_path));
    REQUIRE(warning.contains("LUKS2"));
    REQUIRE(warning.contains("резервной копии"));
    REQUIRE(warning.contains("безвозвратной потере данных"));

    require_entries(state.history(), {"backup_header /data/vault.img"});

    require_entries(audit,
                    {"warning " + warning, "information Создана резервная копия заголовка LUKS2"});

    require_no_secrets(audit);
}

TEST_CASE("Восстановление заголовка возвращает сохранённые ключевые слоты", "[application][backup]")
{
    FakeStorageState state;
    prepare_image(state);

    FakeBackupState backups{state};
    FakeHeaderBackupPort header_backup{backups};
    FakeKeySlotPort key_slots{state};
    FakeVolumeDiagnosticsPort diagnostics{state};
    FakeHistory audit;
    FakeAuditLoggerPort logger{audit};

    application::HeaderBackupUseCase scenario{header_backup, logger};

    header_backup.backup_header(image_path, backup_path);
    key_slots.change_passphrase(image_path, make_secret(initial_secret),
                                make_secret(replacement_secret));

    REQUIRE(diagnostics.verify_passphrase(image_path, make_secret(replacement_secret)));

    state.history().clear();

    const auto result = scenario.restore_header(image_path, backup_path);

    require_entries(state.history(), {"restore_header /data/vault.img"});

    REQUIRE(result.contains("Заголовок LUKS2 восстановлен"));
    REQUIRE(result.contains("ключевых слотов"));
    REQUIRE(diagnostics.verify_passphrase(image_path, make_secret(initial_secret)));
    REQUIRE_FALSE(diagnostics.verify_passphrase(image_path, make_secret(replacement_secret)));

    require_entries(audit, {"warning Восстановление заголовка LUKS2 заменит область ключевых "
                            "слотов содержимым резервной копии",
                            "information Заголовок LUKS2 восстановлен из резервной копии"});

    require_no_secrets(audit);
}

TEST_CASE("Отсутствующая резервная копия не приводит к записи сообщения об успехе",
          "[application][backup]")
{
    FakeStorageState state;
    prepare_image(state);

    FakeBackupState backups{state};
    FakeHeaderBackupPort header_backup{backups};
    FakeHistory audit;
    FakeAuditLoggerPort logger{audit};

    application::HeaderBackupUseCase scenario{header_backup, logger};

    require_operation_failure(
        [&] { static_cast<void>(scenario.restore_header(image_path, backup_path)); },
        "Резервная копия заголовка LUKS2 не найдена");

    REQUIRE(audit.entries().size() == 1U);
    REQUIRE(audit.entries().front().starts_with("warning "));
    REQUIRE(audit.entries().front().contains("ключевых слотов"));

    FakeVolumeDiagnosticsPort diagnostics{state};

    REQUIRE(diagnostics.verify_passphrase(image_path, make_secret(initial_secret)));
    require_no_secrets(audit);
}

TEST_CASE("Диагностика различает обычный образ и контейнер LUKS2", "[application][inspect]")
{
    FakeStorageState state;
    FakeFileSystemPort file_system{state};
    FakeVolumeBackendPort volume_backend{state};
    FakeVolumeDiagnosticsPort diagnostics{state};
    FakeHistory audit;
    FakeAuditLoggerPort logger{audit};

    application::InspectVolumeUseCase scenario{diagnostics, logger};

    file_system.create_image_file(configuration);

    REQUIRE_FALSE(scenario.is_luks_container(image_path));

    volume_backend.format_container(image_path, format_profile, make_secret(initial_secret));

    REQUIRE(scenario.is_luks_container(image_path));

    const auto metadata = scenario.inspect_volume(image_path);

    REQUIRE(metadata.volume_uuid() == volume_uuid);
    REQUIRE(metadata.active_key_slots().size() == 1U);
    REQUIRE(metadata.active_key_slots().front() == 0U);
    REQUIRE(metadata.format_profile().sector_size_bytes() == 512U);
    REQUIRE(metadata.format_profile().cipher_specification().cipher_name() == "aes");
    REQUIRE(metadata.format_profile().cipher_specification().key_size_bits() == 256U);
    REQUIRE_FALSE(state.volume().mapper_name().has_value());
}

TEST_CASE("Проверка фразы-пароля записывает результат без раскрытия секрета",
          "[application][inspect]")
{
    FakeStorageState state;
    prepare_image(state);

    FakeVolumeDiagnosticsPort diagnostics{state};
    FakeHistory audit;
    FakeAuditLoggerPort logger{audit};

    application::InspectVolumeUseCase scenario{diagnostics, logger};

    REQUIRE(scenario.verify_passphrase(image_path, make_secret(initial_secret)));
    REQUIRE_FALSE(scenario.verify_passphrase(image_path, make_secret(rejected_secret)));

    require_entries(state.history(),
                    {"verify_passphrase /data/vault.img", "verify_passphrase /data/vault.img"});

    require_entries(audit, {"information Фраза-пароль успешно проверена",
                            "warning Проверка фразы-пароля завершилась отказом"});

    require_no_secrets(audit);
    require_no_secrets(state.history());

    REQUIRE_FALSE(state.volume().mapper_name().has_value());
    REQUIRE_FALSE(state.files().loop_attached());
}

TEST_CASE("Системная интеграция файла-образа формирует запись crypttab и службу systemd",
          "[application][inspect][integration]")
{
    const bool with_key_file = GENERATE(false, true);

    FakeStorageState state;
    prepare_image(state);

    FakeVolumeDiagnosticsPort diagnostics{state};
    FakeHistory audit;
    FakeAuditLoggerPort logger{audit};

    application::InspectVolumeUseCase scenario{diagnostics, logger};

    const auto requested_key =
        with_key_file ? std::optional<domain::KeyFilePath>{key_file} : std::nullopt;

    const application::CrypttabRequest request{image_path, mapper_name, requested_key};
    const auto result = scenario.generate_system_integration(request);

    const std::string key_field = with_key_file ? "/keys/vault.key" : "none";
    const auto expected =
        "vault UUID=" + std::string{volume_uuid} + " " + key_field + " luks,nofail";

    REQUIRE(result.crypttab_entry() == expected);
    REQUIRE(result.systemd_unit().contains("RequiresMountsFor=\"/data/vault.img\""));
    REQUIRE(result.systemd_unit().contains("After=local-fs-pre.target"));
    REQUIRE(result.systemd_unit().contains(
        "ExecStart=:/usr/sbin/losetup --find --nooverlap -- \"/data/vault.img\""));
    REQUIRE(result.systemd_unit().contains("RequiredBy=systemd-cryptsetup@vault.service"));

    require_entries(state.history(), {"inspect_volume /data/vault.img"});
    require_entries(audit,
                    {"information Сформирована конфигурация системной интеграции контейнера"});
    require_no_secrets(audit);
}

TEST_CASE("Интеграция loop-устройства ожидает появление тома по идентификатору",
          "[application][inspect][integration]")
{
    FakeStorageState state;
    prepare_image(state);
    attach_existing_image(state);

    FakeVolumeDiagnosticsPort diagnostics{state};
    FakeHistory audit;
    FakeAuditLoggerPort logger{audit};

    application::InspectVolumeUseCase scenario{diagnostics, logger};

    const application::CrypttabRequest request{loop_path, mapper_name, std::nullopt};
    const auto result = scenario.generate_system_integration(request);

    const auto expected_entry = "vault UUID=" + std::string{volume_uuid} + " none luks,nofail";
    const auto expected_device = "/dev/disk/by-uuid/" + std::string{volume_uuid};

    REQUIRE(result.crypttab_entry() == expected_entry);
    REQUIRE(
        result.systemd_unit().contains("ExecStart=/usr/bin/test -b \"" + expected_device + "\""));
    REQUIRE(result.systemd_unit().contains("Requires=dev-disk-by\\x2duuid-"));
    REQUIRE(result.systemd_unit().contains("After=dev-disk-by\\x2duuid-"));
    REQUIRE_FALSE(result.systemd_unit().contains("losetup"));

    require_entries(state.history(), {"inspect_volume /dev/loop0"});
    require_entries(audit,
                    {"information Сформирована конфигурация системной интеграции контейнера"});

    REQUIRE(state.files().loop_attached());
}

TEST_CASE("Путь к ключевому файлу с пробелами отклоняется при генерации crypttab",
          "[application][inspect][integration]")
{
    FakeStorageState state;
    prepare_image(state);

    FakeVolumeDiagnosticsPort diagnostics{state};
    FakeHistory audit;
    FakeAuditLoggerPort logger{audit};

    application::InspectVolumeUseCase scenario{diagnostics, logger};

    const domain::KeyFilePath invalid_key{"/keys/private vault.key"};
    const application::CrypttabRequest request{image_path, mapper_name, invalid_key};

    REQUIRE_THROWS_AS(static_cast<void>(scenario.generate_system_integration(request)),
                      domain::ValidationException);

    require_entries(state.history(), {"inspect_volume /data/vault.img"});

    REQUIRE(audit.entries().empty());
}

TEST_CASE("Генерация системной интеграции требует существующего заголовка LUKS2",
          "[application][inspect][integration]")
{
    FakeStorageState state;
    FakeFileSystemPort file_system{state};
    FakeVolumeDiagnosticsPort diagnostics{state};
    FakeHistory audit;
    FakeAuditLoggerPort logger{audit};

    file_system.create_image_file(configuration);
    state.history().clear();

    application::InspectVolumeUseCase scenario{diagnostics, logger};

    const application::CrypttabRequest request{image_path, mapper_name, std::nullopt};

    require_operation_failure([&]
                              { static_cast<void>(scenario.generate_system_integration(request)); },
                              "Заголовок LUKS2 отсутствует");

    require_entries(state.history(), {"inspect_volume /data/vault.img"});

    REQUIRE(audit.entries().empty());
}

TEST_CASE("Дефис в имени маппера экранируется в имени службы systemd",
          "[application][inspect][integration]")
{
    FakeStorageState state;
    prepare_image(state);

    FakeVolumeDiagnosticsPort diagnostics{state};
    FakeHistory audit;
    FakeAuditLoggerPort logger{audit};

    application::InspectVolumeUseCase scenario{diagnostics, logger};

    const domain::MapperName composite_name{"private-vault"};
    const application::CrypttabRequest request{image_path, composite_name, std::nullopt};

    const auto result = scenario.generate_system_integration(request);

    REQUIRE(result.crypttab_entry().starts_with("private-vault UUID="));
    REQUIRE(result.systemd_unit().contains("systemd-cryptsetup@private\\x2dvault.service"));

    require_no_secrets(audit);
}

TEST_CASE("Тестовый источник секретов выдаёт независимые буферы и проверяет ключевой файл",
          "[application][fake][secret]")
{
    FakeSecretState state{make_secret(initial_secret), key_file};
    FakeSecretProviderPort provider{state};

    const auto first = provider.read_passphrase("Введите фразу-пароль");
    const auto second = provider.read_passphrase("Повторите фразу-пароль");
    const auto expected = make_secret(initial_secret);

    REQUIRE(std::ranges::equal(first.bytes(), expected.bytes()));
    REQUIRE(std::ranges::equal(second.bytes(), expected.bytes()));
    REQUIRE(first.bytes().data() != second.bytes().data());
    REQUIRE(state.prompt() == "Повторите фразу-пароль");

    REQUIRE_NOTHROW(provider.validate_key_file_permissions(key_file));

    const domain::KeyFilePath denied_key{"/keys/denied.key"};

    REQUIRE_THROWS_AS(provider.validate_key_file_permissions(denied_key),
                      domain::ValidationException);
}

TEST_CASE("Тестовый журнал сохраняет порядок и уровни сообщений", "[application][fake][audit]")
{
    FakeHistory audit;
    FakeAuditLoggerPort logger{audit};

    logger.log_information("Операция начата");
    logger.log_warning("Обнаружено предупреждение");
    logger.log_error("Операция завершилась ошибкой");

    require_entries(audit, {"information Операция начата", "warning Обнаружено предупреждение",
                            "error Операция завершилась ошибкой"});

    require_no_secrets(audit);
}

}