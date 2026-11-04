#include "goals.h"
#include <time.h>


// Creating a goal;
Goal createGoal(Goal_Type X, double targ_amount,char targ_date[11]){
    Goal newGoal;
    newGoal.user_id = 0; // TO BE IMPLEMENTED ONCE I KNOW HOW WE USE OUR LOGIN INFO
    newGoal.Goal_Type = X;

    newGoal.targ_amount = targ_amount; 
    newGoal.curr_amount = 0; // TO BE IMPLEMENTED ONCE I KNOW HOW WE TRACK 

    strcpy(newGoal.targ_date, targ_date);

}

double goalProgress(Goal *goal){
        double progress = goal->curr_amount/goal->targ_amount;
        return progress;
}

Goal_Stat goalStatus( Goal *goal){
        // to implement
}



