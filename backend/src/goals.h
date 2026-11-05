#include <ctime>
#include <algorithm>
#include <string>
#include <vector>


typedef enum{ 
    SAVE_AMOUNT, 
    CAT_LIM, 
    GEN_LIM
} Goal_Type;

typedef enum{
    Exceeding, 
    Meeting, 
    Lacking
} Goal_Stat;

typedef struct{
    int year;
    int month;
    int day;
}date; 

typedef struct{
    int user_id;
    int Goal_Type;

    double targ_amount; // To have saved if saving goal, threshold if limiting
    double curr_amount; // Currently saved if saving goal, spent if limiting

    int cat_id; // Limited category if cat_lim goal, -1 otherwise

    char start_date[11]; // format YYYY-MM-DD
    char targ_date[11];

    int Goal_Stat;

} Goal;

enum{ 
    GOAL_SET = 0,
    GOAL_ERR_AMOUNT,
    GOAL_ERR_DATE_FORMAT,
    GOAL_ERR_DATE_INVALID, 
    GOAL_ERR_CAT
};

int createGoal(Goal *out, Goal_Type type, double targ_amount, int cat_id, char targ_date[11]);

const char *goalErrorMessage(int code);

int addToSavings(Goal *goal, double amount);

void refreshGoal(Goal *goal);

double goalProgress(const Goal *goal);

Goal_Stat goalStatus(const Goal *goal);

date getCurrDate(void);

int getUserId(void);

double spentInCat(int user_id, int cat_id, const char from[11], const char to[11]);
double totalSpent(int user_id, const char from[11], const char to[11]);



