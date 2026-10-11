import Sidebar from "./Sidebar.jsx";
import Header from "./Header.jsx";
import "./Layout.css";

function Layout({ title, children }) {
    return (
        <div className="app-layout">
            <Sidebar />

            <main className="app-main">
                <Header title={title} />

                <div className="app-content">
                    {children}
                </div>
            </main>
        </div>
    );
}

export default Layout;