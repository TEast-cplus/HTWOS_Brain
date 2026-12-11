/**
 * @file test_trace_log.cpp
 * @brief trace_log 空参/边界不会抛异常
 */
#include <gtest/gtest.h>

#include <httplib.h>

#include <sstream>
#include <string>

#include "htwos/common/http_access_log.hpp"
#include "htwos/common/trace_log.hpp"

using htwos::common::ChainPhase;
using htwos::common::LogLevel;
using htwos::common::appendFields;
using htwos::common::logCStringView;
using htwos::common::logDisplayValue;
using htwos::common::makeLogField;
using htwos::common::formatHttpQueryParams;
using htwos::common::phaseTextCn;
using htwos::common::traceLog;

TEST(TraceLog, queryParamsSortedForAccessLog)
{
    httplib::Request request;
    request.params.emplace("robot_id", "robot-001");
    request.params.emplace("limit", "10");
    request.params.emplace("offset", "0");
    EXPECT_EQ("limit=10&offset=0&robot_id=robot-001",
              formatHttpQueryParams(request));
}

TEST(TraceLog, phaseLabelsAreUtf8Bytes)
{
    const auto entry = phaseTextCn(ChainPhase::Entry);
    EXPECT_EQ(std::string(entry), std::string("\xe5\x85\xa5\xe5\x8f\xa3", 6));
    const auto fail = phaseTextCn(ChainPhase::Fail);
    EXPECT_EQ(std::string(fail), std::string("\xe5\xa4\xb1\xe8\xb4\xa5", 6));
}

TEST(TraceLog, emptyStringViewDoesNotThrow)
{
    EXPECT_NO_THROW(traceLog(LogLevel::Info, "", ChainPhase::Entry, "", {}));
}

TEST(TraceLog, emptyFieldsAndNullCStringSafe)
{
    EXPECT_EQ("-", logDisplayValue(""));
    EXPECT_TRUE(logCStringView(nullptr).empty());
    EXPECT_NO_THROW(traceLog(
        LogLevel::Debug, logCStringView(nullptr), ChainPhase::Plan,
        logCStringView(nullptr),
        {makeLogField("trace_id", ""), makeLogField("robot_id", "r-1")}));
}

TEST(TraceLog, appendFieldsSkipsEmptyKey)
{
    std::ostringstream os;
    appendFields(os, {{}, makeLogField("ok", "")}});
    EXPECT_EQ(" | ok=-", os.str());
}