import Layout from "../components/Layout.jsx";
import { useMemo, useState } from "react";
import "./BudgetGoals.css";

const Monthly_Budget=2000;

const Categories = [
    { id: 1, name: "Housing/Rent", budget: 800, color: "blue" },
    {id: 2, name: "Groceries", budget: 300, color: "green" },
    {id:3, name: "Utilities", budget: 150, color: "orange" },
    {id: 4, name: "Personal", budget: 200, color: "purple" },
]

const ColorPalette = ["red", "skyblue", "brown", "yellow"];

function formatCurrency(amount) {
    return "$" + amount.toLocaleString("en-US", { minimumFractionDigits: 2, maximumFractionDigits: 2 });
}

function MonthlyBudgetChart({ categories, totalSpent,monthlyBudget }) {
    const reaminder = monthlyBudget - totalSpent;
    const OverBudget = reaminder < 0;
    const barTotal = Math.max(monthlyBudget, totalSpent);
    const dateToday = new Date();
    const shortmonth = dateToday.toLocaleString("en-US", { month: "short" });
    const lastDay = new Date(dateToday.getFullYear(), dateToday.getMonth() + 1, 0).getDate();

    return (
        <section className="budget-chart">
            <h2 className="bg-card-title">Monthly Budget Overview</h2>
            <div className="bg-overrview-row">
            <p className="bg-label">Total Spending</p>
            <p className="bg-total">{formatCurrency(totalSpent)}
            <span className="bg-total-of"> / {formatCurrency(monthlyBudget)}</span></p>
            </div>

            <div className="bg-stacked-bar">
                {categories.map((category) => (
                    <div
                        key={category.id}
                        className="bg-bar-segment"
                        style={{ width: `${(category.budget / barTotal) * 100}%`, backgroundColor: category.color }}
                        title={`${category.name}: ${formatCurrency(category.budget)}`}                    />
                ))}
            </div>

            <div className="bg-dates">
            <span>{shortmonth}1</span>
            <span>Today ({shortmonth} {dateToday.getDate()})</span>
            <span>{shortmonth} {lastDay}</span>
            </div>
            </section>
    );
}



function BudgetGoals() { //gotta show the budget page some how
    const totalSpent = useMemo (
        () => Categories.reduce((sum, category) => sum + category.budget, 0), []
    );
    const monthName = new Date().toLocaleString("en-US", { month: "long" });

    return (
        <Layout title = "Budget & Goals">
            <div className="bg-page">
                <div className="bg-top-row">
                    <h1 className="bg-month">{monthName}</h1>
                    <div className="bg-actions">
                        <button className="bg-button bg-button-light" disabled title="coming soon">Past Months</button>
                        <button className="bg-btn" disabled title="Coming soon">Add Category</button>
                        <button className="bg-btn" disabled title="Coming soon">Edit Budget</button>
                    </div>
                </div>

                <MonthlyBudgetChart categories={Categories} totalSpent={totalSpent} monthlyBudget={Monthly_Budget} />
            </div>
            </Layout>
    );

}


export default BudgetGoals;


