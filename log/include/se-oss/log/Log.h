/*
 * Copyright (c) 2025 Source Engineers GmbH, Switzerland
 * Licensed under the MIT License, see LICENSE.MIT in the se-oss project root for full terms.
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include "LogContext.h"
#include "sink/ILogSink.h"

#ifdef SE_OSS_LOG_REPLACE_STRINGS
#include "ResourceDatabase.h"
#endif

#include <memory>
#include <utility>

#ifdef SE_OSS_LOG_CHECK_PRINTF_FORMAT

namespace se_oss {
namespace log_detail {

/**
 * Result of checkFormat(); only its size is ever taken.
 */
struct FormatChecked
{
};

/**
 * Lets the compiler check a log format string against its arguments, like a printf call (GCC and Clang, -Wformat).
 *
 * Called only in a dead branch by LOG_INTERNAL_CHECK_FORMAT: it is never executed, its arguments are never evaluated
 * and no code is generated.
 *
 * @param format The printf format string.
 * @return An empty FormatChecked.
 */
#if defined(__GNUC__) || defined(__clang__)
__attribute__((format(printf, 1, 2)))
#endif
inline FormatChecked checkFormat(const char* /*format*/, ...)
{
    return {};
}

}  // namespace log_detail
}  // namespace se_oss

#endif

/**
 * @def LOG_INTERNAL_CHECK_FORMAT(format, ...)
 *
 * With SE_OSS_LOG_CHECK_PRINTF_FORMAT defined (as a compile definition or in UserLogConf.h), checks the printf format
 * string of a log call against its arguments at compile time: a mismatch is a -Wformat warning (an error with
 * -Werror). The arguments are not evaluated. Without it (the default), nothing is checked.
 */
#ifdef SE_OSS_LOG_CHECK_PRINTF_FORMAT
// Not in an unevaluated operand (sizeof): GCC skips format checks there. The dead branch is never executed and
// generates no code.
#define LOG_INTERNAL_CHECK_FORMAT(...)                                             \
    do {                                                                           \
        if (false) {                                                               \
            static_cast<void>(se_oss::log_detail::checkFormat(__VA_ARGS__));       \
        }                                                                          \
    } while (false)
#else
#define LOG_INTERNAL_CHECK_FORMAT(...) static_cast<void>(0)
#endif

#ifndef SE_OSS_LOG_REPLACE_STRINGS

/**
 * @def LOG_MESSAGE(logger, level, format, ...)
 *
 * Logs a message with the given level. LOG_TRACE to LOG_FATAL log through it with a fixed level; use it directly when
 * the level is known only at runtime.
 * @param logger The Logger instance.
 * @param level The LogLevel of the message, any expression, evaluated once. A message at LogLevel::OFF is never logged.
 * @param ... The format string and additional arguments, with SE_OSS_LOG_CHECK_PRINTF_FORMAT checked against each
 *            other at compile time (see LOG_INTERNAL_CHECK_FORMAT).
 */
