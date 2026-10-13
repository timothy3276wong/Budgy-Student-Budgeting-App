import { useState } from "react";
import { Link, useNavigate } from "react-router-dom";
import "../components/Auth.css";

function CreateAccount() {
    const navigate = useNavigate();

    // store the user input for each account creation field
    const [email, setEmail] = useState("");
    const [username, setUsername] = useState("");
    const [password, setPassword] = useState("");
    const [confirmPassword, setConfirmPassword] = useState("");

    //store any validation or registration error message
    const [error, setError] = useState("");

    //handle the form submission for creating an account (check input before registration)
    function handleCreateAccount(e) {
        e.preventDefault();
        setError("");

        //check that all required fields are filled in
        if (!email.trim() || !username.trim() || !password || !confirmPassword) {
            setError("Please fill in all fields.");
            return;
        }

        //check that password and confirmation password match
        if (password !== confirmPassword) {
            setError("Passwords don't match, try again.");
            return;
        }

        //CONNECT TO BACKEND API to register account 
        //Send registration request to backend
        setError("Account creation is not available yet.");

        //after an accoutn is created through backend go to login page
        // navigate("/login");
    }

    return (
        <div className="auth-page">
            <div className="auth-card">
                {/*page title and intro text for creating an account*/}
                <h1>Budgy</h1>
                <h2>Create an account</h2>
                <p>Start managing your finances with Budgy.</p>
                
                {/*account creation form*/}
                <form onSubmit={handleCreateAccount}>

                    {/*email field*/}
                    <label htmlFor="email">Email</label>
                    <input
                        id="email"
                        type="email"
                        value={email}
                        onChange={(e) => setEmail(e.target.value)}
                        autoComplete="email"
                    />

                    {/*username field*/}
                    <label htmlFor="new-username">Username</label>
                    <input
                        id="new-username"
                        type="text"
                        value={username}
                        onChange={(e) => setUsername(e.target.value)}
                        autoComplete="username"
                    />

                    {/*password field*/}
                    <label htmlFor="new-password">Password</label>
                    <input
                        id="new-password"
                        type="password"
                        value={password}
                        onChange={(e) => setPassword(e.target.value)}
                        autoComplete="new-password"
                    />
                    
                    {/*confirm password field*/}
                    <label htmlFor="confirm-password">Confirm Password</label>
                    <input
                        id="confirm-password"
                        type="password"
                        value={confirmPassword}
                        onChange={(e) => setConfirmPassword(e.target.value)}
                        autoComplete="new-password"
                    />
                    
                    {/*display any error messages when registration fails*/}
                    {error && <p className="auth-error" role="alert">{error}</p>}

                    <button type="submit">Create Account</button>
                </form>
                
                {/*navigate back to login*/}
                <p>
                    Already have an account?{" "}
                    <Link to="/login">Log in</Link>
                </p>
            </div>
        </div>
    );
}

export default CreateAccount;