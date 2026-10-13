// This file connects the different pages and shared components used throughout the app

import { BrowserRouter, Routes, Route, Navigate } from "react-router-dom";

import Dashboard from "./pages/Dashboard.jsx";
import Transactions from "./pages/Transactions.jsx";
import BudgetGoals from "./pages/BudgetGoals.jsx";
import StudentHub from "./pages/StudentHub.jsx";
import FriendsDebt from "./pages/FriendsDebt.jsx";
import BudgetWrapped from "./pages/BudgetWrapped.jsx";
import Login from "./pages/Login.jsx";
import CreateAccount from "./pages/CreateAccount.jsx";

function App() {
    return (
        <BrowserRouter>
            <Routes>
                <Route path="/" element={<Navigate to="/dashboard" replace />} />

                <Route path="/dashboard" element={<Dashboard />} />
                <Route path="/transactions" element={<Transactions />} />
                <Route path="/budget-goals" element={<BudgetGoals />} />
                <Route path="/student-hub" element={<StudentHub />} />
                <Route path="/friends-debt" element={<FriendsDebt />} />
                <Route path="/budget-wrapped" element={<BudgetWrapped />} />
                <Route path="/login" element={<Login />} />
                <Route path="/create-account" element={<CreateAccount />} />
            </Routes>
        </BrowserRouter>
    );
}

export default App;