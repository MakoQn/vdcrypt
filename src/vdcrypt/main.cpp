#include "vdcrypt/application/close_container_use_case.hpp"
#include "vdcrypt/application/create_container_use_case.hpp"
#include "vdcrypt/application/header_backup_use_case.hpp"
#include "vdcrypt/application/inspect_volume_use_case.hpp"
#include "vdcrypt/application/manage_key_slots_use_case.hpp"
#include "vdcrypt/application/open_container_use_case.hpp"
#include "vdcrypt/infrastructure/libcryptsetup_diagnostics_adapter.hpp"
#include "vdcrypt/infrastructure/libcryptsetup_header_adapter.hpp"
#include "vdcrypt/infrastructure/libcryptsetup_key_slot_adapter.hpp"
#include "vdcrypt/infrastructure/libcryptsetup_volume_adapter.hpp"
#include "vdcrypt/infrastructure/linux_filesystem_adapter.hpp"
#include "vdcrypt/infrastructure/linux_loop_device_adapter.hpp"
#include "vdcrypt/infrastructure/signal_handler.hpp"
#include "vdcrypt/infrastructure/syslog_audit_logger.hpp"
#include "vdcrypt/infrastructure/terminal_secret_provider.hpp"
#include "vdcrypt/presentation/cli_command_module.hpp"
#include "vdcrypt/presentation/cli_router.hpp"
#include "vdcrypt/presentation/close_cli_module.hpp"
#include "vdcrypt/presentation/create_cli_module.hpp"
#include "vdcrypt/presentation/diagnostics_cli_module.hpp"
#include "vdcrypt/presentation/header_cli_module.hpp"
#include "vdcrypt/presentation/key_cli_module.hpp"
#include "vdcrypt/presentation/open_cli_module.hpp"

#include <exception>
#include <iostream>
#include <memory>
#include <utility>
#include <vector>

namespace
{

[[nodiscard]] int run_application(int argument_count, char **argument_values)
{
    using namespace vdcrypt::application;
    using namespace vdcrypt::infrastructure;
    using namespace vdcrypt::presentation;

    TerminalSecretProvider secret_provider;
    SyslogAuditLogger audit_logger;
    LinuxLoopDeviceAdapter loop_device;
    LinuxFileSystemAdapter file_system;
    LibcryptsetupVolumeAdapter volume_backend{secret_provider};
    LibcryptsetupDiagnosticsAdapter diagnostics;
    LibcryptsetupKeySlotAdapter key_slots{secret_provider};
    LibcryptsetupHeaderAdapter header_backup;

    CreateContainerUseCase create{file_system, loop_device, volume_backend};
    OpenContainerUseCase open{loop_device, volume_backend, file_system};
    CloseContainerUseCase close{file_system, volume_backend, loop_device};
    ManageKeySlotsUseCase manage_keys{key_slots, loop_device, audit_logger};
    HeaderBackupUseCase manage_header{header_backup, audit_logger};
    InspectVolumeUseCase inspect{diagnostics, audit_logger};

    std::vector<std::unique_ptr<CliCommandModule>> modules;
    modules.push_back(std::make_unique<CreateCliModule>(create, secret_provider, audit_logger));
    modules.push_back(std::make_unique<OpenCliModule>(open, secret_provider, audit_logger));
    modules.push_back(std::make_unique<CloseCliModule>(close, audit_logger));
    modules.push_back(std::make_unique<KeyCliModule>(manage_keys, secret_provider, audit_logger));
    modules.push_back(std::make_unique<HeaderCliModule>(manage_header, audit_logger));
    modules.push_back(
        std::make_unique<DiagnosticsCliModule>(inspect, secret_provider, audit_logger));

    CliRouter router{std::move(modules), audit_logger};
    return router.run(argument_count, argument_values);
}

}

int main(int argument_count, char **argument_values)
{
    try
    {
        vdcrypt::infrastructure::SignalHandler signal_handler;

        const int result = run_application(argument_count, argument_values);

        signal_handler.reraise_if_interrupted();

        return result;
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 2;
    }
}