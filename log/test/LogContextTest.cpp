// Copyright (c) 2025 Source Engineers GmbH
// SPDX-License-Identifier: MIT

#include "LogSinkMock.h"
#include "se-oss/log/LogContext.h"

#include <cstring>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

using namespace se_oss;
using namespace testing;

class LogContextTest : public Test, public ITimeProvider
{
protected:
    uint64_t time() const override { return _time; }

    LogSinkMock _sink;
    uint64_t _time {INVALID_TIME};
};

TEST_F(LogContextTest, TimeReturnsProviderTime)
{
    LogContext context(0, "test", _sink, *this);
    _time = 12345U;
    EXPECT_EQ(context.time(), _time);
}

TEST_F(LogContextTest, SetContextTag)
{
    LogContext context(0, "test", _sink, *this);
    EXPECT_EQ(context.contextTag(), 0);
    context.setContextTag(42);
    EXPECT_EQ(context.contextTag(), 42);
}

TEST_F(LogContextTest, Name_ReturnsConstructedName)
{
    LogContext context(0, "mylogger", _sink, *this);
    EXPECT_STREQ(context.name(), "mylogger");
}

TEST_F(LogContextTest, Statistics_InitiallyZero)
{
    LogContext context(0, "test", _sink, *this);
    LogStatistics stats = context.statistics();
    EXPECT_EQ(stats.droppedMessages, 0U);
}

TEST_F(LogContextTest, Statistics_DroppedMessages)
{
    LogContext context(0, "test", _sink, *this);

    // Write with a reserve size larger than buffer capacity.
    std::size_t hugeReserveSize = 1024 * 1024;
    auto region = context.reserveMessage(hugeReserveSize);

    EXPECT_EQ(region.data, nullptr);
    LogStatistics stats = context.statistics();
    EXPECT_GE(stats.droppedMessages, 1U);
}

TEST_F(LogContextTest, Statistics_CountsEveryFailedReservation)
{
    LogContext context(0, "test", _sink, *this);
    constexpr uint32_t DROPS {5U};

    for (uint32_t i = 0U; i < DROPS; ++i) {
        EXPECT_EQ(context.reserveMessage(1024 * 1024).data, nullptr);
    }

    EXPECT_EQ(context.statistics().droppedMessages, DROPS);
}

TEST_F(LogContextTest, Statistics_CountsEmptyCommit)
{
    LogContext context(0, "test", _sink, *this);

    // Committing zero bytes means the message could not be written, so it counts as dropped exactly once.
    EXPECT_CALL(_sink, write(_, _, _)).Times(0);
    ASSERT_NE(context.reserveMessage(16U).data, nullptr);
    context.commitMessage(0U);

    EXPECT_EQ(context.statistics().droppedMessages, 1U);
}

TEST_F(LogContextTest, Statistics_EmptyCommitReleasesReservation)
{
    LogContext context(0, "test", _sink, *this);
    ASSERT_NE(context.reserveMessage(16U).data, nullptr);
    context.commitMessage(0U);

    EXPECT_NE(context.reserveMessage(16U).data, nullptr);
    context.commitMessage(0U);
    EXPECT_EQ(context.statistics().droppedMessages, 2U);
}

TEST_F(LogContextTest, Statistics_CountsCommitWithoutReservation)
{
    LogContext context(0, "test", _sink, *this);

    // Without a reservation nothing was written, so the immediate distribution finds no message: it is dropped.
    EXPECT_CALL(_sink, write(_, _, _)).Times(0);
    context.commitMessage(16U);

    EXPECT_EQ(context.statistics().droppedMessages, 1U);
}

TEST_F(LogContextTest, Statistics_ReturnsSnapshot)
{
    LogContext context(0, "test", _sink, *this);
    (void)context.reserveMessage(1024 * 1024);
    LogStatistics snapshot = context.statistics();

    (void)context.reserveMessage(1024 * 1024);

    EXPECT_EQ(snapshot.droppedMessages, 1U);
    EXPECT_EQ(context.statistics().droppedMessages, 2U);
}

TEST_F(LogContextTest, DistributeMessages_ImmediateMode_ReturnsEarly)
{
    // The logger is in immediate mode, so distributeMessages will do nothing.
    LogContext context(0, "test", _sink, *this);
    EXPECT_NO_THROW(context.distributeMessages());
}
