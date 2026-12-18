#include "vdcrypt/application/header_backup_use_case.hpp"

namespace vdcrypt::application
{

HeaderBackupUseCase::HeaderBackupUseCase(domain::HeaderBackupPort &header_backup,
                                         domain::AuditLoggerPort &audit_logger) noexcept
    : header_backup_(header_backup), audit_logger_(audit_logger)
{
}

std::string HeaderBackupUseCase::backup_header(const domain::ContainerPath &container_path,
                                               const std::filesystem::path &backup_path)
{
    std::string warning{"Повреждение заголовка LUKS2 при отсутствии резервной копии может привести "
                        "к безвозвратной потере данных"};

    audit_logger_.log_warning(warning);

    header_backup_.backup_header(container_path, backup_path);

    audit_logger_.log_information("Создана резервная копия заголовка LUKS2");

    return warning;
}

std::string HeaderBackupUseCase::restore_header(const domain::ContainerPath &container_path,
                                                const std::filesystem::path &backup_path)
{
    std::string result{"Заголовок LUKS2 восстановлен. Область ключевых слотов заменена содержимым "
                       "резервной копии"};

    audit_logger_.log_warning(
        "Восстановление заголовка LUKS2 заменит область ключевых слотов содержимым "
        "резервной копии");

    header_backup_.restore_header(container_path, backup_path);

    audit_logger_.log_information("Заголовок LUKS2 восстановлен из резервной копии");

    return result;
}

}