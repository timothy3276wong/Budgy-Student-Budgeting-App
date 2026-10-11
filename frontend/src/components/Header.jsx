import "./Header.css";

function Header({ title }) {
    return (
        <header className="header">
            <h1>{title}</h1>

            <div className="profile-placeholder"></div>
        </header>
    );
}

export default Header;