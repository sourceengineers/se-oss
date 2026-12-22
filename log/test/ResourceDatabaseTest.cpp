// Copyright (c) 2025 Source Engineers GmbH
// SPDX-License-Identifier: MIT

#include "se-oss/log/ResourceDatabase.h"

#include <gtest/gtest.h>

#include <type_traits>

using namespace se_oss;

namespace {

// same string type as the one LOG_INTERNAL_STRING_TYPE defines for string replacement
struct FormatString
{
    const char* characters = "ab";
};

}  // namespace

TEST(ResourceDatabaseTest, BuildResourceIdentifier_EncodesAllCharacters)
{
    auto identifier = buildResourceIdentifier<FormatString>(std::make_index_sequence<sizeof("ab")>());

    EXPECT_TRUE((std::is_same<decltype(identifier), ResourceIdentifier<'a', 'b', '\0'>>::value));
}
