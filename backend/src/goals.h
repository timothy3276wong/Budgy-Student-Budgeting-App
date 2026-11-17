#ifndef GOALS_H
#define GOALS_H

#include <cstdint>
#include <string>

enum Goal_Type { SAVE_AMOUNT, CAT_LIM, GEN_LIM };

enum Goal_Stat { Exceeding, Meeting, Lacking };

struct date {
  int year;
  int month;
  int day;
};

struct Goal {
  std::string user_id;
  std::int64_t id = 0;
  int Goal_Type;

  double targ_amount; // To have saved if saving goal, threshold if limiting
  double curr_amount; // Currently saved if saving goal, spent if limiting

  std::int64_t cat_id; // Limited category if cat_lim goal, -1 otherwise

  char start_date[11]; // format YYYY-MM-DD
  char targ_date[11];

  int Goal_Stat;
};

enum {
  GOAL_SET = 0,
  GOAL_ERR_AMOUNT,
  GOAL_ERR_DATE_FORMAT,
  GOAL_ERR_DATE_INVALID,
  GOAL_ERR_CAT
};

int createGoal(Goal &out, const std::string &owner, Goal_Type type,
               double targ_amount, std::int64_t cat_id,
               const std::string &targ_date);

const char *goalErrorMessage(int code);

bool addToSavings(Goal &goal, double amount);

void refreshGoal(Goal &goal, double spent);

double goalProgress(const Goal &goal);

Goal_Stat goalStatus(const Goal &goal);

date getCurrDate();

// Dates and progress use UTC calendar days on the server.
std::string formatDate(const date &d);
bool parseDate(const std::string &text, date &d);
int daysFromDate(const date &d);
#endif
