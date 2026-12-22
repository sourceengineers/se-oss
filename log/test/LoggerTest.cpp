// Copyright (c) 2025 Source Engineers GmbH
// SPDX-License-Identifier: MIT

#include "LogSinkMock.h"
#include "se-oss/log/Log.h"
#include "se-oss/log/LogContext.h"

#include <cstring>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

using namespace se_oss;
using namespace testing;

namespace {

class RecordingFilter final : public ILogFilter
{
public:
    bool passesFilter(const LogMetadata&) const override
    {
        called = true;
        return true;
    }

    mutable bool called {false};
};

}  // namespace

class LoggerTest : public Test, public ITimeProvider
{
protected:
    void SetUp() override { _context = std::make_unique<LogContext>(1, "loggertest", _sink, *this); }

    uint64_t time() const override { return 12345U; }

    LogSinkMock _sink;
    std::unique_ptr<LogContext> _context;
};

TEST_F(LoggerTest, Statistics_ReturnsContextStatistics)
{
    Logger logger(*_context);
    LogStatistics stats = logger.statistics();
    EXPECT_EQ(stats.droppedMessages, 0U);
}

TEST_F(LoggerTest, LogTag_GetSet)
{
    Logger logger(*_context);
    EXPECT_EQ(logger.logTag(), 0U);
    logger.setLogTag(99);
    EXPECT_EQ(logger.logTag(), 99);
}

TEST_F(LoggerTest, Name_DefaultFromContext)
{
    Logger logger(*_context);
    EXPECT_STREQ(logger.name(), "loggertest");
}

TEST_F(LoggerTest, Name_SetOverrides)
{
    Logger logger(*_context);
    logger.setName("overridden");
    EXPECT_STREQ(logger.name(), "overridden");
}

TEST_F(LoggerTest, SetFilter_DelegatesToContext)
{
    Logger logger(*_context);
    RecordingFilter filter;
    logger.setCustomLogFilter(&filter);

    // Verify filter was applied by logging a message
    EXPECT_CALL(_sink, write(_, _, _)).Times(AtLeast(0));
    logger.log(LogLevel::INFO, "test");
    EXPECT_TRUE(filter.called);
}

TEST_F(LoggerTest, CopyConstructor)
{
    Logger original(*_context);
    original.setLogTag(42);
    original.setName("original");

    Logger copy(original);
    EXPECT_EQ(copy.logTag(), 42);
    EXPECT_STREQ(copy.name(), "original");
}

TEST_F(LoggerTest, Log_FilteredOut_NoWrite)
{
    Logger logger(*_context);
    logger.setLogFilterLevel(LogLevel::FATAL);

    // DEBUG should be filtered out — no write to sink
    EXPECT_CALL(_sink, write(_, _, _)).Times(0);
    logger.log(LogLevel::DEBUG, "should not appear");
}

TEST_F(LoggerTest, Log_FormatterReturnsZero_NoHeader)
{
    // When the buffer is too small for any content, the formatter returns 0
    // and no bytes are committed.
    // This is hard to trigger directly because the buffer is allocated internally.
    // We cover the bytesWritten == 0 branch by having the filter pass but
    // using a nullptr format string which causes the formatter to produce 0 bytes
    // when valid becomes false.
    Logger logger(*_context);
    logger.setLogFilterLevel(LogLevel::TRACE);

    // The reservation still happens, but no data is committed to the buffer.
    // We can't easily mock the formatter, but we can verify no crash.
    EXPECT_CALL(_sink, write(_, _, _)).Times(AtLeast(0));
    logger.log(LogLevel::INFO, static_cast<const char*>(nullptr));
}

TEST_F(LoggerTest, Log_FromSinkWrite_IsDropped)
{
    // In immediate mode the buffer still holds the message the sink is writing, so a message logged from within the
    // sink gets no reservation and is dropped.
    Logger logger(*_context);
    EXPECT_CALL(_sink, write(_, _, _)).WillOnce([&logger](const LogMetadata&, const void*, std::size_t) {
        logger.log(LogLevel::INFO, "nested");
    });

    logger.log(LogLevel::INFO, "outer");

    EXPECT_EQ(logger.statistics().droppedMessages, 1U);
}
