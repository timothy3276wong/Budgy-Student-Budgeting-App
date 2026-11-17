#include "goals.h"
#include <algorithm>
#include <cmath>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

// Adapted from Megan_Goals_Backend b91d569c: pure rules; the server supplies
// the authenticated owner and actual database spending. No global current user.
bool parseDate(const std::string &str, date &d) {
  if (str.size() != 10 || str[4] != '-' || str[7] != '-')
    return false;
  for (size_t i = 0; i < str.size(); ++i)
    if (i != 4 && i != 7 && (str[i] < '0' || str[i] > '9'))
      return false;
  d = {std::stoi(str.substr(0, 4)), std::stoi(str.substr(5, 2)),
       std::stoi(str.substr(8, 2))};
  if (d.year < 1 || d.month < 1 || d.month > 12)
    return false;
  const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  const bool leap = d.year % 4 == 0 && (d.year % 100 != 0 || d.year % 400 == 0);
  return d.day >= 1 && d.day <= days[d.month - 1] + (d.month == 2 && leap);
}
std::string formatDate(const date &d) {
  std::ostringstream out;
  out << std::setfill('0') << std::setw(4) << d.year << '-' << std::setw(2)
      << d.month << '-' << std::setw(2) << d.day;
  return out.str();
}
int daysFromDate(const date &d) {
  int year = d.year - (d.month <= 2);
  const int era = year / 400;
  const unsigned yoe = static_cast<unsigned>(year - era * 400);
  const unsigned doy =
      (153 * (d.month + (d.month > 2 ? -3 : 9)) + 2) / 5 + d.day - 1;
  return era * 146097 + static_cast<int>(yoe * 365 + yoe / 4 - yoe / 100 + doy);
}
date getCurrDate() {
  const auto now = std::time(nullptr);
  std::tm current{};
#ifdef _WIN32
  gmtime_s(&current, &now);
#else
  gmtime_r(&now, &current);
#endif
  return {current.tm_year + 1900, current.tm_mon + 1, current.tm_mday};
}

// Creating a goal;
int createGoal(Goal &out, const std::string &owner, Goal_Type type,
               double targ_amount, std::int64_t cat_id,
               const std::string &targ_date) {
  date target;
  date now = getCurrDate();
  if (!std::isfinite(targ_amount) || targ_amount <= 0 ||
      targ_amount > 9999999999.99 || owner.empty() || type < SAVE_AMOUNT ||
      type > GEN_LIM) {
    return GOAL_ERR_AMOUNT;
  }
  if (!parseDate(targ_date, target)) {
    return GOAL_ERR_DATE_FORMAT;
  } //
  if (daysFromDate(target) <= daysFromDate(now)) {
    return GOAL_ERR_DATE_INVALID;
  }
  if (type == CAT_LIM && cat_id <= 0) {
    return GOAL_ERR_CAT;
  }

  out = Goal();
  out.user_id = owner;
  out.Goal_Type = type;
  out.targ_amount = targ_amount;
  out.curr_amount = 0;
  out.cat_id = (type == CAT_LIM) ? cat_id : -1;
  std::string start = formatDate(now);
  std::string targetStr = formatDate(target);
  for (int i = 0; i < 10; i++) {
    out.start_date[i] = start[i];
    out.targ_date[i] = targetStr[i];
  }
  out.start_date[10] = '\0';
  out.targ_date[10] = '\0';
  out.Goal_Stat = Meeting;

  // TO CONNECT TO DATABASE TO SAVE

  return GOAL_SET;
}

bool addToSavings(Goal &goal, double amount) {
  if (!std::isfinite(amount) || !std::isfinite(goal.curr_amount + amount) ||
      goal.Goal_Type != SAVE_AMOUNT) {
    return false;
  }
  if (goal.curr_amount + amount < 0) {
    return false;
  }
  goal.curr_amount += amount;

  // CONNECTION NEEDED TO DATABASE

  return true;
}

void refreshGoal(Goal &goal, double spent) {
  if (goal.Goal_Type != SAVE_AMOUNT)
    goal.curr_amount = spent;
  goal.Goal_Stat = goalStatus(goal);
}
double goalProgress(const Goal &goal) {
  if (goal.targ_amount <= 0) {
    return 0;
  }

  return goal.curr_amount / goal.targ_amount;
}

Goal_Stat goalStatus(const Goal &goal) {
  date start, end;

  if (!parseDate(goal.start_date, start) || !parseDate(goal.targ_date, end)) {
    return Meeting;
  }
  double total =
      static_cast<double>(daysFromDate(end) - daysFromDate(start) + 1);
  date as_of = getCurrDate();
  double done =
      static_cast<double>(daysFromDate(as_of) - daysFromDate(start) + 1);
  double frac = std::clamp(done / total, 0.0, 1.0);

  if (goal.Goal_Type == SAVE_AMOUNT) {
    double expected = goal.targ_amount * frac; // where they "should" be by now
    if (goal.curr_amount >= goal.targ_amount)
      return Exceeding; // done!
    if (frac <= 0)
      return Meeting;
    if (goal.curr_amount >= expected * 1.10)
      return Exceeding;
    if (goal.curr_amount >= expected * 0.90)
      return Meeting;
    return Lacking;
  }

  if (goal.curr_amount > goal.targ_amount)
    return Lacking;
  if (frac < 0.10)
    return Meeting;
  double projected = goal.curr_amount / frac; // spending pace to the end date
  if (projected <= goal.targ_amount * 0.90)
    return Exceeding;
  if (projected <= goal.targ_amount)
    return Meeting;
  return Lacking;
}
const char *goalErrorMessage(int code) {
  switch (code) {
  case GOAL_SET:
    return "Goal created successfully.";

  case GOAL_ERR_AMOUNT:
    return "Please enter a valid target amount.";

  case GOAL_ERR_DATE_FORMAT:
    return "The target date has an invalid format.";

  case GOAL_ERR_DATE_INVALID:
    return "The target date is invalid.";

  case GOAL_ERR_CAT:
    return "Please select a valid category.";

  default:
    return "An unknown error occurred.";
  }
}