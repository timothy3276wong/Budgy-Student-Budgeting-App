import { useState } from "react";
import { Link, useNavigate } from "react-router-dom";
import "../components/Auth.css";

function Login() {
    const navigate = useNavigate();

    //store the usernam and password enttred by user
    const [username, setUsername] = useState("");
    const [password, setPassword] = useState("");

    //store validation or login rejection messages
    const [error, setError] = useState("");

    //handle login form submission
    function handleLogin(e) {
        e.preventDefault();
        setError("");

        //check that both username and password are filled in
        if (!username.trim() || !password.trim()) {
            setError("Please enter your username and password");
            return;
        }

        //NEED TO CONNECT API TO BACKEND, but treating this as an error for now 
        setError("login not available yet");

        //for after the backend is connected 
        //navigate("/dashboard");

    }

    return (
        <div className="auth-page">
            <div className="auth-card">

                {/*page title and intro text for login*/}
                <h1>Budgy</h1>
                <h2>Welcome back!</h2>
                <p>Log in to manage your budget.</p>

                {/*login form*/}
                <form onSubmit={handleLogin}>
                    {/*username field*/}
                    <label htmlFor="username">Username</label>
                    <input
                        id="username"
                        type="text"
                        value={username}
                        onChange={(e) => setUsername(e.target.value)}
                        autoComplete="username"
                    />
                    {/*password field*/}
                    <label htmlFor="password">Password</label>
                    <input
                        id="password"
                        type="password"
                        value={password}
                        onChange={(e) => setPassword(e.target.value)}
                        autoComplete="current-password"
                    />
                    
                    {/*display any error messages when login fails*/}
                    {error && <p className="auth-error" role="alert">{error}</p>}

                    <button type="submit">Log In</button>
                </form>

                {/*navigate to create account page*/}
                <p>
                    Don't have an account?{" "}
                    <Link to="/create-account">Create account</Link>
                </p>
            </div>
        </div>
    );
}

export default Login;
    