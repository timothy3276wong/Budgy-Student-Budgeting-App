import { NavLink } from "react-router-dom";
import "./Sidebar.css";

function Sidebar() {
    return (
        <aside className="sidebar">
            <div className="sidebar-title">
                <h1>Budgy</h1>
                <p>Budgeting for Students</p>
            </div>

            <nav className="sidebar-nav">
                <NavLink to="/dashboard" className="nav-tab">
                    Dashboard
                </NavLink>
                
                <NavLink to="/transactions" className="nav-tab">
                    Transactions
                </NavLink>

                <NavLink to="/budget-goals" className="nav-tab">
                    Budget & Goals
                </NavLink>

                <NavLink to="/student-hub" className="nav-tab">
                    Student Hub
                </NavLink>

                <NavLink to="/friends-debt" className="nav-tab">
                    Friends & Debts
                </NavLink>

                <NavLink to="/budget-wrapped" className="nav-tab">
                    Budget Wrapped
                </NavLink>
            </nav>
        </aside>
    );
}

export default Sidebar;