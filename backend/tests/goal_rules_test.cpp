#include "goals.h"
#include <iostream>
#include <limits>
#include <stdexcept>
static void require(bool ok) {
  if (!ok)
    throw std::runtime_error("Goal rule assertion failed");
}
int main() {
  try {
    date parsed{};
    require(parseDate("2024-02-29", parsed));
    require(!parseDate("2026-02-29", parsed));
    require(!parseDate("0000-01-01", parsed));
    require(!parseDate("2026-1x-01", parsed));
    require(daysFromDate({2026, 3, 1}) - daysFromDate({2026, 2, 28}) == 1);
    require(daysFromDate({2024, 3, 1}) - daysFromDate({2024, 2, 28}) == 2);
    auto now = getCurrDate();
    auto deadline = formatDate({now.year + 1, 12, 31});
    Goal goal{};
    require(createGoal(goal, "alice", SAVE_AMOUNT, 500, -1, deadline) ==
            GOAL_SET);
    require(goal.user_id == "alice");
    require(goalProgress(goal) == 0);
    require(addToSavings(goal, 500));
    require(goalStatus(goal) == Exceeding);
    require(!addToSavings(goal, -501));
    require(!addToSavings(goal, std::numeric_limits<double>::quiet_NaN()));
    require(createGoal(goal, "alice", CAT_LIM, 100, 4, deadline) == GOAL_SET);
    refreshGoal(goal, 150);
    require(goal.Goal_Stat == Lacking);
    require(goalProgress(goal) == 1.5);
    require(createGoal(goal, "alice", SAVE_AMOUNT, 0, -1, deadline) ==
            GOAL_ERR_AMOUNT);
    require(createGoal(goal, "alice", SAVE_AMOUNT, 500, -1, formatDate(now)) ==
            GOAL_ERR_DATE_INVALID);
    std::cout << "Megan goal rules: calendar, progress, ownership and limits "
                 "passed\n";
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
