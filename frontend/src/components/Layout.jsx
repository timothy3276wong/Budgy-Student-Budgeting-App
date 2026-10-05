import Sidebar from "./Sidebar.jsx";
import Header from "./Header.jsx";

function Layout({ title, children }) {
    return (
        <div className="dashboard">
            <Sidebar />

            <main className="dashboard-main">
                <Header title={title} />

                <div className="dashboard-content">
                    {children}
                </div>
            </main>
        </div>
    );
}

export default Layout;