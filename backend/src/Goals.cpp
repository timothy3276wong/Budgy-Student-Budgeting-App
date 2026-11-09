#include "goals.h"
#include <ctime>
#include <algorithm>
#include <string>
#include <iostream>

bool parseDate(const std::string& str, date& d);
std::string formatDate(const date& d);
int daysFromDate(const date& d);

int getUserId(void){
        //TO BE CONNECTED
}

double spentInCat(int user_id, int cat_id, const char from[11], const char to[11]){
        // TO BE CONNECTED

}

double getTotalSpent(int user_id, const std::string& from, const std::string&to){
        // TO BE CONNECTED
}

bool parseDate(const std::string& str, date& d){
        if (str.length() != 10 ||
        str[4] != '-' || str[7] != '-') {
        return false;
    }

    try {
        d.year = std::stoi(str.substr(0, 4));
        d.month = std::stoi(str.substr(5, 2));
        d.day = std::stoi(str.substr(8, 2));
    }
    catch (...) {
        return false;
    }

    if (d.month < 1 || d.month > 12 ||
        d.day < 1 || d.day > 31) {
        return false;
    }

    std::tm t = {};
    t.tm_year = d.year - 1900;
    t.tm_mon = d.month - 1;
    t.tm_mday = d.day;

    std::mktime(&t);

    return (t.tm_year == d.year - 1900 &&
            t.tm_mon == d.month - 1 &&
            t.tm_mday == d.day);

}

std::string formatDate(const date& d){
    char buffer[11];

    std::snprintf(buffer, sizeof(buffer),"%04d-%02d-%02d",d.year, d.month, d.day);

    return std::string(buffer);
}

int daysFromDate(const date& d){
        
    std::tm t = {};

    t.tm_year = d.year - 1900;
    t.tm_mon = d.month - 1;
    t.tm_mday = d.day;

    std::time_t result = std::mktime(&t);

    return static_cast<int>(result / 86400);
}
date getCurrDate(){
        std::time_t now = std::time(nullptr);
        std::tm* curr = std::localtime(&now);

        date d;
        d.year = curr->tm_year+1900;
        d.month = curr->tm_mon +1;
        d.day = curr->tm_mday;
        return d;
}

// Creating a goal;
int createGoal(Goal&out, Goal_Type type, double targ_amount, int cat_id, const std::string& targ_date){
    date target;
    date now = getCurrDate();
    if (!(targ_amount)>0) {
        return GOAL_ERR_AMOUNT;
    }
    if (!parseDate(targ_date, target)){
         return GOAL_ERR_DATE_FORMAT;
    }//
    if (daysFromDate(target) <= daysFromDate(now)){
         return GOAL_ERR_DATE_INVALID;
    }
    if (type == CAT_LIM && cat_id <0) {
        return GOAL_ERR_CAT;
    }

    out = Goal();
    out.user_id = getUserId();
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

bool addToSavings(Goal& goal, double amount){
        if (goal.Goal_Type != SAVE_AMOUNT){
                return false;
        }
        if (goal.curr_amount + amount <0){
                return false;
        }
        goal.curr_amount +=amount;

        //CONNECTION NEEDED TO DATABASE

        return true;

}

void refreshGoal(Goal& goal) {

    if (goal.Goal_Type != SAVE_AMOUNT) {

        date now = getCurrDate();
        date end;

        if (!parseDate(goal.targ_date, end)) {
            return;
        }

        // Declare endDateStr BEFORE using it
        std::string endDateStr = formatDate(
            daysFromDate(now) < daysFromDate(end) ? now : end
        );

        if (goal.Goal_Type == CAT_LIM) {

            goal.curr_amount = spentInCat(
                goal.user_id,
                goal.cat_id,
                goal.start_date,
                endDateStr.c_str()
            );

        } else {

            goal.curr_amount = getTotalSpent(
                goal.user_id,
                std::string(goal.start_date),
                endDateStr
            );
        }
    }

    goal.Goal_Stat = goalStatus(goal);

    // NEEDS CONNECTION TO DATABASE
}
double goalProgress(const Goal& goal){
        if (goal.targ_amount <=0){
                return 0;
        }

        return goal.curr_amount / goal.targ_amount;
}

Goal_Stat goalStatus( const Goal& goal){
        date start, end;

        if (!parseDate(goal.start_date, start)||!parseDate(goal.targ_date, end)){
                return Meeting;
        }
        double total = static_cast<double>(daysFromDate(end)-daysFromDate(start)+1);
        date as_of = getCurrDate();
        double done = static_cast<double>(daysFromDate(as_of)-daysFromDate(start)+1);
        double frac = std::clamp(done/total, 0.0, 1.0);

        if (goal.Goal_Type == SAVE_AMOUNT) {
        double expected = goal.targ_amount * frac;  // where they "should" be by now
        if (goal.curr_amount >= goal.targ_amount) return Exceeding;  // done!
        if (frac <= 0) return Meeting;
        if (goal.curr_amount >= expected * 1.10) return Exceeding;
        if (goal.curr_amount >= expected * 0.90) return Meeting;
        return Lacking;
    }

    if (goal.curr_amount > goal.targ_amount) return Lacking;
    if (frac < 0.10) return Meeting;
    double projected = goal.curr_amount / frac;  // spending pace to the end date
    if (projected <= goal.targ_amount * 0.90) return Exceeding;
    if (projected <= goal.targ_amount) return Meeting;
    return Lacking;

}