#define LOG_MESSAGE(logger, level, ...)         \
    do {                                        \
        LOG_INTERNAL_CHECK_FORMAT(__VA_ARGS__); \
        logger.log(level, ##__VA_ARGS__);       \
    } while (false)

#else

#define LOG_INTERNAL_STRING_TYPE(format) \
    struct FormatString                  \
    {                                    \
        const char* characters = format; \
    }
#define LOG_INTERNAL_RESOURCE_ID(format)                                                                       \
    se_oss::getResourceId<                                                                                     \
        decltype(se_oss::buildResourceIdentifier<FormatString>(std::make_index_sequence<sizeof(format)>()))>()

/**
 * @def LOG_MESSAGE(logger, level, format, ...)
 *
 * Logs a message with the given level. LOG_TRACE to LOG_FATAL log through it with a fixed level; use it directly when
 * the level is known only at runtime.
 * @param logger The Logger instance.
 * @param level The LogLevel of the message, any expression, evaluated once. A message at LogLevel::OFF is never logged.
 * @param format The format string, a string literal.
 * @param ... Additional arguments, with SE_OSS_LOG_CHECK_PRINTF_FORMAT checked against the format string at compile
 *            time (see LOG_INTERNAL_CHECK_FORMAT).
 */
#define LOG_MESSAGE(logger, level, format, ...)                             \
    do {                                                                    \
        LOG_INTERNAL_CHECK_FORMAT(format, ##__VA_ARGS__);                   \
        LOG_INTERNAL_STRING_TYPE(format);                                   \
        logger.log(level, LOG_INTERNAL_RESOURCE_ID(format), ##__VA_ARGS__); \
    } while (false)

#endif

/**
 * @def LOG_TRACE(logger, format, ...)
 *
 * Logs a message with TRACE level.
 * @param logger The Logger instance.
 * @param ... The format string and additional arguments.
 */
#define LOG_TRACE(logger, ...) LOG_MESSAGE(logger, se_oss::LogLevel::TRACE, __VA_ARGS__)

/**
 * @def LOG_DEBUG(logger, format, ...)
 *
 * Logs a message with DEBUG level.
 * @param logger The Logger instance.
 * @param ... The format string and additional arguments.
 */
#define LOG_DEBUG(logger, ...) LOG_MESSAGE(logger, se_oss::LogLevel::DEBUG, __VA_ARGS__)

/**
 * @def LOG_INFO(logger, format, ...)
 *
 * Logs a message with INFO level.
 * @param logger The Logger instance.
 * @param ... The format string and additional arguments.
 */
#define LOG_INFO(logger, ...) LOG_MESSAGE(logger, se_oss::LogLevel::INFO, __VA_ARGS__)

/**
 * @def LOG_WARN(logger, format, ...)
 *
 * Logs a message with WARN level.
 * @param logger The Logger instance.
 * @param ... The format string and additional arguments.
 */
#define LOG_WARN(logger, ...) LOG_MESSAGE(logger, se_oss::LogLevel::WARN, __VA_ARGS__)

/**
 * @def LOG_ERROR(logger, format, ...)
 *
 * Logs a message with ERROR level.
 * @param logger The Logger instance.
 * @param ... The format string and additional arguments.
 */
#define LOG_ERROR(logger, ...) LOG_MESSAGE(logger, se_oss::LogLevel::ERROR, __VA_ARGS__)

/**
 * @def LOG_FATAL(logger, format, ...)
 *
 * Logs a message with FATAL level.
 * @param logger The Logger instance.
 * @param ... The format string and additional arguments.
 */
#define LOG_FATAL(logger, ...) LOG_MESSAGE(logger, se_oss::LogLevel::FATAL, __VA_ARGS__)

namespace se_oss {

/**
 * The main Logger class.
 *
 * This class is responsible for logging messages to a configured sink via a buffer.
 * It manages the log level, statistics, and message distribution.
 */
class Logger final : public ILogFilterSetter
{
public:
    /**
     * Constructs a new Logger.
     *
     * @param context Thread context the log instance acts on
     */
    explicit Logger(LogContext& context);
    ~Logger() override = default;
    // Note: The intention is that a logger can be copied and adjusted locally.
    //       The log context is managed by an internal reference.
    Logger(const Logger&) = default;
    Logger(Logger&&) = default;
    Logger& operator=(const Logger&) = delete;
    Logger& operator=(Logger&&) = delete;

    /**
     * Logs a message with the specified level and format.
     *
     * @tparam TFormat The type of the format string (const char* or resource ID).
     * @tparam Values The types of the arguments.
     * @param level The log level of the message.
     * @param format The format string.
     * @param values The arguments to format.
     */
    template<typename TFormat, typename... Values>
    void log(LogLevel level, TFormat format, const Values... values);

    /**
     * Retrieves current logger statistics.
     * @return A copy of the LogStatistics structure.
     */
    LogStatistics statistics() const { return _context.statistics(); }

    uint8_t logTag() const { return _logTag; }
    void setLogTag(uint8_t tag) { _logTag = tag; }

    const char* name() const { return _name; }
    void setName(const char* name) { _name = name; }

    // ILogFilter realization
    void setLogFilterLevel(LogLevel level) override { return _context.setLogFilterLevel(level); }
    void setCustomLogFilter(const ILogFilter* filter) override { return _context.setCustomLogFilter(filter); }

private:
    LogContext& _context;

    uint8_t _logTag {0U};
    const char* _name {nullptr};

    LogRecord createRecord(LogLevel level) const;
};

inline Logger::Logger(LogContext& context) : _context {context}, _name {context.name()} { }

template<typename TFormat, typename... Values>
void Logger::log(LogLevel level, TFormat format, const Values... values)
{
    static_assert(
        std::is_same<TFormat, const char*>::value || std::is_same<TFormat, uint32_t>::value,
        "Format type must be either const char* or uint32_t"
    );

    LogRecord record = createRecord(level);
    if (!_context.passesFilter(record.metadata)) {
        return;
    }

    auto region = _context.reserveMessage(log_conf::MAX_MESSAGE_LENGTH + LogHeader::PACKED_SIZE);
    if (region.data == nullptr || region.size == 0U) {
        return;
    }

    auto* byteBuffer = static_cast<uint8_t*>(region.data);
    std::size_t usableBufferSize = region.size - LogHeader::PACKED_SIZE;
    std::size_t messageLength = log_conf::Formatter::format(
        byteBuffer + LogHeader::PACKED_SIZE,
        usableBufferSize,
        record,
        format,
        std::forward<const Values>(values)...
    );

    LogHeader header {};
    header.metadata = record.metadata;
    header.messageLength = messageLength;
    auto* headerEnd = serialize(header, byteBuffer, LogHeader::PACKED_SIZE);
    std::size_t bytesWritten = messageLength > 0U && headerEnd != nullptr ? messageLength + LogHeader::PACKED_SIZE : 0U;
    _context.commitMessage(bytesWritten);
}

inline LogRecord Logger::createRecord(LogLevel level) const
{
    LogRecord record {};
    record.metadata.level = level;
    record.metadata.contextTag = _context.contextTag();
    record.metadata.loggerTag = _logTag;
    record.loggerName = _name;
    record.timestamp = _context.time();
    return record;
}

}  // namespace se_oss
