#include "vdcrypt/infrastructure/syslog_audit_logger.hpp"

#include <exception>
#include <string>
#include <syslog.h>

namespace vdcrypt::infrastructure
{

namespace
{

void write_message(int priority, std::string_view message) noexcept
{
    try
    {
        const std::string terminated_message{message};
        ::syslog(priority, "%s", terminated_message.c_str());
    }
    catch (const std::exception &)
    {
        ::syslog(LOG_ERR, "%s", "Не удалось подготовить сообщение журнала аудита");
    }
}

}

SyslogAuditLogger::SyslogAuditLogger() noexcept
{
    ::openlog("vdcrypt", LOG_PID | LOG_NDELAY, LOG_USER);
}

SyslogAuditLogger::~SyslogAuditLogger() noexcept
{
    ::closelog();
}

void SyslogAuditLogger::log_information(std::string_view message) noexcept
{
    write_message(LOG_INFO, message);
}

void SyslogAuditLogger::log_warning(std::string_view message) noexcept
{
    write_message(LOG_WARNING, message);
}

void SyslogAuditLogger::log_error(std::string_view message) noexcept
{
    write_message(LOG_ERR, message);
}

}
