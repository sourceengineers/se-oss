/*
 * Copyright (c) 2025 Source Engineers GmbH, Switzerland
 * Licensed under the MIT License, see LICENSE.MIT in the se-oss project root for full terms.
 * SPDX-License-Identifier: MIT
 */

#include "se-oss/log/format/CborFormatter.h"

#include <array>

#include <cbor.h>
#include <gtest/gtest.h>

#include <string>

using namespace se_oss;

class CborFormatterTest : public ::testing::Test
{
protected:
    CborFormatterTest()
    {
        _record.metadata.level = LogLevel::WARN;
        _record.metadata.contextTag = 3U;
        _record.metadata.loggerTag = 4U;
        _record.timestamp = 123456U;
    }

    void parse(std::size_t length)
    {
        ASSERT_GT(length, 0U);
        ASSERT_EQ(cbor_parser_init(_buffer.data(), length, 0, &_parser, &_map), CborNoError);
        ASSERT_TRUE(cbor_value_is_map(&_map));
    }

    std::size_t mapLength()
    {
        std::size_t length {0U};
        EXPECT_EQ(cbor_value_get_map_length(&_map, &length), CborNoError);
        return length;
    }

    bool find(CborLogKeys key, CborValue& value)
    {
        CborValue it;
        EXPECT_EQ(cbor_value_enter_container(&_map, &it), CborNoError);
        while (!cbor_value_at_end(&it)) {
            uint64_t currentKey {0U};
            EXPECT_EQ(cbor_value_get_uint64(&it, &currentKey), CborNoError);
            EXPECT_EQ(cbor_value_advance(&it), CborNoError);
            if (currentKey == toUint(key)) {
                value = it;
                return true;
            }
            EXPECT_EQ(cbor_value_advance(&it), CborNoError);
        }
        return false;
    }

    uint64_t uintOf(CborLogKeys key)
    {
        CborValue value;
        uint64_t result {0U};
        EXPECT_TRUE(find(key, value));
        EXPECT_EQ(cbor_value_get_uint64(&value, &result), CborNoError);
        return result;
    }

    static std::string textOf(CborValue& value)
    {
        std::array<char, 32> text {};
        std::size_t length {text.size()};
        EXPECT_EQ(cbor_value_copy_text_string(&value, text.data(), &length, nullptr), CborNoError);
        return std::string {text.data(), length};
    }

    LogRecord _record {};
    std::array<uint8_t, 128> _buffer {};
    CborParser _parser {};
    CborValue _map {};
};

TEST_F(CborFormatterTest, NullBuffer_ReturnsZero)
{
    EXPECT_EQ(CborFormatter::format(nullptr, _buffer.size(), _record, "hello"), 0U);
}

TEST_F(CborFormatterTest, FormatString_EncodesRecordAndMessage)
{
    parse(CborFormatter::format(_buffer.data(), _buffer.size(), _record, "hello"));

    EXPECT_EQ(mapLength(), 5U);
    EXPECT_EQ(uintOf(CborLogKeys::TIMESTAMP), 123456U);
    EXPECT_EQ(uintOf(CborLogKeys::LOG_LEVEL), toUint(LogLevel::WARN));
    EXPECT_EQ(uintOf(CborLogKeys::CONTEXT_TAG), 3U);
    EXPECT_EQ(uintOf(CborLogKeys::LOGGER_TAG), 4U);

    CborValue message;
    ASSERT_TRUE(find(CborLogKeys::MESSAGE_STRING, message));
    EXPECT_EQ(textOf(message), "hello");

    CborValue values;
    EXPECT_FALSE(find(CborLogKeys::VALUES, values));
}

TEST_F(CborFormatterTest, FormatStringId_EncodesMessageId)
{
    parse(CborFormatter::format(_buffer.data(), _buffer.size(), _record, uint32_t {42U}));

    EXPECT_EQ(mapLength(), 5U);
    EXPECT_EQ(uintOf(CborLogKeys::MESSAGE_ID), 42U);

    CborValue message;
    EXPECT_FALSE(find(CborLogKeys::MESSAGE_STRING, message));
}

TEST_F(CborFormatterTest, Values_EncodedByType)
{
    std::array<char, 4> mutableText {'a', 'b', 'c', '\0'};
    const char* constText = "xyz";

    parse(
        CborFormatter::format(
            _buffer.data(),
            _buffer.size(),
            _record,
            "values",
            7U,
            -5,
            true,
            1.5F,
            2.25,
            constText,
            mutableText.data()
        )
    );

    EXPECT_EQ(mapLength(), 6U);
    CborValue values;
    ASSERT_TRUE(find(CborLogKeys::VALUES, values));
    ASSERT_TRUE(cbor_value_is_array(&values));
    std::size_t count {0U};
    ASSERT_EQ(cbor_value_get_array_length(&values, &count), CborNoError);
    ASSERT_EQ(count, 7U);

    CborValue value;
    ASSERT_EQ(cbor_value_enter_container(&values, &value), CborNoError);

    uint64_t unsignedValue {0U};
    EXPECT_TRUE(cbor_value_is_unsigned_integer(&value));
    EXPECT_EQ(cbor_value_get_uint64(&value, &unsignedValue), CborNoError);
    EXPECT_EQ(unsignedValue, 7U);
    ASSERT_EQ(cbor_value_advance(&value), CborNoError);

    int64_t signedValue {0};
    EXPECT_TRUE(cbor_value_is_negative_integer(&value));
    EXPECT_EQ(cbor_value_get_int64(&value, &signedValue), CborNoError);
    EXPECT_EQ(signedValue, -5);
    ASSERT_EQ(cbor_value_advance(&value), CborNoError);

    bool boolValue {false};
    EXPECT_EQ(cbor_value_get_boolean(&value, &boolValue), CborNoError);
    EXPECT_TRUE(boolValue);
    ASSERT_EQ(cbor_value_advance(&value), CborNoError);

    float floatValue {0.0F};
    EXPECT_EQ(cbor_value_get_float(&value, &floatValue), CborNoError);
    EXPECT_FLOAT_EQ(floatValue, 1.5F);
    ASSERT_EQ(cbor_value_advance(&value), CborNoError);

    double doubleValue {0.0};
    EXPECT_EQ(cbor_value_get_double(&value, &doubleValue), CborNoError);
    EXPECT_DOUBLE_EQ(doubleValue, 2.25);
    ASSERT_EQ(cbor_value_advance(&value), CborNoError);

    EXPECT_EQ(textOf(value), "xyz");
    ASSERT_EQ(cbor_value_advance(&value), CborNoError);

    EXPECT_EQ(textOf(value), "abc");
}

TEST_F(CborFormatterTest, BufferTooSmall_ReturnsZero)
{
    constexpr std::size_t TOO_SMALL {4U};
    EXPECT_EQ(CborFormatter::format(_buffer.data(), TOO_SMALL, _record, "hello"), 0U);
}
