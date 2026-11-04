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

Goal createGoal(Goal_Type X, double targ_amount,char targ_date[11]);



double goalProgress(Goal *goal);

Goal_Stat goalStatus( Goal *goal);

date getCurrDate(){
    time_t now = time(0);
    struct tm *curr = localtime(&now);
    date date;

    date.year = curr->tm_year + 1900;
    date.month = curr->tm_mon +1;
    date.day = curr->tm_mday;

    return date;
}

