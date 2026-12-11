#include "htwos/control/action_arbitration.hpp"

#include <gtest/gtest.h>

using htwos::control::ActionCandidate;
using htwos::control::arbitrateWinningCandidate;

TEST(ActionArbitration, EmptyReturnsNullopt) {
    EXPECT_FALSE(arbitrateWinningCandidate({}).has_value());
}

TEST(ActionArbitration, StopRequestWinsRegardlessOfPriority) {
    ActionCandidate low_stop;
    low_stop.session_id = "s-stop";
    low_stop.priority = 1;
    low_stop.stop_request = true;

    ActionCandidate high_move;
    high_move.session_id = "s-move";
    high_move.priority = 99;

    const auto winner =
        arbitrateWinningCandidate({high_move, low_stop});
    ASSERT_TRUE(winner.has_value());
    EXPECT_EQ(winner->session_id, "s-stop");
}

TEST(ActionArbitration, HigherPriorityWins) {
    ActionCandidate a;
    a.session_id = "a";
    a.priority = 2;
    a.source_sequence = 10;

    ActionCandidate b;
    b.session_id = "b";
    b.priority = 5;
    b.source_sequence = 1;

    const auto winner = arbitrateWinningCandidate({a, b});
    ASSERT_TRUE(winner.has_value());
    EXPECT_EQ(winner->session_id, "b");
}

TEST(ActionArbitration, TieBreakBySourceSequence) {
    ActionCandidate older;
    older.session_id = "old";
    older.priority = 3;
    older.source_sequence = 1;

    ActionCandidate newer;
    newer.session_id = "new";
    newer.priority = 3;
    newer.source_sequence = 9;

    const auto winner = arbitrateWinningCandidate({older, newer});
    ASSERT_TRUE(winner.has_value());
    EXPECT_EQ(winner->session_id, "new");
}